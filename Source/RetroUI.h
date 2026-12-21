#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "MatchCurve.h"

// Habillage "boite de creme glacee napolitaine" : palette retro, potards, boutons,
// selecteurs de saveur (3 echantillons) et de cuillere (3 tailles), fond, zone du spectre.

namespace retro
{
    inline juce::String U (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    inline juce::Font serif (float h, bool bold = false, bool italic = false)
    {
        int style = juce::Font::plain;
        if (bold)   style |= juce::Font::bold;
        if (italic) style |= juce::Font::italic;
        return juce::Font (juce::FontOptions ("Georgia", h, style));
    }

    // ---- Palette ----------------------------------------------------------------------------
    const juce::Colour cream      { 0xfff4e6c8 };
    const juce::Colour creamLight { 0xfffbf3dd };
    const juce::Colour kraft      { 0xffc7a26b };
    const juce::Colour kraftLight { 0xffdcc08c };
    const juce::Colour kraftDark  { 0xff8f6a3a };
    const juce::Colour brown      { 0xff5a2e1b };
    const juce::Colour teal       { 0xff2f8f95 };
    const juce::Colour tealDark   { 0xff1f6f75 };
    const juce::Colour mint       { 0xff2e9e5b };
    const juce::Colour titlePink  { 0xffd9667f };
    const juce::Colour mustard    { 0xffe3a93b };
    const juce::Colour orange     { 0xffd9822b };
    const juce::Colour violet     { 0xff7b4bc4 };      // resultat final

    struct Flavour
    {
        juce::String name, noise;
        juce::Colour swatch, textOnSwatch, curve, bgTop, bgBottom;
    };

    // index = valeur du parametre "reference" : 0 fraise (pink), 1 vanille (white), 2 chocolat (brown)
    inline const Flavour& flavour (int index)
    {
        static const Flavour f[3] = {
            { U ("FRAISE"),   "pink noise",  juce::Colour (0xffee8fa9), brown, juce::Colour (0xffd6366b), juce::Colour (0xfffde9ee), juce::Colour (0xfff7d2dd) },
            { U ("VANILLE"),  "white noise", juce::Colour (0xfff2e4b6), brown, juce::Colour (0xffa96d0b), juce::Colour (0xfffcf5de), juce::Colour (0xfff3e6bf) },
            { U ("CHOCOLAT"), "brown noise", juce::Colour (0xff6b4429), cream, juce::Colour (0xff4a2511), juce::Colour (0xffeedfd0), juce::Colour (0xffdcc3ab) }
        };
        return f[juce::jlimit (0, 2, index)];
    }

    // ---- Geometrie de la fenetre -----------------------------------------------------------
    namespace layout
    {
        constexpr int W = 880, H = 764;
        inline juce::Rectangle<int> box()          { return { 16, 118, 848, 402 }; }
        inline juce::Rectangle<int> plot()         { return { 30, 132, 820, 280 }; }
        inline juce::Rectangle<int> flavourStrip() { return { 30, 428, 470, 80 }; }
        inline juce::Rectangle<int> scoopStrip()   { return { 520, 428, 330, 80 }; }

        // Rangee de potards : 7 cellules (0 Correction | 1-2 Low/High cut du filtre | 3-4 Low/High cut final | 5 Tone | 6 Sortie)
        constexpr int knobTop = 588;
        inline int cellW() { return (W - 32) / 7; }
        inline juce::Rectangle<int> knobCell (int i) { return { 16 + i * cellW(), knobTop, cellW(), 124 }; }
        inline juce::Rectangle<int> slopeRect (int cell) { return { 16 + cell * cellW() + 14, 714, cellW() - 28, 24 }; }
        inline juce::Rectangle<int> groupFilter() { return { 12, 574, 4 + 3 * cellW(), H - 574 - 8 }; }
        inline juce::Rectangle<int> groupFinal()  { return { 16 + 3 * cellW() + 6, 574, 4 * cellW() - 2, H - 574 - 8 }; }
    }

    // ---- Look and feel : boutons creme/turquoise, potards de cuisiniere vintage ----------------
    class RetroLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        RetroLookAndFeel()
        {
            setColour (juce::TextButton::textColourOffId, cream);
            setColour (juce::TextButton::textColourOnId,  cream);
            setColour (juce::Label::textColourId, brown);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int) override { return serif (14.0f, true); }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                                   bool highlighted, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (2.0f);
            auto c = bg;
            if (down)             c = c.darker (0.25f);
            else if (highlighted) c = c.brighter (0.10f);

            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 9.0f);

            g.setGradientFill (juce::ColourGradient (c.brighter (0.12f), 0.0f, r.getY(), c.darker (0.08f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 9.0f);

            g.setColour (cream.withAlpha (0.8f));                       // filet creme, comme le bandeau
            g.drawRoundedRectangle (r.reduced (2.5f), 7.0f, 1.1f);
            g.setColour (brown.withAlpha (0.55f));
            g.drawRoundedRectangle (r, 9.0f, 1.2f);
        }

        juce::Label* createSliderTextBox (juce::Slider& s) override
        {
            auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
            l->setFont (serif (13.0f, true));
            return l;
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float a0, float a1, juce::Slider& s) override
        {
            auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
            const float dia = juce::jmin (bounds.getWidth(), bounds.getHeight());
            const auto area = juce::Rectangle<float> (dia, dia).withCentre (bounds.getCentre());
            const float cx = area.getCentreX(), cy = area.getCentreY();
            const float ringR = dia * 0.5f - 2.0f;
            const float bodyR = ringR - 8.0f;
            const float angle = a0 + pos * (a1 - a0);

            // piste + arc de valeur
            juce::Path track;
            track.addCentredArc (cx, cy, ringR, ringR, 0.0f, a0, a1, true);
            g.setColour (kraftDark.withAlpha (0.35f));
            g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
            const float aStart = bipolar ? a0 + 0.5f * (a1 - a0) : a0;
            juce::Path val;
            val.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::jmin (aStart, angle), juce::jmax (aStart, angle), true);
            g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
            g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // corps du bouton
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.fillEllipse (cx - bodyR, cy - bodyR + 3.0f, bodyR * 2.0f, bodyR * 2.0f);

            g.setGradientFill (juce::ColourGradient (creamLight, cx - bodyR * 0.4f, cy - bodyR * 0.5f, kraftLight, cx + bodyR * 0.6f, cy + bodyR * 0.8f, true));
            g.fillEllipse (cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f);
            g.setColour (brown.withAlpha (0.8f));
            g.drawEllipse (cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.8f);
            g.setColour (brown.withAlpha (0.25f));
            g.drawEllipse (cx - bodyR + 4.0f, cy - bodyR + 4.0f, (bodyR - 4.0f) * 2.0f, (bodyR - 4.0f) * 2.0f, 1.0f);

            // repere
            juce::Path ptr;
            ptr.addRoundedRectangle (-2.2f, -bodyR + 3.0f, 4.4f, bodyR * 0.52f, 2.0f);
            g.setColour (brown);
            g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (cx, cy));

            g.setColour (brown);
            g.fillEllipse (cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);
        }
    };

    // ---- Selecteurs relies a un parametre "choix" -------------------------------------------
    class ChoiceStrip : public juce::Component
    {
    public:
        explicit ChoiceStrip (juce::RangedAudioParameter& p)
            : attachment (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
        {
            attachment.sendInitialUpdate();
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        int getIndex() const noexcept { return index; }

    protected:
        void select (int i) { attachment.setValueAsCompleteGesture ((float) i); }

        juce::ParameterAttachment attachment;
        int index = 0;
    };

    // Trois echantillons façon etiquette de la boite : chocolat | vanille | fraise
    class FlavourSelector : public ChoiceStrip
    {
    public:
        using ChoiceStrip::ChoiceStrip;

        static constexpr int paramForSlot[3] = { 2, 1, 0 };     // gauche -> droite

        void paint (juce::Graphics& g) override
        {
            g.setColour (brown.withAlpha (0.85f));
            g.setFont (serif (12.0f, true));
            g.drawText (U ("SAVEUR"), 2, 0, 120, 14, juce::Justification::left);

            for (int slot = 0; slot < 3; ++slot)
            {
                const int pi = paramForSlot[slot];
                const auto& fl = flavour (pi);
                const bool sel = (pi == index);

                auto r = slotRect (slot);
                if (sel) r = r.translated (0.0f, -4.0f);

                g.setColour (juce::Colours::black.withAlpha (sel ? 0.32f : 0.18f));
                g.fillRoundedRectangle (r.translated (0.0f, sel ? 5.0f : 3.0f), 6.0f);

                g.setGradientFill (juce::ColourGradient (fl.swatch.brighter (0.10f), 0.0f, r.getY(), fl.swatch.darker (0.10f), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r, 6.0f);

                if (! sel)
                {
                    g.setColour (kraft.withAlpha (0.30f));                  // echantillon "range" : legerement terni
                    g.fillRoundedRectangle (r, 6.0f);
                }

                g.setColour (sel ? brown : kraftDark.withAlpha (0.8f));
                g.drawRoundedRectangle (r, 6.0f, sel ? 3.0f : 1.2f);

                g.setColour (fl.textOnSwatch);
                g.setFont (serif (15.0f, true));
                g.drawText (fl.name, r.withTrimmedBottom (r.getHeight() * 0.42f).toNearestInt(), juce::Justification::centred);
                g.setFont (serif (11.5f, false, true));
                g.drawText (fl.noise, r.withTrimmedTop (r.getHeight() * 0.50f).toNearestInt(), juce::Justification::centred);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int slot = 0; slot < 3; ++slot)
                if (slotRect (slot).expanded (4.0f).contains (e.position))
                    select (paramForSlot[slot]);
        }

    private:
        juce::Rectangle<float> slotRect (int slot) const
        {
            const float gap = 10.0f;
            const float w = ((float) getWidth() - 2.0f * gap) / 3.0f;
            return { slot * (w + gap), 20.0f, w, 50.0f };
        }
    };

    // Trois tailles de cuillere : petite (1/6) | moyenne (1/3) | grosse (1/2), a la couleur de la saveur
    class ScoopSelector : public ChoiceStrip
    {
    public:
        ScoopSelector (juce::RangedAudioParameter& p, std::atomic<float>* referenceValue)
            : ChoiceStrip (p), ref (referenceValue) {}

        void paint (juce::Graphics& g) override
        {
            g.setColour (brown.withAlpha (0.85f));
            g.setFont (serif (12.0f, true));
            g.drawText (U ("CUILLÈRE"), 2, 0, 120, 14, juce::Justification::left);

            const auto& fl = flavour (ref != nullptr ? juce::roundToInt (ref->load()) : 0);

            static const float diam[3]      = { 26.0f, 36.0f, 46.0f };
            static const char* const txt[3] = { "petite · 1/6", "moyenne · 1/3", "grosse · 1/2" };

            for (int i = 0; i < 3; ++i)
            {
                const auto cell = cellRect (i);
                const bool sel = (i == index);
                const float d = diam[i], rad = d * 0.5f;
                const float cx = cell.getCentreX();
                const float baseY = 56.0f;                       // bas de la boule
                const float cy = baseY - rad;

                const auto body = sel ? fl.swatch : fl.swatch.withAlpha (0.38f);

                // collerette (le "volant" sous la boule)
                g.setColour (body.darker (0.12f));
                for (int k = 0; k < 5; ++k)
                {
                    const float bx = cx - rad * 0.78f + (float) k * (rad * 1.56f / 4.0f);
                    g.fillEllipse (bx - rad * 0.24f, baseY - rad * 0.42f, rad * 0.48f, rad * 0.48f);
                }

                // boule
                g.setColour (juce::Colours::black.withAlpha (sel ? 0.22f : 0.10f));
                g.fillEllipse (cx - rad, cy - rad + 3.0f, d, d);
                g.setGradientFill (juce::ColourGradient (body.brighter (0.15f), cx - rad * 0.4f, cy - rad * 0.5f, body.darker (0.12f), cx + rad * 0.7f, cy + rad * 0.9f, true));
                g.fillEllipse (cx - rad, cy - rad, d, d);

                g.setColour (sel ? brown : kraftDark.withAlpha (0.7f));
                g.drawEllipse (cx - rad, cy - rad, d, d, sel ? 2.4f : 1.2f);

                // reflet
                g.setColour (juce::Colours::white.withAlpha (sel ? 0.40f : 0.22f));
                g.fillEllipse (cx - rad * 0.55f, cy - rad * 0.68f, rad * 0.55f, rad * 0.34f);

                g.setColour (sel ? brown : brown.withAlpha (0.6f));
                g.setFont (serif (11.0f, sel, true));
                g.drawText (U (txt[i]), cell.withTop (60.0f).toNearestInt(), juce::Justification::centred);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < 3; ++i)
                if (cellRect (i).contains (e.position))
                    select (i);
        }

    private:
        juce::Rectangle<float> cellRect (int i) const
        {
            const float x0 = 90.0f, w = ((float) getWidth() - x0) / 3.0f;
            return { x0 + (float) i * w, 0.0f, w, (float) getHeight() };
        }

        std::atomic<float>* ref;
    };

    // Choix de pente (dB/octave) d'UNE coupure : petit interrupteur a 3 positions (6 / 12 / 24)
    class SlopeSelector : public ChoiceStrip
    {
    public:
        using ChoiceStrip::ChoiceStrip;

        void paint (juce::Graphics& g) override
        {
            const auto area = getLocalBounds().toFloat().reduced (1.0f);

            g.setColour (creamLight);
            g.fillRoundedRectangle (area, 8.0f);
            g.setColour (kraft);
            g.drawRoundedRectangle (area, 8.0f, 1.5f);

            static const char* const lab[3] = { "6", "12", "24" };
            const float w = area.getWidth() / 3.0f;
            for (int i = 0; i < 3; ++i)
            {
                const auto r = juce::Rectangle<float> (area.getX() + (float) i * w, area.getY() + 2.5f, w, area.getHeight() - 5.0f).reduced (2.0f, 0.0f);
                const bool sel = (i == index);
                if (sel)
                {
                    g.setColour (brown);
                    g.fillRoundedRectangle (r, 6.0f);
                }
                g.setColour (sel ? cream : brown.withAlpha (0.75f));
                g.setFont (serif (12.5f, true));
                g.drawText (lab[i], r.toNearestInt(), juce::Justification::centred);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto area = getLocalBounds().toFloat().reduced (1.0f);
            select (juce::jlimit (0, 2, (int) ((e.position.x - area.getX()) / (area.getWidth() / 3.0f))));
        }
    };

    // ---- Decor -----------------------------------------------------------------------------
    inline void drawFlower (juce::Graphics& g, float cx, float cy, float r, juce::Colour petal, juce::Colour centre)
    {
        g.setColour (petal);
        for (int i = 0; i < 6; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 6.0f;
            g.fillEllipse (cx + std::cos (a) * r * 0.62f - r * 0.38f, cy + std::sin (a) * r * 0.62f - r * 0.38f, r * 0.76f, r * 0.76f);
        }
        g.setColour (centre);
        g.fillEllipse (cx - r * 0.28f, cy - r * 0.28f, r * 0.56f, r * 0.56f);
    }

    inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float cx = r.getCentreX(), base = r.getBottom();

        auto ball = [&] (float x, float y, float rad, juce::Colour c)
        {
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.fillEllipse (x - rad, y - rad + 2.0f, rad * 2.0f, rad * 2.0f);
            g.setGradientFill (juce::ColourGradient (c.brighter (0.15f), x - rad * 0.4f, y - rad * 0.5f, c.darker (0.12f), x + rad * 0.7f, y + rad * 0.9f, true));
            g.fillEllipse (x - rad, y - rad, rad * 2.0f, rad * 2.0f);
            g.setColour (brown.withAlpha (0.6f));
            g.drawEllipse (x - rad, y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillEllipse (x - rad * 0.55f, y - rad * 0.68f, rad * 0.5f, rad * 0.3f);
        };

        ball (cx - 17.0f, base - 36.0f, 14.0f, flavour (2).swatch);
        ball (cx + 17.0f, base - 36.0f, 14.0f, flavour (0).swatch);
        ball (cx,         base - 42.0f, 14.5f, flavour (1).swatch);

        juce::Path bowl;
        bowl.startNewSubPath (cx - 31.0f, base - 30.0f);
        bowl.quadraticTo (cx - 29.0f, base - 8.0f, cx, base - 8.0f);
        bowl.quadraticTo (cx + 29.0f, base - 8.0f, cx + 31.0f, base - 30.0f);
        bowl.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillPath (bowl);
        g.setColour (tealDark);
        g.strokePath (bowl, juce::PathStrokeType (1.8f));
        g.drawLine (cx, base - 8.0f, cx, base - 3.0f, 2.0f);
        g.fillRoundedRectangle (cx - 13.0f, base - 4.0f, 26.0f, 4.0f, 2.0f);
    }

    // Fond statique (mis en cache par JUCE) : papier peint, titre, bandeau, boite en carton
    class BackgroundComponent : public juce::Component
    {
    public:
        BackgroundComponent()
        {
            setInterceptsMouseClicks (false, false);
            setOpaque (true);
            setBufferedToImage (true);
        }

        void paint (juce::Graphics& g) override
        {
            using namespace layout;

            // papier peint a fleurs
            g.fillAll (cream);
            for (int row = 0; row * 62 < H + 62; ++row)
                for (int col = 0; col * 76 < W + 76; ++col)
                {
                    const float x = (float) col * 76.0f + (row % 2 == 0 ? 0.0f : 38.0f);
                    const float y = (float) row * 62.0f;
                    drawFlower (g, x, y, 14.0f, ((row + col) % 2 == 0 ? mustard : orange).withAlpha (0.20f), brown.withAlpha (0.14f));
                    g.setColour (teal.withAlpha (0.10f));
                    g.fillEllipse (x + 36.0f, y + 29.0f, 7.0f, 7.0f);
                }

            // logo + titre
            drawLogo (g, { 22.0f, 6.0f, 86.0f, 66.0f });

            juce::AttributedString title;
            title.setJustification (juce::Justification::centred);
            title.append (U ("NOISE MATCH "), serif (40.0f, true), brown);
            title.append ("EQ", serif (40.0f, true), titlePink);
            title.draw (g, juce::Rectangle<float> (110.0f, 10.0f, 660.0f, 60.0f));

            // bandeau turquoise
            const juce::Rectangle<float> banner (0.0f, 76.0f, (float) W, 30.0f);
            g.setColour (teal);
            g.fillRect (banner);
            g.setColour (cream.withAlpha (0.9f));
            g.drawLine (0.0f, 79.5f, (float) W, 79.5f, 1.4f);
            g.drawLine (0.0f, 102.5f, (float) W, 102.5f, 1.4f);
            g.setFont (serif (16.0f, true));
            g.drawText (U ("—  TROIS SAVEURS, UNE BOÎTE  —"), banner.toNearestInt(), juce::Justification::centred);

            // cadres des deux sections de commandes : FILTRE (calcul de la correction) / RESULTAT FINAL
            auto frame = [&] (juce::Rectangle<int> r, const juce::String& title)
            {
                const auto rf = r.toFloat();
                g.setColour (creamLight.withAlpha (0.60f));
                g.fillRoundedRectangle (rf, 10.0f);
                g.setColour (kraftDark.withAlpha (0.65f));
                g.drawRoundedRectangle (rf, 10.0f, 1.4f);

                const auto font = serif (12.0f, true);
                const float tw = (float) juce::GlyphArrangement::getStringWidthInt (font, title) + 22.0f;
                const juce::Rectangle<float> tab (rf.getX() + 16.0f, rf.getY() - 10.0f, tw, 20.0f);
                g.setColour (teal);
                g.fillRoundedRectangle (tab, 5.0f);
                g.setColour (cream.withAlpha (0.9f));
                g.drawRoundedRectangle (tab.reduced (1.5f), 4.0f, 1.0f);
                g.setFont (font);
                g.drawText (title, tab.toNearestInt(), juce::Justification::centred);
            };
            frame (layout::groupFilter(), U ("FILTRE"));
            frame (layout::groupFinal(),  U ("RÉSULTAT FINAL"));

            g.setColour (brown.withAlpha (0.7f));
            g.setFont (serif (10.5f, false, true));
            for (int cell = 1; cell <= 4; ++cell)
            {
                const auto r = layout::slopeRect (cell);
                g.drawText (U ("pente dB/oct"), r.getX() - 6, r.getBottom() + 1, r.getWidth() + 12, 13, juce::Justification::centred);
            }

            // boite en carton
            const auto box = layout::box().toFloat();
            for (int i = 0; i < 6; ++i)
            {
                g.setColour (juce::Colours::black.withAlpha (0.045f));
                g.fillRoundedRectangle (box.translated (0.0f, 4.0f + (float) i).expanded ((float) i * 0.9f), 14.0f);
            }

            g.setGradientFill (juce::ColourGradient (kraftLight, 0.0f, box.getY(), kraft, 0.0f, box.getBottom(), false));
            g.fillRoundedRectangle (box, 12.0f);

            juce::Random rnd (7);                                          // fibres du carton
            g.setColour (kraftDark.withAlpha (0.07f));
            for (int i = 0; i < 260; ++i)
            {
                const float x = box.getX() + rnd.nextFloat() * box.getWidth();
                const float y = box.getY() + rnd.nextFloat() * box.getHeight();
                g.drawLine (x, y, x + 4.0f + rnd.nextFloat() * 10.0f, y + rnd.nextFloat() * 1.5f, 1.0f);
            }

            g.setColour (kraftDark);
            g.drawRoundedRectangle (box.reduced (1.2f), 12.0f, 2.6f);
            g.setColour (kraftDark.withAlpha (0.45f));
            g.drawRoundedRectangle (box.reduced (7.0f), 8.0f, 1.0f);

            // separation glace / face avant de la boite
            const float yl = (float) layout::plot().getBottom() + 8.0f;
            g.setColour (kraftDark.withAlpha (0.55f));
            g.drawLine (box.getX() + 8.0f, yl, box.getRight() - 8.0f, yl, 1.4f);
            g.setColour (kraftLight.withAlpha (0.8f));
            g.drawLine (box.getX() + 8.0f, yl + 1.5f, box.getRight() - 8.0f, yl + 1.5f, 1.0f);
        }
    };

    // ---- Zone du spectre : la "glace" a la couleur de la saveur --------------------------------
    class PlotComponent : public juce::Component
    {
    public:
        // levelDb : gain de niveau applique apres le filtre (Sortie + Auto-Gain), pris en compte dans le resultat final
        void update (const nm::Curves& c, int referenceIndex, float levelDb)
        {
            curves = c;
            ref = referenceIndex;
            level = levelDb;
            repaint();
        }

        // Etat partage (sauvegarde avec le projet) des lignes visibles : bits 0..3
        void setMaskPointer (std::atomic<int>* m) { mask = m; }

        void mouseMove (const juce::MouseEvent& e) override
        {
            setMouseCursor (legendHit (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int i = legendHit (e.position);
            if (i >= 0 && mask != nullptr)
            {
                mask->store (mask->load() ^ (1 << i));
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            const auto& fl = flavour (ref);
            const auto area = getLocalBounds().toFloat();

            g.setGradientFill (juce::ColourGradient (fl.bgTop, 0.0f, area.getY(), fl.bgBottom, 0.0f, area.getBottom(), false));
            g.fillRoundedRectangle (area, 8.0f);

            // echelle : mesure, cible et ecart "miroir" uniquement (ne bouge pas avec les reglages)
            float maxAbs = 0.0f;
            if (curves.valid)
                for (int i = 0; i < nm::kGridSize; ++i)
                    maxAbs = std::max ({ maxAbs, std::abs (curves.measured[(size_t) i]), std::abs (curves.target[(size_t) i]),
                                                 std::abs (curves.target[(size_t) i] - curves.measured[(size_t) i]) });

            const float range = juce::jlimit (24.0f, 60.0f, std::ceil (maxAbs / 6.0f) * 6.0f);
            const float step  = range >= 36.0f ? 12.0f : 6.0f;

            // grille
            g.setFont (serif (11.0f));
            for (float db = -range; db <= range + 0.01f; db += step)
            {
                const float y = yForDb (area, db, range);
                g.setColour (brown.withAlpha (std::abs (db) < 0.01f ? 0.45f : 0.14f));
                g.drawHorizontalLine ((int) y, area.getX() + 4.0f, area.getRight() - 4.0f);
                if (y > area.getY() + 16.0f && y < area.getBottom() - 20.0f)        // pas d'etiquette collee aux bords
                {
                    g.setColour (brown.withAlpha (0.65f));
                    g.drawText (juce::String ((int) db), (int) area.getX() + 6, (int) y - 12, 34, 12, juce::Justification::left);
                }
            }

            static const double freqs[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
            for (double f : freqs)
            {
                const float x = xForFreq (area, f);
                g.setColour (brown.withAlpha (0.14f));
                g.drawVerticalLine ((int) x, area.getY() + 4.0f, area.getBottom() - 4.0f);
                const juce::String label = f >= 1000 ? juce::String (f / 1000.0, (f >= 10000 || std::fmod (f, 1000.0) == 0.0) ? 0 : 1) + "k"
                                                     : juce::String ((int) f);
                g.setColour (brown.withAlpha (0.65f));
                const float lx = juce::jlimit (area.getX() + 3.0f, area.getRight() - 39.0f, x - 18.0f);   // reste dans le cadre
                g.drawText (label, (int) lx, (int) area.getBottom() - 15, 36, 12, juce::Justification::centred);
            }

            // legende cliquable : un clic sur le nom affiche / masque la ligne
            const int visible = mask != nullptr ? mask->load() : 15;
            struct Item { juce::String text; juce::Colour colour; };
            const Item items[4] = { { U ("mesuré"), teal },
                                    { U ("référence (") + fl.noise + ")", fl.curve },
                                    { U ("correction"), mint },
                                    { U ("résultat final"), violet } };
            const juce::Font lf = serif (12.0f, false, true);
            float x = area.getRight() - 12.0f;
            for (int i = 3; i >= 0; --i)
            {
                const bool on = ((visible >> i) & 1) != 0;
                const float tw = (float) juce::GlyphArrangement::getStringWidthInt (lf, items[i].text) + 2.0f;
                const float textX = x - tw;
                const float dotX = textX - 12.0f;
                legendRects[(size_t) i] = juce::Rectangle<float> (dotX - 4.0f, 4.0f, (x + 4.0f) - (dotX - 4.0f), 20.0f);

                g.setColour (brown.withAlpha (on ? 0.85f : 0.38f));
                g.setFont (lf);
                g.drawText (items[i].text, (int) textX, 7, (int) tw + 2, 15, juce::Justification::left);

                g.setColour (items[i].colour.withAlpha (on ? 1.0f : 0.55f));
                if (on) g.fillEllipse (dotX, 11.0f, 8.0f, 8.0f);
                else    g.drawEllipse (dotX + 0.75f, 11.75f, 6.5f, 6.5f, 1.5f);

                x = dotX - 14.0f;
            }
            g.setColour (brown.withAlpha (0.8f));
            g.setFont (serif (12.0f, true));
            g.drawText (U ("Spectre (dB, centré)"), 44, 7, 220, 15, juce::Justification::left);

            // le resultat final est dessine en premier : quand il rejoint la reference, celle-ci reste visible par-dessus
            if ((visible & 8) != 0)
            {
                // Resultat final = spectre de SORTIE : spectre mesure + (correction + Tone + coupures finales) + gain.
                // Sans analyse, on montre seulement la reponse du plugin (la source est inconnue).
                std::array<float, nm::kGridSize> result {};
                for (int i = 0; i < nm::kGridSize; ++i)
                    result[(size_t) i] = (curves.valid ? curves.measured[(size_t) i] : 0.0f) + curves.total[(size_t) i] + level;
                drawCurve (g, area, range, result, violet, 3.4f, false);
            }

            if (curves.valid)
            {
                if ((visible & 1) != 0) drawCurve (g, area, range, curves.measured, teal, 2.0f, false);
                if ((visible & 2) != 0) drawCurve (g, area, range, curves.target, fl.curve, 2.2f, false);
            }

            if ((visible & 4) != 0) drawCurve (g, area, range, curves.correction, mint, 3.0f, true);

            if (! curves.valid)
            {
                g.setColour (brown.withAlpha (0.55f));
                g.setFont (serif (16.0f, false, true));
                g.drawText (U ("Aucune analyse : clique sur « Apprendre » et lance la lecture."),
                            area.toNearestInt(), juce::Justification::centred);
            }

            g.setColour (kraftDark.withAlpha (0.75f));                       // bord "decoupe" dans la glace
            g.drawRoundedRectangle (area.reduced (0.8f), 8.0f, 1.6f);
        }

    private:
        static float xForFreq (juce::Rectangle<float> r, double f)
        {
            return r.getX() + r.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
        }

        static float yForDb (juce::Rectangle<float> r, float db, float range)
        {
            return r.getCentreY() - (db / range) * (r.getHeight() * 0.5f);
        }

        void drawCurve (juce::Graphics& g, juce::Rectangle<float> area, float range,
                        const std::array<float, nm::kGridSize>& data, juce::Colour colour, float thickness, bool fill)
        {
            const auto clip = area.reduced (0.0f, 2.0f);
            juce::Path p;
            for (int i = 0; i < nm::kGridSize; ++i)
            {
                const float x = xForFreq (area, nm::gridFreq (i));
                const float y = juce::jlimit (clip.getY(), clip.getBottom(), yForDb (area, data[(size_t) i], range));
                if (i == 0) p.startNewSubPath (x, y);
                else        p.lineTo (x, y);
            }

            if (fill)
            {
                juce::Path f (p);
                f.lineTo (xForFreq (area, nm::gridFreq (nm::kGridSize - 1)), area.getCentreY());
                f.lineTo (xForFreq (area, nm::gridFreq (0)), area.getCentreY());
                f.closeSubPath();
                g.setColour (colour.withAlpha (0.16f));
                g.fillPath (f);
            }

            g.setColour (colour);
            g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        int legendHit (juce::Point<float> p) const
        {
            for (int i = 0; i < 4; ++i)
                if (legendRects[(size_t) i].contains (p))
                    return i;
            return -1;
        }

        nm::Curves curves;
        int ref = 0;
        float level = 0.0f;
        std::atomic<int>* mask = nullptr;
        std::array<juce::Rectangle<float>, 4> legendRects {};
    };
}
