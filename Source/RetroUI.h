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
    const juce::Colour cream      { 0xffefe0bf };
    const juce::Colour creamLight { 0xfff8f0dc };
    const juce::Colour kraft      { 0xffb98f57 };
    const juce::Colour kraftLight { 0xffd2b27a };
    const juce::Colour kraftDark  { 0xff7a5731 };
    const juce::Colour brown      { 0xff4f2917 };
    const juce::Colour teal       { 0xff2b7f86 };
    const juce::Colour tealDark   { 0xff1c5f66 };
    const juce::Colour mint       { 0xff2e9e5b };
    const juce::Colour titlePink  { 0xffb84a62 };
    const juce::Colour mustard    { 0xffc99a2e };
    const juce::Colour orange     { 0xffb8641f };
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
            { U ("FRAISE"),   "pink noise",  juce::Colour (0xffe88da4), brown, juce::Colour (0xffc2284f), juce::Colour (0xfffbebee), juce::Colour (0xfff1d5dc) },
            { U ("VANILLE"),  "white noise", juce::Colour (0xfff3eee1), brown, juce::Colour (0xff86704f), juce::Colour (0xfffcfaf5), juce::Colour (0xffeeeadf) },
            { U ("CHOCOLAT"), "brown noise", juce::Colour (0xff5e3a24), cream, juce::Colour (0xff3f1f0e), juce::Colour (0xfff0e4d8), juce::Colour (0xffdcc7b3) }
        };
        return f[juce::jlimit (0, 2, index)];
    }

    // ---- Geometrie de la fenetre -----------------------------------------------------------
    namespace layout
    {
        constexpr int W = 880, H = 764;
        constexpr int bannerY = 72, bannerH = 42;       // bandeau turquoise (contient Apprendre / slogan / Reinitialiser)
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
            auto r = b.getLocalBounds().toFloat().reduced (1.5f);
            auto c = bg;
            if (down)             c = c.darker (0.2f);
            else if (highlighted) c = c.brighter (0.08f);

            g.setColour (juce::Colours::black.withAlpha (0.32f));
            g.fillRoundedRectangle (r.translated (0.0f, 1.8f), 5.0f);

            g.setGradientFill (juce::ColourGradient (c.brighter (0.10f), 0.0f, r.getY(), c.darker (0.10f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 5.0f);

            g.setColour (juce::Colours::white.withAlpha (0.28f));          // filet de relief
            g.drawRoundedRectangle (r.reduced (2.5f), 3.0f, 1.0f);
            g.setColour (brown.withAlpha (0.75f));
            g.drawRoundedRectangle (r, 5.0f, 1.4f);
        }

        juce::Label* createSliderTextBox (juce::Slider& s) override
        {
            auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
            l->setFont (serif (13.0f, true));
            return l;
        }

        // Bouton de four ancien en bakelite : jupe cannelee, face gravee, repere en ivoire, graduations
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float a0, float a1, juce::Slider& s) override
        {
            const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
            const float dia = juce::jmin (bounds.getWidth(), bounds.getHeight());
            const auto area = juce::Rectangle<float> (dia, dia).withCentre (bounds.getCentre());
            const float cx = area.getCentreX(), cy = area.getCentreY();
            const float outerR = dia * 0.5f - 1.5f;                 // arc de valeur
            const float bodyR  = outerR - 14.0f;                    // corps du bouton
            const float angle  = a0 + pos * (a1 - a0);

            // piste + arc de valeur
            juce::Path track;
            track.addCentredArc (cx, cy, outerR, outerR, 0.0f, a0, a1, true);
            g.setColour (kraftDark.withAlpha (0.35f));
            g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
            const float aStart = bipolar ? a0 + 0.5f * (a1 - a0) : a0;
            juce::Path val;
            val.addCentredArc (cx, cy, outerR, outerR, 0.0f, juce::jmin (aStart, angle), juce::jmax (aStart, angle), true);
            g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
            g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // graduations
            for (int i = 0; i <= 10; ++i)
            {
                const float a  = a0 + (float) i / 10.0f * (a1 - a0);
                const float r1 = outerR - 5.5f;
                const float r2 = outerR - (i % 5 == 0 ? 10.5f : 8.5f);
                g.setColour (brown.withAlpha (0.65f));
                g.drawLine (cx + std::sin (a) * r1, cy - std::cos (a) * r1, cx + std::sin (a) * r2, cy - std::cos (a) * r2, i % 5 == 0 ? 1.8f : 1.0f);
            }

            // ombre portee
            g.setColour (juce::Colours::black.withAlpha (0.38f));
            g.fillEllipse (cx - bodyR - 1.0f, cy - bodyR + 3.0f, bodyR * 2.0f + 2.0f, bodyR * 2.0f + 2.0f);

            // jupe cannelee (bord crante)
            juce::Path skirt;
            const int lobes = 18, steps = lobes * 10;
            for (int k = 0; k <= steps; ++k)
            {
                const float t  = (float) k / (float) steps * juce::MathConstants<float>::twoPi;
                const float rr = bodyR + 1.8f * std::cos ((float) lobes * t);
                const float px = cx + std::sin (t) * rr, py = cy - std::cos (t) * rr;
                if (k == 0) skirt.startNewSubPath (px, py);
                else        skirt.lineTo (px, py);
            }
            skirt.closeSubPath();

            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff75503a), cx - bodyR * 0.5f, cy - bodyR * 0.6f,
                                                     juce::Colour (0xff1a0e07), cx + bodyR * 0.7f, cy + bodyR * 0.8f, true));
            g.fillPath (skirt);
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.strokePath (skirt, juce::PathStrokeType (1.2f));

            // face
            const float faceR = bodyR * 0.74f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8d654a), cx - faceR * 0.5f, cy - faceR * 0.6f,
                                                     juce::Colour (0xff2b190e), cx + faceR * 0.6f, cy + faceR * 0.8f, true));
            g.fillEllipse (cx - faceR, cy - faceR, faceR * 2.0f, faceR * 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.drawEllipse (cx - faceR, cy - faceR, faceR * 2.0f, faceR * 2.0f, 1.2f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));       // rainure gravee
            g.drawEllipse (cx - faceR * 0.62f, cy - faceR * 0.62f, faceR * 1.24f, faceR * 1.24f, 1.0f);

            // repere : ergot d'ivoire qui s'elargit vers le bord
            juce::Path lug;
            const float rIn = faceR * 0.30f, rOut = faceR * 0.97f;
            lug.startNewSubPath (-3.0f, -rIn);
            lug.lineTo (3.0f, -rIn);
            lug.lineTo (5.5f, -rOut);
            lug.lineTo (-5.5f, -rOut);
            lug.closeSubPath();
            const auto tf = juce::AffineTransform::rotation (angle).translated (cx, cy);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillPath (lug, tf.translated (0.9f, 1.3f));
            g.setColour (juce::Colour (0xfff1e4c2));
            g.fillPath (lug, tf);
            g.setColour (brown.withAlpha (0.7f));
            g.strokePath (lug, juce::PathStrokeType (0.8f), tf);

            // reflet sur la jupe
            juce::Path hl;
            hl.addCentredArc (cx, cy, bodyR * 0.9f, bodyR * 0.9f, 0.0f, -2.4f, -1.0f, true);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.strokePath (hl, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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

            static const juce::Colour speck[3] = { juce::Colour (0xffa81f45), juce::Colour (0xff3a2412), juce::Colour (0xffa57650) };

            for (int slot = 0; slot < 3; ++slot)
            {
                const int pi = paramForSlot[slot];
                const auto& fl = flavour (pi);
                const bool sel = (pi == index);

                auto r = slotRect (slot);
                if (sel) r = r.translated (0.0f, -4.0f);

                g.setColour (juce::Colours::black.withAlpha (sel ? 0.32f : 0.18f));
                g.fillRoundedRectangle (r.translated (0.0f, sel ? 5.0f : 3.0f), 5.0f);

                g.setGradientFill (juce::ColourGradient (fl.swatch.brighter (0.10f), 0.0f, r.getY(), fl.swatch.darker (0.12f), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r, 5.0f);

                // grain de la creme glacee (pepites, graines, vanille) : texture propre a chaque saveur
                {
                    juce::Graphics::ScopedSaveState ss (g);
                    juce::Path clip; clip.addRoundedRectangle (r, 5.0f);
                    g.reduceClipRegion (clip);
                    juce::Random rnd (4000 + pi);
                    const int n = (int) (r.getWidth() * r.getHeight() / 42.0f);
                    for (int k = 0; k < n; ++k)
                    {
                        const float px = r.getX() + rnd.nextFloat() * r.getWidth();
                        const float py = r.getY() + rnd.nextFloat() * r.getHeight();
                        const float sz = 0.8f + rnd.nextFloat() * 1.5f;
                        g.setColour (speck[pi].withAlpha (0.12f + 0.30f * rnd.nextFloat()));
                        g.fillEllipse (px, py, sz, sz);
                    }
                    g.setColour (juce::Colours::white.withAlpha (0.12f));                  // reflet du dessus
                    g.fillRect (r.withHeight (r.getHeight() * 0.28f));
                }

                if (! sel)
                {
                    g.setColour (kraft.withAlpha (0.30f));                  // echantillon "range" : legerement terni
                    g.fillRoundedRectangle (r, 5.0f);
                }

                g.setColour (sel ? brown : kraftDark.withAlpha (0.8f));
                g.drawRoundedRectangle (r, 5.0f, sel ? 3.0f : 1.2f);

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

    // Cuillere a glace vintage (coupelle en metal, manche turquoise) avec sa boule de creme glacee.
    // cx : centre de la coupelle, baseY : bas de la coupelle, R : rayon de la coupelle (taille de la cuillere).
    inline void drawScoop (juce::Graphics& g, float cx, float baseY, float R, int flavourIdx)
    {
        const auto& fl = flavour (flavourIdx);
        const float halfPi = juce::MathConstants<float>::halfPi;
        const float twoPi  = juce::MathConstants<float>::twoPi;
        const float ry = R * 0.30f;
        const float rimY = baseY - R * 0.95f;

        // ombre portee sur la table
        g.setColour (juce::Colours::black.withAlpha (0.20f));
        g.fillEllipse (cx - R * 0.95f, baseY - R * 0.10f, R * 3.1f, R * 0.34f);

        // manche (derriere la coupelle)
        {
            const float a = 0.50f, len = R * 1.60f;
            const float x0 = cx + R * 0.82f, y0 = rimY + R * 0.45f;
            const float x1 = x0 + std::cos (a) * len, y1 = y0 + std::sin (a) * len;
            const float wdt = R * 0.44f;

            juce::Path hp;
            hp.startNewSubPath (x0, y0);
            hp.lineTo (x1, y1);
            g.setColour (juce::Colour (0xff17525a));
            g.strokePath (hp, juce::PathStrokeType (wdt + 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colour (0xff35949a));
            g.strokePath (hp, juce::PathStrokeType (wdt, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            juce::Path hl;                                              // reflet le long du manche
            hl.startNewSubPath (x0 + 2.0f, y0 - wdt * 0.20f);
            hl.lineTo (x1 - 1.0f, y1 - wdt * 0.20f);
            g.setColour (juce::Colours::white.withAlpha (0.30f));
            g.strokePath (hl, juce::PathStrokeType (wdt * 0.20f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            juce::Path vir;                                             // virole en metal
            vir.startNewSubPath (x0, y0);
            vir.lineTo (x0 + std::cos (a) * R * 0.34f, y0 + std::sin (a) * R * 0.34f);
            g.setColour (juce::Colour (0xffb9c1c5));
            g.strokePath (vir, juce::PathStrokeType (wdt + 1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colour (0xff4a545a).withAlpha (0.8f));
            g.strokePath (vir, juce::PathStrokeType (0.8f));
        }

        // bord arriere de la coupelle (cache en grande partie par la boule)
        {
            juce::Path back;
            back.addCentredArc (cx, rimY, R, ry, 0.0f, 3.0f * halfPi, 5.0f * halfPi, true);
            g.setColour (juce::Colour (0xff4a545a).withAlpha (0.9f));
            g.strokePath (back, juce::PathStrokeType (1.4f));
        }

        // boule de creme glacee
        const juce::Point<float> dc (cx, rimY - R * 0.22f);
        const float dr = R * 1.0f;
        g.setGradientFill (juce::ColourGradient (fl.swatch.brighter (0.22f), dc.x - dr * 0.45f, dc.y - dr * 0.55f,
                                                 fl.swatch.darker (0.32f), dc.x + dr * 0.7f, dc.y + dr * 0.9f, true));
        g.fillEllipse (dc.x - dr, dc.y - dr, dr * 2.0f, dr * 2.0f);
        g.setColour (fl.swatch.darker (0.75f).withAlpha (0.55f));
        g.drawEllipse (dc.x - dr, dc.y - dr, dr * 2.0f, dr * 2.0f, 1.0f);

        for (int k = 0; k < 3; ++k)                                     // stries laissees par la cuillere
        {
            juce::Path st;
            st.addCentredArc (dc.x, dc.y, dr * (0.55f + 0.16f * (float) k), dr * (0.42f + 0.16f * (float) k), 0.0f, -2.5f + 0.25f * (float) k, -0.6f + 0.15f * (float) k, true);
            g.setColour (fl.swatch.darker (0.55f).withAlpha (0.22f));
            g.strokePath (st, juce::PathStrokeType (1.0f));
        }

        {
            static const juce::Colour fleck[3] = { juce::Colour (0xffa81f45), juce::Colour (0xff3a2412), juce::Colour (0xffa57650) };
            juce::Random rnd (flavourIdx * 37 + (int) R);
            const int n = (int) (R * 1.4f);
            for (int k = 0; k < n; ++k)                                 // graines, vanille, pepites
            {
                const float dist = std::sqrt (rnd.nextFloat()) * dr * 0.86f;
                const float ang = rnd.nextFloat() * twoPi;
                const float px = dc.x + std::cos (ang) * dist;
                const float py = dc.y - std::abs (std::sin (ang)) * dist;
                g.setColour (fleck[juce::jlimit (0, 2, flavourIdx)].withAlpha (0.35f + 0.35f * rnd.nextFloat()));
                g.fillEllipse (px, py, 1.2f + rnd.nextFloat() * 0.8f, 1.2f + rnd.nextFloat() * 0.8f);
            }
        }

        g.setColour (juce::Colours::white.withAlpha (0.38f));          // reflet
        g.fillEllipse (dc.x - dr * 0.58f, dc.y - dr * 0.80f, dr * 0.55f, dr * 0.30f);

        // coupelle (recouvre le bas de la boule) : metal brosse
        juce::Path cup;
        cup.addCentredArc (cx, rimY, R, ry, 0.0f, halfPi, 3.0f * halfPi, true);
        cup.cubicTo (cx - R, rimY + R * 0.62f, cx - R * 0.52f, baseY, cx, baseY);
        cup.cubicTo (cx + R * 0.52f, baseY, cx + R, rimY + R * 0.62f, cx + R, rimY);
        cup.closeSubPath();

        juce::ColourGradient metal (juce::Colour (0xffb8c0c4), cx - R, rimY, juce::Colour (0xff4f585d), cx + R, rimY + R * 0.4f, false);
        metal.addColour (0.30, juce::Colour (0xfff2f5f6));
        metal.addColour (0.55, juce::Colour (0xff9aa3a8));
        g.setGradientFill (metal);
        g.fillPath (cup);
        g.setColour (juce::Colour (0xff343c42).withAlpha (0.95f));
        g.strokePath (cup, juce::PathStrokeType (1.2f));

        juce::Path lip;                                                 // levre avant, brillante
        lip.addCentredArc (cx, rimY, R, ry, 0.0f, halfPi, 3.0f * halfPi, true);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.strokePath (lip, juce::PathStrokeType (1.5f));

        g.setColour (juce::Colours::white.withAlpha (0.35f));          // reflet sur la coupelle
        g.fillEllipse (cx - R * 0.62f, rimY + R * 0.28f, R * 0.40f, R * 0.22f);
    }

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

            const int flavourIdx = ref != nullptr ? juce::jlimit (0, 2, juce::roundToInt (ref->load())) : 0;

            static const float radius[3]    = { 13.0f, 18.0f, 23.0f };
            static const char* const txt[3] = { "petite · 1/6", "moyenne · 1/3", "grosse · 1/2" };

            for (int i = 0; i < 3; ++i)
            {
                const auto cell = cellRect (i);
                const bool sel = (i == index);
                const float R = radius[i];

                if (sel)                                                 // l'emplacement choisi est "creuse" dans le carton
                {
                    g.setColour (kraftDark.withAlpha (0.22f));
                    g.fillRoundedRectangle (cell.reduced (3.0f, 4.0f), 7.0f);
                    g.setColour (brown.withAlpha (0.55f));
                    g.drawRoundedRectangle (cell.reduced (3.0f, 4.0f), 7.0f, 1.3f);
                }

                if (! sel)
                    g.beginTransparencyLayer (0.55f);
                drawScoop (g, cell.getCentreX() - R * 0.68f, 54.0f, R, flavourIdx);
                if (! sel)
                    g.endTransparencyLayer();

                g.setColour (sel ? brown : brown.withAlpha (0.6f));
                g.setFont (serif (11.0f, sel, true));
                g.drawText (U (txt[i]), cell.withTop (64.0f).toNearestInt(), juce::Justification::centred);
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
            const float x0 = 74.0f, w = ((float) getWidth() - x0) / 3.0f;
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
            g.fillRoundedRectangle (area, 4.0f);
            g.setColour (kraftDark.withAlpha (0.8f));
            g.drawRoundedRectangle (area, 4.0f, 1.4f);

            static const char* const lab[3] = { "6", "12", "24" };
            const float w = area.getWidth() / 3.0f;
            for (int i = 0; i < 3; ++i)
            {
                const auto r = juce::Rectangle<float> (area.getX() + (float) i * w, area.getY() + 2.5f, w, area.getHeight() - 5.0f).reduced (2.0f, 0.0f);
                const bool sel = (i == index);
                if (sel)
                {
                    g.setColour (brown);
                    g.fillRoundedRectangle (r, 3.0f);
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

            // --- papier peint : petites fleurs sobres (tons terre), grain de papier, vignettage -----------------
            g.fillAll (cream);
            for (int row = 0; row * 58 < H + 58; ++row)
                for (int col = 0; col * 70 < W + 70; ++col)
                {
                    const float x = (float) col * 70.0f + (row % 2 == 0 ? 0.0f : 35.0f);
                    const float y = (float) row * 58.0f;
                    drawFlower (g, x, y, 11.0f, ((row + col) % 2 == 0 ? mustard : orange).withAlpha (0.14f), brown.withAlpha (0.11f));
                    g.setColour (tealDark.withAlpha (0.08f));
                    g.fillEllipse (x + 33.0f, y + 27.0f, 5.0f, 5.0f);
                }

            {
                juce::Random rnd (11);
                for (int i = 0; i < 9000; ++i)
                {
                    g.setColour ((i % 3 == 0 ? juce::Colours::white : brown).withAlpha (0.03f + 0.05f * rnd.nextFloat()));
                    g.fillRect (rnd.nextFloat() * (float) W, rnd.nextFloat() * (float) H, 1.0f + (i % 4 == 0 ? 1.0f : 0.0f), 1.0f);
                }
                for (int i = 0; i < 160; ++i)                              // fibres du papier
                {
                    const float x = rnd.nextFloat() * (float) W, y = rnd.nextFloat() * (float) H;
                    g.setColour (brown.withAlpha (0.05f));
                    g.drawLine (x, y, x + 6.0f + rnd.nextFloat() * 14.0f, y + (rnd.nextFloat() - 0.5f) * 4.0f, 0.8f);
                }
            }

            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, (float) W * 0.5f, (float) H * 0.45f,
                                                     brown.withAlpha (0.20f), 0.0f, 0.0f, true));
            g.fillRect (0, 0, W, H);

            // --- logo + titre (avec ombre portee, comme une enseigne imprimee) --------------------------------
            drawLogo (g, { 22.0f, 4.0f, 86.0f, 66.0f });

            auto drawTitle = [&] (juce::Rectangle<float> r, juce::Colour c1, juce::Colour c2)
            {
                juce::AttributedString title;
                title.setJustification (juce::Justification::centred);
                title.append (U ("NOISE MATCH "), serif (42.0f, true), c1);
                title.append ("EQ", serif (42.0f, true), c2);
                title.draw (g, r);
            };
            drawTitle (juce::Rectangle<float> (112.0f, 7.0f, 660.0f, 60.0f), brown.withAlpha (0.28f), brown.withAlpha (0.28f));
            drawTitle (juce::Rectangle<float> (110.0f, 4.0f, 660.0f, 60.0f), brown, titlePink);

            // --- bandeau turquoise : bouton gauche | slogan | bouton droit ------------------------------------
            const juce::Rectangle<float> banner (0.0f, (float) bannerY, (float) W, (float) bannerH);
            g.setColour (teal);
            g.fillRect (banner);
            g.setColour (juce::Colours::black.withAlpha (0.07f));         // fines rayures de toile
            for (float yy = banner.getY(); yy < banner.getBottom(); yy += 3.0f)
                g.drawHorizontalLine ((int) yy, 0.0f, (float) W);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.28f), 0.0f, banner.getBottom(),
                                                     juce::Colours::transparentBlack, 0.0f, banner.getBottom() + 7.0f, false));
            g.fillRect (0.0f, banner.getBottom(), (float) W, 7.0f);
            g.setColour (cream.withAlpha (0.85f));
            g.drawLine (0.0f, banner.getY() + 3.5f, (float) W, banner.getY() + 3.5f, 1.3f);
            g.drawLine (0.0f, banner.getBottom() - 3.5f, (float) W, banner.getBottom() - 3.5f, 1.3f);

            g.setFont (serif (17.0f, true));
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.drawText (U ("—  TROIS SAVEURS, UNE BOÎTE  —"), juce::Rectangle<int> (181, bannerY + 1, W - 362, bannerH), juce::Justification::centred);
            g.setColour (cream);
            g.drawText (U ("—  TROIS SAVEURS, UNE BOÎTE  —"), juce::Rectangle<int> (180, bannerY, W - 360, bannerH), juce::Justification::centred);

            // --- sections de commandes : FILTRE / RESULTAT FINAL ----------------------------------------------
            auto frame = [&] (juce::Rectangle<int> r, const juce::String& title)
            {
                const auto rf = r.toFloat();
                g.setColour (creamLight.withAlpha (0.50f));
                g.fillRoundedRectangle (rf, 6.0f);
                g.setColour (kraftDark.withAlpha (0.75f));
                g.drawRoundedRectangle (rf, 6.0f, 1.6f);
                g.setColour (kraftDark.withAlpha (0.30f));
                g.drawRoundedRectangle (rf.reduced (3.5f), 4.0f, 1.0f);

                const auto font = serif (12.0f, true);
                const float tw = (float) juce::GlyphArrangement::getStringWidthInt (font, title) + 22.0f;
                const juce::Rectangle<float> tab (rf.getX() + 16.0f, rf.getY() - 10.0f, tw, 20.0f);
                g.setColour (teal);
                g.fillRoundedRectangle (tab, 3.0f);
                g.setColour (cream.withAlpha (0.9f));
                g.drawRoundedRectangle (tab.reduced (1.5f), 2.0f, 1.0f);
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

            // --- boite en carton --------------------------------------------------------------------------------
            const auto box = layout::box().toFloat();
            for (int i = 0; i < 7; ++i)
            {
                g.setColour (juce::Colours::black.withAlpha (0.05f));
                g.fillRoundedRectangle (box.translated (0.0f, 4.0f + (float) i).expanded ((float) i * 0.9f), 12.0f);
            }

            g.setGradientFill (juce::ColourGradient (kraftLight, 0.0f, box.getY(), kraft, 0.0f, box.getBottom(), false));
            g.fillRoundedRectangle (box, 9.0f);

            {
                juce::Graphics::ScopedSaveState ss (g);
                juce::Path clip; clip.addRoundedRectangle (box, 9.0f);
                g.reduceClipRegion (clip);

                g.setColour (kraftDark.withAlpha (0.045f));                // cannelures du carton
                for (float yy = box.getY(); yy < box.getBottom(); yy += 4.0f)
                    g.drawHorizontalLine ((int) yy, box.getX(), box.getRight());

                juce::Random rnd (7);                                      // fibres, taches
                for (int i = 0; i < 900; ++i)
                {
                    const float x = box.getX() + rnd.nextFloat() * box.getWidth();
                    const float y = box.getY() + rnd.nextFloat() * box.getHeight();
                    g.setColour ((i % 5 == 0 ? juce::Colours::white : kraftDark).withAlpha (0.07f + 0.05f * rnd.nextFloat()));
                    g.drawLine (x, y, x + 3.0f + rnd.nextFloat() * 11.0f, y + rnd.nextFloat() * 1.6f, 1.0f);
                }
                for (int i = 0; i < 14; ++i)                               // salissures douces
                {
                    const float x = box.getX() + rnd.nextFloat() * box.getWidth();
                    const float y = box.getY() + rnd.nextFloat() * box.getHeight();
                    g.setGradientFill (juce::ColourGradient (brown.withAlpha (0.06f), x, y, juce::Colours::transparentBlack, x + 40.0f, y, true));
                    g.fillEllipse (x - 40.0f, y - 40.0f, 80.0f, 80.0f);
                }

                g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, box.getCentreX(), box.getCentreY(),
                                                         brown.withAlpha (0.30f), box.getX(), box.getY(), true));    // bords uses
                g.fillRect (box);
            }

            g.setColour (kraftDark);
            g.drawRoundedRectangle (box.reduced (1.2f), 9.0f, 2.6f);
            g.setColour (kraftDark.withAlpha (0.45f));
            g.drawRoundedRectangle (box.reduced (7.0f), 6.0f, 1.0f);

            // "decoupe" du carton autour de la glace : relief du bord
            {
                const auto cut = layout::plot().toFloat().expanded (3.0f);
                g.setColour (brown.withAlpha (0.55f));
                g.drawRoundedRectangle (cut, 10.0f, 3.0f);
                g.setColour (juce::Colours::white.withAlpha (0.35f));
                g.drawRoundedRectangle (cut.expanded (2.0f).translated (0.0f, 1.0f), 11.0f, 1.0f);
            }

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

        void resized() override
        {
            const auto b = getLocalBounds();
            if (b.isEmpty())
                return;

            grain = juce::Image (juce::Image::ARGB, b.getWidth(), b.getHeight(), true);
            juce::Graphics gg (grain);
            juce::Random rnd (21);
            for (int i = 0; i < 4200; ++i)
            {
                gg.setColour ((i % 3 == 0 ? juce::Colours::white : brown).withAlpha (0.04f + 0.08f * rnd.nextFloat()));
                gg.fillRect (rnd.nextFloat() * (float) b.getWidth(), rnd.nextFloat() * (float) b.getHeight(), 1.0f, 1.0f + (i % 5 == 0 ? 1.0f : 0.0f));
            }
        }

        void paint (juce::Graphics& g) override
        {
            const auto& fl = flavour (ref);
            const auto area = getLocalBounds().toFloat();

            g.setGradientFill (juce::ColourGradient (fl.bgTop, 0.0f, area.getY(), fl.bgBottom, 0.0f, area.getBottom(), false));
            g.fillRoundedRectangle (area, 8.0f);

            {   // grain de la glace + bords legerement assombris
                juce::Graphics::ScopedSaveState ss (g);
                juce::Path clip; clip.addRoundedRectangle (area, 8.0f);
                g.reduceClipRegion (clip);
                if (grain.isValid())
                    g.drawImageAt (grain, 0, 0);
                g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, area.getCentreX(), area.getCentreY(),
                                                         brown.withAlpha (0.16f), area.getX(), area.getY(), true));
                g.fillRect (area);
            }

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
        juce::Image grain;
        int ref = 0;
        float level = 0.0f;
        std::atomic<int>* mask = nullptr;
        std::array<juce::Rectangle<float>, 4> legendRects {};
    };
}
