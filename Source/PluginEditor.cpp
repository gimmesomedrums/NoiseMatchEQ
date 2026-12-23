#include "PluginEditor.h"

using namespace retro;

void NoiseMatchEQAudioProcessorEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 20);
    s.setColour (juce::Slider::rotarySliderFillColourId, teal);
    s.setColour (juce::Slider::textBoxTextColourId, brown);
    s.setColour (juce::Slider::textBoxBackgroundColourId, creamLight);
    s.setColour (juce::Slider::textBoxOutlineColourId, kraft);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (serif (14.0f, true));
    l.setColour (juce::Label::textColourId, brown);
    addAndMakeVisible (l);
}

NoiseMatchEQAudioProcessorEditor::NoiseMatchEQAudioProcessorEditor (NoiseMatchEQAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      flavourSel (*p.apvts.getParameter ("reference")),
      scoopSel (*p.apvts.getParameter ("smoothing"), p.apvts.getRawParameterValue ("reference")),
      lowSlopeSel (*p.apvts.getParameter ("lowslope")),
      highSlopeSel (*p.apvts.getParameter ("highslope")),
      outLowSlopeSel (*p.apvts.getParameter ("outlowslope")),
      outHighSlopeSel (*p.apvts.getParameter ("outhighslope"))
{
    setLookAndFeel (&laf);

    addAndMakeVisible (background);
    plot.setMaskPointer (&proc.displayMask);
    addAndMakeVisible (plot);
    addAndMakeVisible (flavourSel);
    addAndMakeVisible (scoopSel);
    addAndMakeVisible (lowSlopeSel);
    addAndMakeVisible (highSlopeSel);
    addAndMakeVisible (outLowSlopeSel);
    addAndMakeVisible (outHighSlopeSel);

    // Boutons
    learnButton.setButtonText (U ("Apprendre"));
    learnButton.setColour (juce::TextButton::buttonColourId, creamLight);
    learnButton.setColour (juce::TextButton::textColourOffId, brown);
    learnButton.onClick = [this]
    {
        if (proc.isLearning()) proc.stopLearning();
        else                   proc.startLearning();
    };
    addAndMakeVisible (learnButton);

    resetButton.setButtonText (U ("Réinitialiser"));
    resetButton.setColour (juce::TextButton::buttonColourId, kraft);
    resetButton.setColour (juce::TextButton::textColourOffId, brown);
    resetButton.onClick = [this] { proc.resetMatch(); };
    addAndMakeVisible (resetButton);

    autoGainButton.setButtonText ("Auto-Gain");
    autoGainButton.setClickingTogglesState (true);
    autoGainButton.setColour (juce::TextButton::buttonColourId, kraft);
    autoGainButton.setColour (juce::TextButton::buttonOnColourId, mint);
    autoGainButton.setColour (juce::TextButton::textColourOffId, brown);
    autoGainButton.setColour (juce::TextButton::textColourOnId, cream);
    addAndMakeVisible (autoGainButton);

    // Textes
    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setFont (serif (15.0f, true, true));
    statusLabel.setColour (juce::Label::textColourId, brown);
    addAndMakeVisible (statusLabel);

    hintLabel.setJustificationType (juce::Justification::centred);
    hintLabel.setFont (serif (12.0f, false, true));
    hintLabel.setColour (juce::Label::textColourId, brown.withAlpha (0.8f));
    hintLabel.setText (U ("1) Clique sur « Apprendre »   2) Lance la lecture d'un passage représentatif   3) Clique sur « Arrêter »"),
                       juce::dontSendNotification);
    addAndMakeVisible (hintLabel);

    // Potards
    setupKnob (amountSlider,  amountLabel,  U ("Correction"));
    setupKnob (rangeLoSlider, rangeLoLabel, U ("Low cut"));
    setupKnob (rangeHiSlider, rangeHiLabel, U ("High cut"));
    setupKnob (outLowSlider,  outLowLabel,  U ("Low cut"));
    setupKnob (outHighSlider, outHighLabel, U ("High cut"));
    setupKnob (toneSlider,    toneLabel,    U ("Tone"));
    setupKnob (outputSlider,  outputLabel,  U ("Sortie"));

    auto& a = proc.apvts;
    amountAtt   = std::make_unique<SliderAtt> (a, "amount",  amountSlider);
    rangeLoAtt  = std::make_unique<SliderAtt> (a, "lowcut",  rangeLoSlider);
    rangeHiAtt  = std::make_unique<SliderAtt> (a, "highcut", rangeHiSlider);
    outLowAtt   = std::make_unique<SliderAtt> (a, "outlowcut",  outLowSlider);
    outHighAtt  = std::make_unique<SliderAtt> (a, "outhighcut", outHighSlider);
    toneAtt     = std::make_unique<SliderAtt> (a, "tone",    toneSlider);
    outputAtt   = std::make_unique<SliderAtt> (a, "output",  outputSlider);
    autoGainAtt = std::make_unique<ButtonAtt> (a, "autogain", autoGainButton);

    setSize (layout::W, layout::H);
    setResizable (false, false);
    startTimerHz (30);
}

NoiseMatchEQAudioProcessorEditor::~NoiseMatchEQAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void NoiseMatchEQAudioProcessorEditor::resized()
{
    background.setBounds (getLocalBounds());
    plot.setBounds (layout::plot());
    flavourSel.setBounds (layout::flavourStrip());
    scoopSel.setBounds (layout::scoopStrip());

    statusLabel.setBounds (560, 20, 296, 26);

    // Apprendre / Reinitialiser : de part et d'autre du slogan, dans le bandeau turquoise
    learnButton.setBounds (18, layout::bannerY + 6, 136, layout::bannerH - 12);
    resetButton.setBounds (layout::W - 18 - 136, layout::bannerY + 6, 136, layout::bannerH - 12);
    hintLabel.setBounds (16, 526, layout::W - 32, 26);

    auto place = [&] (int i, juce::Label& l, juce::Slider& sl)
    {
        auto c = layout::knobCell (i);
        l.setBounds (c.removeFromTop (20));
        sl.setBounds (c.removeFromTop (104).reduced (14, 0));
    };

    place (0, amountLabel,  amountSlider);
    place (1, rangeLoLabel, rangeLoSlider);
    place (2, rangeHiLabel, rangeHiSlider);
    place (3, outLowLabel,  outLowSlider);
    place (4, outHighLabel, outHighSlider);
    place (5, toneLabel,    toneSlider);
    place (6, outputLabel,  outputSlider);

    lowSlopeSel.setBounds (layout::slopeRect (1));
    highSlopeSel.setBounds (layout::slopeRect (2));
    outLowSlopeSel.setBounds (layout::slopeRect (3));
    outHighSlopeSel.setBounds (layout::slopeRect (4));
    autoGainButton.setBounds (layout::knobCell (6).withTrimmedTop (128).withHeight (28).reduced (6, 0));
}

void NoiseMatchEQAudioProcessorEditor::timerCallback()
{
    const bool learning = proc.isLearning();
    learnButton.setButtonText (learning ? U ("Arrêter") : U ("Apprendre"));
    learnButton.setColour (juce::TextButton::buttonColourId, learning ? juce::Colour (0xffa83242) : creamLight);
    learnButton.setColour (juce::TextButton::textColourOffId, learning ? cream : brown);

    juce::String status;
    if (learning)
        status = U ("Analyse en cours… ") + juce::String (proc.getAnalysedSeconds(), 1) + " s";
    else if (proc.hasMeasurement())
        status = U ("Analyse : ") + juce::String (proc.getAnalysedSeconds(), 1) + " s";
    else
        status = U ("Aucune analyse");
    statusLabel.setText (status, juce::dontSendNotification);

    // Compensation appliquee quand Auto-Gain est actif
    const float autoDb = proc.getAutoGainDb();
    autoGainButton.setButtonText (autoGainButton.getToggleState()
                                      ? "Auto-Gain  " + juce::String (autoDb >= 0.0f ? "+" : U ("−")) + juce::String (std::abs (autoDb), 1) + " dB"
                                      : juce::String ("Auto-Gain"));

    const int refIndex = juce::jlimit (0, 2, (int) std::lround (proc.apvts.getRawParameterValue ("reference")->load()));
    const float levelDb = proc.apvts.getRawParameterValue ("output")->load()
                          + (proc.apvts.getRawParameterValue ("autogain")->load() > 0.5f ? proc.getAutoGainDb() : 0.0f);
    plot.update (proc.getCurves(), refIndex, levelDb);
    if (refIndex != lastRef)
    {
        lastRef = refIndex;
        scoopSel.repaint();      // la glace des cuilleres suit la saveur
    }
}
