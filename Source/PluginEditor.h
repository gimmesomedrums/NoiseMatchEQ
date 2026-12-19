#pragma once

#include "PluginProcessor.h"
#include "RetroUI.h"

class NoiseMatchEQAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit NoiseMatchEQAudioProcessorEditor (NoiseMatchEQAudioProcessor&);
    ~NoiseMatchEQAudioProcessorEditor() override;

    void resized() override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider& s, juce::Label& l, const juce::String& text);

    NoiseMatchEQAudioProcessor& proc;
    retro::RetroLookAndFeel laf;

    retro::BackgroundComponent background;
    retro::PlotComponent plot;
    retro::FlavourSelector flavourSel;
    retro::ScoopSelector scoopSel;

    juce::TextButton learnButton, resetButton, autoGainButton;
    juce::Label statusLabel, hintLabel;

    juce::Slider amountSlider, rangeLoSlider, rangeHiSlider, toneSlider, outputSlider;
    juce::Label amountLabel, rangeLoLabel, rangeHiLabel, toneLabel, outputLabel;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAtt> amountAtt, rangeLoAtt, rangeHiAtt, toneAtt, outputAtt;
    std::unique_ptr<ButtonAtt> autoGainAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseMatchEQAudioProcessorEditor)
};
