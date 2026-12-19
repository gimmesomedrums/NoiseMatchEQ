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

    juce::TextButton learnButton, resetButton, autoGainButton;
    juce::Label statusLabel, hintLabel;

    juce::ComboBox referenceBox, smoothingBox;
    juce::Slider toneSlider, amountSlider, rangeLoSlider, rangeHiSlider, outputSlider;
    juce::Label toneLabel, referenceLabel, smoothingLabel, amountLabel,
                rangeLoLabel, rangeHiLabel, outputLabel;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<ButtonAtt> autoGainAtt;
    std::unique_ptr<ComboAtt> referenceAtt, smoothingAtt;
    std::unique_ptr<SliderAtt> toneAtt, amountAtt, rangeLoAtt, rangeHiAtt, outputAtt;

    juce::Rectangle<float> panel;
    nm::Curves curves;
    bool wasLearning = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseMatchEQAudioProcessorEditor)
};
