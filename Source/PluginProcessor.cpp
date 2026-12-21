#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* const kRecomputeIDs[] = { "reference", "tone", "smoothing", "amount", "lowcut", "highcut", "lowslope", "highslope", "outlowcut", "outhighcut", "outlowslope", "outhighslope" };
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NoiseMatchEQAudioProcessor::createLayout()
{
    using namespace juce;
    using Attr = AudioParameterFloatAttributes;

    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, "Reference",
                    StringArray { "Fraise (Pink)", "Vanille (White)", "Chocolat (Brown)" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "smoothing", 1 }, "Lissage",
                    StringArray { "Petite (1/6 oct)", "Moyenne (1/3 oct)", "Grosse (1/2 oct)" }, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Correction",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, Attr().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Filter Low cut",
                    NormalisableRange<float> (20.0f, 500.0f, 1.0f, 0.5f), 20.0f,
                    Attr().withLabel ("Hz")
                          .withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("Off") : String (roundToInt (v)); })
                          .withValueFromStringFunction ([] (const String& t) { return t.trim().startsWithIgnoreCase ("off") ? 20.0f : t.getFloatValue(); })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "Filter High cut",
                    NormalisableRange<float> (2000.0f, 20000.0f, 10.0f, 0.6f), 20000.0f,
                    Attr().withLabel ("Hz")
                          .withStringFromValueFunction ([] (float v, int) { return v >= 19990.0f ? String ("Off") : String (roundToInt (v)); })
                          .withValueFromStringFunction ([] (const String& t) { return t.trim().startsWithIgnoreCase ("off") ? 20000.0f : t.getFloatValue(); })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "lowslope", 1 }, "Filter Low slope",
                    StringArray { "6 dB/oct", "12 dB/oct", "24 dB/oct" }, 1));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "highslope", 1 }, "Filter High slope",
                    StringArray { "6 dB/oct", "12 dB/oct", "24 dB/oct" }, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "outlowcut", 1 }, "Out Low cut",
                    NormalisableRange<float> (20.0f, 500.0f, 1.0f, 0.5f), 20.0f,
                    Attr().withLabel ("Hz")
                          .withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("Off") : String (roundToInt (v)); })
                          .withValueFromStringFunction ([] (const String& t) { return t.trim().startsWithIgnoreCase ("off") ? 20.0f : t.getFloatValue(); })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "outhighcut", 1 }, "Out High cut",
                    NormalisableRange<float> (2000.0f, 20000.0f, 10.0f, 0.6f), 20000.0f,
                    Attr().withLabel ("Hz")
                          .withStringFromValueFunction ([] (float v, int) { return v >= 19990.0f ? String ("Off") : String (roundToInt (v)); })
                          .withValueFromStringFunction ([] (const String& t) { return t.trim().startsWithIgnoreCase ("off") ? 20000.0f : t.getFloatValue(); })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "outlowslope", 1 }, "Out Low slope",
                    StringArray { "6 dB/oct", "12 dB/oct", "24 dB/oct" }, 1));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "outhighslope", 1 }, "Out High slope",
                    StringArray { "6 dB/oct", "12 dB/oct", "24 dB/oct" }, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone",
                    NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f, Attr().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "autogain", 1 }, "Auto-Gain", false));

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
    pAuto   = apvts.getRawParameterValue ("autogain");

    for (auto* id : kRecomputeIDs)
        apvts.addParameterListener (id, this);

    minPhaseScale = nm::calibrateInverse (minPhaseFft);
    setLatencySamples (0);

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
    return sr > 0.0 ? (double) nm::kIRSize / sr : 0.1;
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

    outGain.prepare (spec);
    outGain.setRampDurationSeconds (0.05);

    analyzer.prepare ((int) spec.numChannels, sampleRate);

    setLatencySamples (0);

    paramsDirty.store (false);

    const auto initialCurves = refreshCurves();
    auto initial = buildFilter (initialCurves);
    keepAlive (initial);
    autoGainApplied.store ((float) initialCurves.autoGainDb);
    convolver.prepare ((int) spec.numChannels, initial.get());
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

    convolver.process (buffer.getArrayOfWritePointers(), juce::jmin (buffer.getNumChannels(), 2), buffer.getNumSamples());

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    const float autoDb = pAuto->load() > 0.5f ? autoGainApplied.load() : 0.0f;
    outGain.setGainDecibels (pOutput->load() + autoDb);
    outGain.process (context);
}

//==============================================================================
nm::Settings NoiseMatchEQAudioProcessor::readSettings() const
{
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };

    nm::Settings s;
    s.reference = juce::jlimit (0, 2, (int) std::lround (get ("reference")));
    s.toneDb = get ("tone");

    static const double smoothing[] = { 1.0 / 6.0, 1.0 / 3.0, 1.0 / 2.0 };
    s.smoothingOct = smoothing[juce::jlimit (0, 2, (int) std::lround (get ("smoothing")))];

    s.amount     = get ("amount") / 100.0;
    static const double slopes[] = { 6.0, 12.0, 24.0 };
    auto slopeOf = [&] (const char* id) { return slopes[juce::jlimit (0, 2, (int) std::lround (get (id)))]; };

    s.lowCutHz   = get ("lowcut");
    s.highCutHz  = get ("highcut");
    s.lowCutSlopeDb  = slopeOf ("lowslope");
    s.highCutSlopeDb = slopeOf ("highslope");

    s.outLowCutHz  = get ("outlowcut");
    s.outHighCutHz = get ("outhighcut");
    s.outLowSlopeDb  = slopeOf ("outlowslope");
    s.outHighSlopeDb = slopeOf ("outhighslope");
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
    bool changed = paramsDirty.exchange (false);
    const bool isLearning = learning.load();

    if (isLearning && ++learnTick >= 3)          // ~ toutes les 0,2 s : mise a jour de l'affichage
    {
        learnTick = 0;
        snapshotMeasurement();
        changed = true;
    }

    if (changed)
    {
        const auto c = refreshCurves();

        // Pendant l'apprentissage on ne touche pas au filtre : il est mis a jour a l'arret
        if (! isLearning)
            publishFilter (c);
    }
}

nm::Curves NoiseMatchEQAudioProcessor::refreshCurves()
{
    const juce::ScopedLock sl (dataLock);

    // Sans analyse, computeCurves ne renvoie que le tilt Tone
    nm::Curves c = nm::computeCurves (hasMeas ? measuredAvg : std::vector<float>(), measuredSR, readSettings());

    curves = c;
    return c;
}

std::shared_ptr<nm::Filter> NoiseMatchEQAudioProcessor::buildFilter (const nm::Curves& c)
{
    const juce::ScopedLock rl (rebuildLock);

    std::vector<float> ir;
    const double sr = currentSR.load();

    bool active = c.valid || c.outCuts.active();
    for (float v : c.shape)
        if (std::abs (v) > 0.001f) { active = true; break; }

    if (active && sr > 0.0)
        nm::buildMinPhaseIR (c.shape, sr, minPhaseFft, minPhaseScale, ir, c.outCuts);
    else
        nm::buildIdentityIR (ir);

    return nm::makeFilter (ir, filterFft);
}

void NoiseMatchEQAudioProcessor::keepAlive (const std::shared_ptr<nm::Filter>& f)
{
    filterRing[ringIndex] = f;
    ringIndex = (ringIndex + 1) % filterRing.size();
}

void NoiseMatchEQAudioProcessor::publishFilter (const nm::Curves& c)
{
    if (currentSR.load() <= 0.0)
        return;

    auto f = buildFilter (c);
    keepAlive (f);
    autoGainApplied.store ((float) c.autoGainDb);     // la compensation suit le filtre reellement applique
    convolver.submit (f.get());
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

    state.setProperty ("displayMask", displayMask.load(), nullptr);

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

    displayMask.store ((int) tree.getProperty ("displayMask", 15) & 15);
    tree.removeProperty ("displayMask", nullptr);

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
