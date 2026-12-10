#pragma once

#include "PluginProcessor.h"

class NoiseMatchEQAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit NoiseMatchEQAudioProcessorEditor (NoiseMatchEQAudioProcessor&);
    ~NoiseMatchEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawGrid (juce::Graphics&, juce::Rectangle<float> area, float range, float step);
    void drawCurve (juce::Graphics&, juce::Rectangle<float> area, float range,
                    const std::array<float, nm::kGridSize>& data,
                    juce::Colour colour, float thickness, bool fillToZero);

    NoiseMatchEQAudioProcessor& proc;
    juce::LookAndFeel_V4 laf;

    juce::TextButton learnButton, resetButton;
    juce::Label statusLabel, hintLabel;

    juce::ComboBox referenceBox, smoothingBox;
    juce::Slider tiltSlider, amountSlider, maxGainSlider, rangeLoSlider, rangeHiSlider, outputSlider;
    juce::Label referenceLabel, tiltLabel, smoothingLabel, amountLabel,
                maxGainLabel, rangeLoLabel, rangeHiLabel, outputLabel;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<ComboAtt> referenceAtt, smoothingAtt;
    std::unique_ptr<SliderAtt> tiltAtt, amountAtt, maxGainAtt, rangeLoAtt, rangeHiAtt, outputAtt;

    juce::Rectangle<float> panelA, panelB;
    nm::Curves curves;
    bool wasLearning = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseMatchEQAudioProcessorEditor)
};
