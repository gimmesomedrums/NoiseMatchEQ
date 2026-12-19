#include "PluginEditor.h"

namespace
{
    juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    const juce::Colour kBg      { 0xff14171c };
    const juce::Colour kPanel   { 0xff1c2027 };
    const juce::Colour kGridCol { 0xff2f3541 };
    const juce::Colour kText    { 0xffc9d1d9 };
    const juce::Colour kMeasure { 0xff6cb6ff };
    const juce::Colour kTarget  { 0xffff6ec7 };   // fraise : pink noise
    const juce::Colour kVanilla { 0xfff6e3a1 };   // vanille : white noise
    const juce::Colour kChoco   { 0xffb5773f };   // chocolat : brown noise
    const juce::Colour kCorrect { 0xff56d364 };

    float xForFreq (juce::Rectangle<float> r, double f)
    {
        return r.getX() + r.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
    }

    float yForDb (juce::Rectangle<float> r, float db, float range)
    {
        return r.getCentreY() - (db / range) * (r.getHeight() * 0.5f);
    }

    void setupKnob (juce::Component& parent, juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        parent.addAndMakeVisible (s);

        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, kText);
        parent.addAndMakeVisible (l);
    }
}

NoiseMatchEQAudioProcessorEditor::NoiseMatchEQAudioProcessorEditor (NoiseMatchEQAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    laf.setColour (juce::Slider::rotarySliderFillColourId, kCorrect);
    laf.setColour (juce::Slider::thumbColourId, kText);
    laf.setColour (juce::ComboBox::backgroundColourId, kPanel);
    laf.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b3240));
    laf.setColour (juce::TextButton::textColourOffId, kText);

    // Boutons
    learnButton.setButtonText (T ("Apprendre"));
    learnButton.onClick = [this]
    {
        if (proc.isLearning()) proc.stopLearning();
        else                   proc.startLearning();
    };
    addAndMakeVisible (learnButton);

    resetButton.setButtonText (T ("Réinitialiser"));
    resetButton.onClick = [this] { proc.resetMatch(); };
    addAndMakeVisible (resetButton);

    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setColour (juce::Label::textColourId, kText);
    addAndMakeVisible (statusLabel);

    hintLabel.setJustificationType (juce::Justification::centredLeft);
    hintLabel.setColour (juce::Label::textColourId, kText.withAlpha (0.65f));
    hintLabel.setFont (juce::FontOptions (13.0f));
    hintLabel.setText (T ("1) Clique sur « Apprendre »  2) Lance la lecture d'un passage représentatif  3) Clique sur « Arrêter »"),
                       juce::dontSendNotification);
    addAndMakeVisible (hintLabel);

    // Combos
    if (auto* sm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("smoothing")))
        smoothingBox.addItemList (sm->choices, 1);
    addAndMakeVisible (smoothingBox);

    if (auto* rf = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("reference")))
        referenceBox.addItemList (rf->choices, 1);
    addAndMakeVisible (referenceBox);

    referenceLabel.setJustificationType (juce::Justification::centred);
    referenceLabel.setColour (juce::Label::textColourId, kText);
    referenceLabel.setText (T ("Saveur"), juce::dontSendNotification);
    addAndMakeVisible (referenceLabel);

    smoothingLabel.setJustificationType (juce::Justification::centred);
    smoothingLabel.setColour (juce::Label::textColourId, kText);
    smoothingLabel.setText (T ("Cuillère"), juce::dontSendNotification);
    addAndMakeVisible (smoothingLabel);

    // Potards
    setupKnob (*this, toneSlider,    toneLabel,    T ("Tone"));
    setupKnob (*this, amountSlider,  amountLabel,  T ("Correction"));
    setupKnob (*this, rangeLoSlider, rangeLoLabel, T ("Plage min"));
    setupKnob (*this, rangeHiSlider, rangeHiLabel, T ("Plage max"));
    setupKnob (*this, outputSlider,  outputLabel,  T ("Sortie"));

    auto& a = proc.apvts;
    referenceAtt = std::make_unique<ComboAtt>  (a, "reference", referenceBox);
    smoothingAtt = std::make_unique<ComboAtt>  (a, "smoothing", smoothingBox);
    toneAtt      = std::make_unique<SliderAtt> (a, "tone",      toneSlider);
    amountAtt    = std::make_unique<SliderAtt> (a, "amount",    amountSlider);
    rangeLoAtt   = std::make_unique<SliderAtt> (a, "rangelo",   rangeLoSlider);
    rangeHiAtt   = std::make_unique<SliderAtt> (a, "rangehi",   rangeHiSlider);
    outputAtt    = std::make_unique<SliderAtt> (a, "output",    outputSlider);

    autoGainButton.setButtonText ("Auto-Gain");
    autoGainButton.setClickingTogglesState (true);
    autoGainButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff2e7d4f));
    addAndMakeVisible (autoGainButton);
    autoGainAtt = std::make_unique<ButtonAtt> (a, "autogain", autoGainButton);

    setSize (880, 640);
    setResizable (false, false);
    startTimerHz (30);
}

NoiseMatchEQAudioProcessorEditor::~NoiseMatchEQAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void NoiseMatchEQAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (16);

    auto top = r.removeFromTop (34);
    statusLabel.setBounds (top.removeFromRight (360));

    r.removeFromTop (6);
    panel = r.removeFromTop (330).toFloat();
    r.removeFromTop (12);

    auto buttons = r.removeFromTop (32);
    learnButton.setBounds (buttons.removeFromLeft (130));
    buttons.removeFromLeft (8);
    resetButton.setBounds (buttons.removeFromLeft (130));
    buttons.removeFromLeft (14);
    hintLabel.setBounds (buttons);

    r.removeFromTop (12);

    const int comboW = 150;                                   // les deux menus sont plus larges que les potards
    const int knobW  = (r.getWidth() - 2 * comboW) / 5;
    auto row = r;
    auto cell = [&]() { return row.removeFromLeft (knobW); };

    {   auto c = row.removeFromLeft (comboW);                              // Saveur (référence)
        referenceLabel.setBounds (c.removeFromTop (20));
        referenceBox.setBounds (c.removeFromTop (28).reduced (8, 0)); }
    {   auto c = row.removeFromLeft (comboW);                              // Cuillère (lissage)
        smoothingLabel.setBounds (c.removeFromTop (20));
        smoothingBox.setBounds (c.removeFromTop (28).reduced (8, 0)); }
    {   auto c = cell(); amountLabel.setBounds (c.removeFromTop (20));  amountSlider.setBounds (c); }
    {   auto c = cell(); rangeLoLabel.setBounds (c.removeFromTop (20)); rangeLoSlider.setBounds (c); }
    {   auto c = cell(); rangeHiLabel.setBounds (c.removeFromTop (20)); rangeHiSlider.setBounds (c); }
    {   auto c = cell(); toneLabel.setBounds (c.removeFromTop (20));    toneSlider.setBounds (c); }
    {   auto c = cell();                                                   // Sortie + Auto-Gain
        outputLabel.setBounds (c.removeFromTop (20));
        autoGainButton.setBounds (c.removeFromBottom (26).reduced (6, 0));
        outputSlider.setBounds (c); }
}

void NoiseMatchEQAudioProcessorEditor::timerCallback()
{
    curves = proc.getCurves();

    const bool learning = proc.isLearning();
    learnButton.setButtonText (learning ? T ("Arrêter") : T ("Apprendre"));
    learnButton.setColour (juce::TextButton::buttonColourId,
                           learning ? juce::Colour (0xff9e2a2b) : juce::Colour (0xff2b3240));

    juce::String status;
    if (learning)
        status = T ("Analyse en cours… ") + juce::String (proc.getAnalysedSeconds(), 1) + " s";
    else if (proc.hasMeasurement())
        status = T ("Analyse : ") + juce::String (proc.getAnalysedSeconds(), 1) + " s";
    else
        status = T ("Aucune analyse");
    statusLabel.setText (status, juce::dontSendNotification);

    wasLearning = learning;

    // Affiche la compensation appliquee quand Auto-Gain est actif
    const float autoDb = proc.getAutoGainDb();
    autoGainButton.setButtonText (autoGainButton.getToggleState()
                                      ? "Auto-Gain  " + juce::String (autoDb >= 0.0f ? "+" : juce::String::fromUTF8 ("−")) + juce::String (std::abs (autoDb), 1) + " dB"
                                      : juce::String ("Auto-Gain"));
    repaint (getLocalBounds());
}

//==============================================================================
void NoiseMatchEQAudioProcessorEditor::drawGrid (juce::Graphics& g, juce::Rectangle<float> area, float range, float step)
{
    g.setColour (kPanel);
    g.fillRoundedRectangle (area, 6.0f);

    g.setFont (juce::FontOptions (11.0f));

    for (float db = -range; db <= range + 0.01f; db += step)
    {
        const float y = yForDb (area, db, range);
        g.setColour (std::abs (db) < 0.01f ? kGridCol.brighter (0.5f) : kGridCol);
        g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
        g.setColour (kText.withAlpha (0.55f));
        g.drawText (juce::String ((int) db), (int) area.getX() + 3, (int) y - 12, 34, 12, juce::Justification::left);
    }

    static const double freqs[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (double f : freqs)
    {
        const float x = xForFreq (area, f);
        g.setColour (kGridCol);
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
        g.setColour (kText.withAlpha (0.55f));
        const juce::String label = f >= 1000 ? juce::String (f / 1000.0, f >= 10000 ? 0 : (std::fmod (f, 1000.0) == 0.0 ? 0 : 1)) + "k"
                                             : juce::String ((int) f);
        g.drawText (label, (int) x - 18, (int) area.getBottom() - 14, 36, 12, juce::Justification::centred);
    }
}

void NoiseMatchEQAudioProcessorEditor::drawCurve (juce::Graphics& g, juce::Rectangle<float> area, float range,
                                                  const std::array<float, nm::kGridSize>& data,
                                                  juce::Colour colour, float thickness, bool fillToZero)
{
    juce::Path p;
    for (int i = 0; i < nm::kGridSize; ++i)
    {
        const float x = xForFreq (area, nm::gridFreq (i));
        const float y = juce::jlimit (area.getY(), area.getBottom(), yForDb (area, data[(size_t) i], range));
        if (i == 0) p.startNewSubPath (x, y);
        else        p.lineTo (x, y);
    }

    if (fillToZero)
    {
        juce::Path fill (p);
        fill.lineTo (xForFreq (area, nm::gridFreq (nm::kGridSize - 1)), area.getCentreY());
        fill.lineTo (xForFreq (area, nm::gridFreq (0)), area.getCentreY());
        fill.closeSubPath();
        g.setColour (colour.withAlpha (0.18f));
        g.fillPath (fill);
    }

    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved));
}

void NoiseMatchEQAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);

    g.setColour (kText);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Noise Match EQ", 16, 14, 300, 30, juce::Justification::centredLeft);

    // Saveur choisie -> couleur et nom de la reference
    const int refIndex = juce::jlimit (0, 2, (int) std::lround (proc.apvts.getRawParameterValue ("reference")->load()));
    const juce::Colour refColour = refIndex == 1 ? kVanilla : (refIndex == 2 ? kChoco : kTarget);
    const juce::String refName   = refIndex == 1 ? "white noise" : (refIndex == 2 ? "brown noise" : "pink noise");

    // Une seule vue : spectre mesuré, référence (pink noise + Tone) et courbe de correction
    // L'echelle ne depend que du spectre mesure, de la cible et de leur ecart (correction miroir a 100 %) :
    // elle ne bouge pas quand on regle la plage, le pourcentage ou Tone.
    float maxAbs = 0.0f;
    if (curves.valid)
        for (int i = 0; i < nm::kGridSize; ++i)
            maxAbs = std::max ({ maxAbs, std::abs (curves.measured[(size_t) i]), std::abs (curves.target[(size_t) i]),
                                         std::abs (curves.target[(size_t) i] - curves.measured[(size_t) i]) });

    const float range = juce::jlimit (24.0f, 60.0f, std::ceil (maxAbs / 6.0f) * 6.0f);
    drawGrid (g, panel, range, range >= 36.0f ? 12.0f : 6.0f);

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (kText.withAlpha (0.8f));
    g.drawText (T ("Spectre (dB, centré)"), (int) panel.getX() + 40, (int) panel.getY() + 4, 200, 14, juce::Justification::left);

    // Légende
    const int ly = (int) panel.getY() + 4;
    g.setColour (kMeasure);  g.drawText (T ("● mesuré"),                 (int) panel.getRight() - 330, ly, 80,  14, juce::Justification::right);
    g.setColour (refColour); g.drawText (T ("● référence (") + refName + ")",     (int) panel.getRight() - 265, ly, 170, 14, juce::Justification::right);
    g.setColour (kCorrect);  g.drawText (T ("● correction"),             (int) panel.getRight() - 92,  ly, 86,  14, juce::Justification::right);

    if (curves.valid)
    {
        drawCurve (g, panel, range, curves.measured,   kMeasure, 2.0f, false);
        drawCurve (g, panel, range, curves.target,     refColour, 2.0f, false);
    }

    drawCurve (g, panel, range, curves.correction, kCorrect, 3.0f, true);

    if (! curves.valid)
    {
        g.setColour (kText.withAlpha (0.5f));
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (T ("Aucune analyse : clique sur « Apprendre » et lance la lecture."),
                    panel.toNearestInt(), juce::Justification::centred);
    }
}
