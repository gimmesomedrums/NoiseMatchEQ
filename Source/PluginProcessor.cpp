#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* const kRecomputeIDs[] = { "reference", "tilt", "smoothing", "amount", "maxgain", "rangelo", "rangehi" };
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NoiseMatchEQAudioProcessor::createLayout()
{
    using namespace juce;
    using Attr = AudioParameterFloatAttributes;

    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, "Reference",
                    StringArray { "Bruit rose (-3 dB/oct)", "Bruit brun (-6 dB/oct)" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "tilt", 1 }, "Pente",
                    NormalisableRange<float> (-3.0f, 3.0f, 0.1f), 0.0f, Attr().withLabel ("dB/oct")));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "smoothing", 1 }, "Lissage",
                    StringArray { "1/6 oct", "1/3 oct", "1/2 oct", "1 oct" }, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Intensite",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, Attr().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "maxgain", 1 }, "Gain max",
                    NormalisableRange<float> (3.0f, 24.0f, 0.5f), 12.0f, Attr().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "rangelo", 1 }, "Plage min",
                    NormalisableRange<float> (20.0f, 500.0f, 1.0f, 0.5f), 30.0f, Attr().withLabel ("Hz")));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "rangehi", 1 }, "Plage max",
                    NormalisableRange<float> (2000.0f, 20000.0f, 10.0f, 0.6f), 16000.0f, Attr().withLabel ("Hz")));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Sortie",
                    NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, Attr().withLabel ("dB")));

    return layout;
}

//==============================================================================
NoiseMatchEQAudioProcessor::NoiseMatchEQAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pOutput = apvts.getRawParameterValue ("output");

    for (auto* id : kRecomputeIDs)
        apvts.addParameterListener (id, this);

    irCalib = nm::calibrateInverseFFT (irFft);
    setLatencySamples (nm::kIRLatency);

    startTimerHz (15);
}

NoiseMatchEQAudioProcessor::~NoiseMatchEQAudioProcessor()
{
    stopTimer();

    for (auto* id : kRecomputeIDs)
        apvts.removeParameterListener (id, this);
}

//==============================================================================
double NoiseMatchEQAudioProcessor::getTailLengthSeconds() const
{
    const double sr = currentSR.load();
    return sr > 0.0 ? (double) nm::kIRLatency / sr : 0.1;
}

bool NoiseMatchEQAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void NoiseMatchEQAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSR.store (sampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sampleRate;
    spec.maximumBlockSize = (juce::uint32) juce::jmax (1, samplesPerBlock);
    spec.numChannels      = (juce::uint32) juce::jmax (1, getTotalNumOutputChannels());

    convolution.prepare (spec);
    outGain.prepare (spec);
    outGain.setRampDurationSeconds (0.05);

    analyzer.prepare ((int) spec.numChannels, sampleRate);

    setLatencySamples (nm::kIRLatency);

    paramsDirty.store (false);
    rebuildFilter();
}

void NoiseMatchEQAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    // Analyse du signal d'entree (avant filtrage)
    if (learning.load (std::memory_order_relaxed))
        analyzer.process (buffer);

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    convolution.process (context);

    outGain.setGainDecibels (pOutput->load());
    outGain.process (context);
}

//==============================================================================
nm::Settings NoiseMatchEQAudioProcessor::readSettings() const
{
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };

    nm::Settings s;
    s.reference    = (int) std::lround (get ("reference"));
    s.tiltDbPerOct = get ("tilt");

    static const double smoothing[] = { 1.0 / 6.0, 1.0 / 3.0, 1.0 / 2.0, 1.0 };
    s.smoothingOct = smoothing[juce::jlimit (0, 3, (int) std::lround (get ("smoothing")))];

    s.amount     = get ("amount") / 100.0;
    s.maxGainDb  = get ("maxgain");
    s.rangeLoHz  = get ("rangelo");
    s.rangeHiHz  = juce::jmax (get ("rangehi"), s.rangeLoHz * 2.0);
    return s;
}

void NoiseMatchEQAudioProcessor::parameterChanged (const juce::String&, float)
{
    paramsDirty.store (true);      // le recalcul se fait dans le timer (thread principal)
}

void NoiseMatchEQAudioProcessor::snapshotMeasurement()
{
    std::vector<float> avg;
    double secs = 0.0;

    if (analyzer.getAverage (avg, secs))
    {
        {
            const juce::ScopedLock sl (dataLock);
            measuredAvg = std::move (avg);
            measuredSR  = currentSR.load();
            hasMeas     = true;
        }
        analysedSeconds.store (secs);
    }
}

void NoiseMatchEQAudioProcessor::timerCallback()
{
    bool needRebuild = paramsDirty.exchange (false);

    if (learning.load())
    {
        if (++learnTick >= 4)                 // ~ toutes les 0,27 s
        {
            learnTick = 0;
            snapshotMeasurement();
            needRebuild = true;
        }
    }

    if (needRebuild)
        rebuildFilter();
}

void NoiseMatchEQAudioProcessor::rebuildFilter()
{
    const juce::ScopedLock rl (rebuildLock);

    const double sr = currentSR.load();
    if (sr <= 0.0)
        return;

    nm::Curves c;
    {
        const juce::ScopedLock sl (dataLock);
        if (hasMeas && ! measuredAvg.empty())
            c = nm::computeCurves (measuredAvg, measuredSR, readSettings());
        curves = c;
    }

    std::vector<float> ir;
    if (c.valid)
        nm::buildIR (c.correction, sr, irFft, irCalib, ir);
    else
        nm::buildIdentityIR (ir);

    juce::AudioBuffer<float> buf (1, nm::kIRSize);
    buf.copyFrom (0, 0, ir.data(), nm::kIRSize);

    convolution.loadImpulseResponse (std::move (buf), sr,
                                     juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::no,
                                     juce::dsp::Convolution::Normalise::no);
}

//==============================================================================
void NoiseMatchEQAudioProcessor::startLearning()
{
    analyzer.reset();
    analysedSeconds.store (0.0);
    learnTick = 0;
    learning.store (true);
}

void NoiseMatchEQAudioProcessor::stopLearning()
{
    learning.store (false);
    snapshotMeasurement();
    paramsDirty.store (true);
}

void NoiseMatchEQAudioProcessor::resetMatch()
{
    learning.store (false);
    analyzer.reset();
    analysedSeconds.store (0.0);
    {
        const juce::ScopedLock sl (dataLock);
        measuredAvg.clear();
        hasMeas = false;
    }
    paramsDirty.store (true);
}

bool NoiseMatchEQAudioProcessor::hasMeasurement() const
{
    const juce::ScopedLock sl (dataLock);
    return hasMeas;
}

nm::Curves NoiseMatchEQAudioProcessor::getCurves() const
{
    const juce::ScopedLock sl (dataLock);
    return curves;
}

//==============================================================================
void NoiseMatchEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    {
        const juce::ScopedLock sl (dataLock);
        if (hasMeas && ! measuredAvg.empty())
        {
            state.setProperty ("measured", juce::var (measuredAvg.data(), measuredAvg.size() * sizeof (float)), nullptr);
            state.setProperty ("measuredSR", measuredSR, nullptr);
        }
    }

    juce::MemoryOutputStream stream (destData, false);
    state.writeToStream (stream);
}

void NoiseMatchEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto tree = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);

    if (! tree.isValid() || ! tree.hasType (apvts.state.getType()))
        return;

    const juce::var measuredVar = tree.getProperty ("measured");
    const double sr = (double) tree.getProperty ("measuredSR", 44100.0);

    {
        const juce::ScopedLock sl (dataLock);
        measuredAvg.clear();
        hasMeas = false;

        if (auto* mb = measuredVar.getBinaryData())
        {
            if (mb->getSize() == (size_t) nm::kAnalysisBins * sizeof (float))
            {
                measuredAvg.resize ((size_t) nm::kAnalysisBins);
                std::memcpy (measuredAvg.data(), mb->getData(), mb->getSize());
                measuredSR = sr;
                hasMeas = true;
            }
        }
    }

    tree.removeProperty ("measured", nullptr);
    tree.removeProperty ("measuredSR", nullptr);
    apvts.replaceState (tree);

    paramsDirty.store (true);
}

//==============================================================================
juce::AudioProcessorEditor* NoiseMatchEQAudioProcessor::createEditor()
{
    return new NoiseMatchEQAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NoiseMatchEQAudioProcessor();
}
