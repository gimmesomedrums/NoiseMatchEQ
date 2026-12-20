#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "SpectrumAnalyzer.h"
#include "ZeroLatencyConvolver.h"

class NoiseMatchEQAudioProcessor : public juce::AudioProcessor,
                                   private juce::Timer,
                                   private juce::AudioProcessorValueTreeState::Listener
{
public:
    NoiseMatchEQAudioProcessor();
    ~NoiseMatchEQAudioProcessor() override;

    // --- AudioProcessor ---
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Interface avec l'editeur (thread principal) ---
    void startLearning();
    void stopLearning();
    void resetMatch();
    bool isLearning() const noexcept          { return learning.load(); }
    bool hasMeasurement() const;
    double getAnalysedSeconds() const noexcept { return analysedSeconds.load(); }
    nm::Curves getCurves() const;
    float getAutoGainDb() const noexcept       { return autoGainApplied.load(); }   // compensation actuellement appliquee (si Auto-Gain actif)

    juce::AudioProcessorValueTreeState apvts;

    // Lignes visibles dans le graphique (bits : 0 mesure, 1 reference, 2 correction, 3 resultat final) ; sauvegarde avec le projet
    std::atomic<int> displayMask { 15 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void timerCallback() override;

    nm::Settings readSettings() const;
    void snapshotMeasurement();
    nm::Curves refreshCurves();                       // recalcule les courbes (affichage)
    void publishFilter (const nm::Curves& c);         // construit le filtre et l'envoie au convolueur (fondu)
    std::shared_ptr<nm::Filter> buildFilter (const nm::Curves& c);
    void keepAlive (const std::shared_ptr<nm::Filter>& f);

    nm::ZeroLatencyConvolver convolver;
    juce::dsp::Gain<float> outGain;
    nm::SpectrumAnalyzer analyzer;

    juce::dsp::FFT minPhaseFft { nm::kMinPhaseOrder };
    juce::dsp::FFT filterFft { nm::kFFTOrder };
    float minPhaseScale = 1.0f;
    std::array<std::shared_ptr<nm::Filter>, 8> filterRing;   // garde les filtres en vie pour le thread audio
    size_t ringIndex = 0;

    std::atomic<bool>   learning { false };
    std::atomic<bool>   paramsDirty { true };
    std::atomic<double> currentSR { 0.0 };
    std::atomic<double> analysedSeconds { 0.0 };
    int learnTick = 0;

    mutable juce::CriticalSection dataLock;      // protege measuredAvg / curves
    juce::CriticalSection rebuildLock;
    std::vector<float> measuredAvg;
    double measuredSR = 44100.0;
    bool hasMeas = false;
    nm::Curves curves;

    std::atomic<float>* pOutput    = nullptr;
    std::atomic<float>* pAuto      = nullptr;
    std::atomic<float>  autoGainApplied { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseMatchEQAudioProcessor)
};
