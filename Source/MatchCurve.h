#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

// Coeur du Match EQ : calcul de la courbe de correction et du filtre FIR a phase lineaire.
// Aucune dependance a l'interface : ce fichier peut etre teste seul.

namespace nm
{
    constexpr int kAnalysisOrder = 14;                         // FFT d'analyse : 16384 points (~2,9 Hz a 48 kHz)
    constexpr int kAnalysisSize  = 1 << kAnalysisOrder;
    constexpr int kAnalysisBins  = kAnalysisSize / 2 + 1;

    constexpr int kIRSize         = 8192;                      // longueur du filtre a phase minimale
    constexpr int kMinPhaseOrder  = 16;                        // FFT de 65536 points pour le calcul du cepstre

    constexpr int   kGridPerOctave = 48;
    constexpr int   kGridSize      = 480;                      // 10 octaves : 20 Hz -> ~19,8 kHz
    constexpr float kGridFMin      = 20.0f;

    inline double gridFreq (int i) noexcept
    {
        return (double) kGridFMin * std::pow (2.0, (double) i / (double) kGridPerOctave);
    }

    struct Settings
    {
        double toneDb = 0.0;            // tilt applique APRES le calcul : +toneDb a 20 kHz, -toneDb a 20 Hz
        double smoothingOct = 1.0 / 3.0;
        double amount       = 1.0;      // 0..1
        double maxGainDb    = 12.0;
        double rangeLoHz    = 30.0;
        double rangeHiHz    = 16000.0;
    };

    struct Curves
    {
        std::array<float, kGridSize> measured {};     // dB, centre sur la plage de travail
        std::array<float, kGridSize> target {};       // dB, centre sur la plage de travail
        std::array<float, kGridSize> correction {};   // dB, courbe d'EQ finale
        bool valid = false;
    };

    // Tilt classique : pivot au centre geometrique de 20 Hz - 20 kHz (~632 Hz),
    // +toneDb a 20 kHz et -toneDb a 20 Hz, pente constante en dB/octave entre les deux.
    inline double tiltDb (double f, double toneDb) noexcept
    {
        const double pivot     = std::sqrt (20.0 * 20000.0);
        const double halfSpanO = 0.5 * std::log2 (20000.0 / 20.0);
        return toneDb * std::log2 (f / pivot) / halfSpanO;
    }

    // Poids 1 dans la plage de travail, descente en cosinus sur 1 octave a l'exterieur.
    inline double rangeWeight (double f, double lo, double hi) noexcept
    {
        double oct = 0.0;
        if (f < lo)      oct = std::log2 (lo / f);
        else if (f > hi) oct = std::log2 (f / hi);

        if (oct <= 0.0) return 1.0;
        if (oct >= 1.0) return 0.0;
        return 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * oct);
    }

    // avgPower : puissance moyenne par bin (kAnalysisBins valeurs) mesuree a la frequence sr.
    inline Curves computeCurves (const std::vector<float>& avgPower, double sr, const Settings& s)
    {
        Curves c;

        // Tilt "Tone" : s'applique a la correction finale, meme sans analyse
        std::array<double, kGridSize> tilt {};
        for (int i = 0; i < kGridSize; ++i)
        {
            tilt[(size_t) i] = tiltDb (gridFreq (i), s.toneDb);
            c.correction[(size_t) i] = (float) tilt[(size_t) i];
        }

        if ((int) avgPower.size() != kAnalysisBins || sr <= 0.0)
            return c;

        double total = 0.0;
        for (float p : avgPower) total += (double) p;
        if (! (total > 1.0e-12))
            return c;

        // Sommes cumulees pour moyenner vite sur une fenetre de 1/N d'octave
        std::vector<double> prefix ((size_t) kAnalysisBins);
        double acc = 0.0;
        for (int k = 0; k < kAnalysisBins; ++k)
        {
            acc += (double) avgPower[(size_t) k];
            prefix[(size_t) k] = acc;
        }

        const double binHz = sr / (double) kAnalysisSize;
        const double nyq   = sr * 0.5;
        const double half  = std::pow (2.0, s.smoothingOct * 0.5);
        const double slope = -3.0103;                    // bruit rose pur : -3 dB/oct

        std::array<double, kGridSize> M {}, T {};

        for (int i = 0; i < kGridSize; ++i)
        {
            const double f  = gridFreq (i);
            const double fc = std::min (f, nyq * 0.98);

            const double kLoF = fc / half / binHz;
            const double kHiF = fc * half / binHz;

            // fenetre d'au moins 3 bins (utile dans les graves quand le lissage est plus fin qu'un bin)
            const int centre = (int) std::lround (0.5 * (kLoF + kHiF));
            int lo = std::max (1, std::min ((int) std::floor (kLoF), centre - 1));
            int hi = std::min (kAnalysisBins - 1, std::max ((int) std::ceil (kHiF), centre + 1));
            if (hi < lo) hi = lo;

            const double sum = prefix[(size_t) hi] - prefix[(size_t) (lo - 1)];
            const double avg = sum / (double) (hi - lo + 1);

            M[(size_t) i] = 10.0 * std::log10 (std::max (avg, 1.0e-20));
            T[(size_t) i] = slope * std::log2 (f / 1000.0);
        }

        // Moyenne (en dB, pondere uniformement en log-frequence) sur la plage de travail
        double meanM = 0.0, meanT = 0.0;
        int count = 0;
        for (int i = 0; i < kGridSize; ++i)
        {
            const double f = gridFreq (i);
            if (f >= s.rangeLoHz && f <= s.rangeHiHz)
            {
                meanM += M[(size_t) i];
                meanT += T[(size_t) i];
                ++count;
            }
        }
        if (count == 0)
        {
            for (int i = 0; i < kGridSize; ++i) { meanM += M[(size_t) i]; meanT += T[(size_t) i]; }
            count = kGridSize;
        }
        meanM /= (double) count;
        meanT /= (double) count;

        // Centrage d'AFFICHAGE des courbes mesuree / cible : bande fixe (independante de la plage de travail),
        // pour que ces deux courbes ne bougent pas quand on change Plage min / Plage max.
        double dispM = 0.0, dispT = 0.0;
        int dispCount = 0;
        for (int i = 0; i < kGridSize; ++i)
        {
            const double f = gridFreq (i);
            if (f >= 40.0 && f <= 16000.0)
            {
                dispM += M[(size_t) i];
                dispT += T[(size_t) i];
                ++dispCount;
            }
        }
        dispM /= (double) std::max (1, dispCount);
        dispT /= (double) std::max (1, dispCount);

        const double maxG = std::max (0.5, s.maxGainDb);

        for (int i = 0; i < kGridSize; ++i)
        {
            const double f  = gridFreq (i);
            const double mN = M[(size_t) i] - meanM;
            const double tN = T[(size_t) i] - meanT;
            const double d  = tN - mN;

            const double soft = maxG * std::tanh (d / maxG);    // ecretage doux
            const double w    = rangeWeight (f, s.rangeLoHz, s.rangeHiHz);

            c.measured[(size_t) i]   = (float) (M[(size_t) i] - dispM);
            c.target[(size_t) i]     = (float) (T[(size_t) i] - dispT);
            c.correction[(size_t) i] = (float) (soft * w * s.amount + tilt[(size_t) i]);
        }

        c.valid = true;
        return c;
    }

    // Reponse unitaire : aucun changement de son
    inline void buildIdentityIR (std::vector<float>& ir)
    {
        ir.assign ((size_t) kIRSize, 0.0f);
        ir[0] = 1.0f;
    }

    // Correction (dB) a une frequence quelconque, interpolee sur la grille log
    inline double dbAtFreq (const std::array<float, kGridSize>& corrDb, double f)
    {
        const double f0    = gridFreq (0);
        const double fLast = gridFreq (kGridSize - 1);

        if (f <= f0)                          // retombe vers 0 dB a 0 Hz
        {
            const double r = f / f0;
            return (double) corrDb[0] * r * r;
        }
        if (f >= fLast)
            return (double) corrDb[(size_t) (kGridSize - 1)];

        const double pos  = std::log2 (f / f0) * (double) kGridPerOctave;
        const int    i0   = juce::jlimit (0, kGridSize - 2, (int) std::floor (pos));
        const double frac = pos - (double) i0;
        return (double) corrDb[(size_t) i0] * (1.0 - frac) + (double) corrDb[(size_t) (i0 + 1)] * frac;
    }

    // Facteur de normalisation de la FFT inverse complexe (selon le moteur FFT utilise)
    inline float calibrateInverse (juce::dsp::FFT& fft)
    {
        const int L = fft.getSize();
        std::vector<juce::dsp::Complex<float>> in ((size_t) L, juce::dsp::Complex<float> (1.0f, 0.0f)), out ((size_t) L);
        fft.perform (in.data(), out.data(), true);
        const float v = out[0].real();
        return std::abs (v) > 1.0e-9f ? 1.0f / v : 1.0f;
    }

    // Filtre a PHASE MINIMALE (latence nulle) qui reproduit la courbe en dB, par la methode du cepstre.
    inline void buildMinPhaseIR (const std::array<float, kGridSize>& corrDb, double sr,
                                 juce::dsp::FFT& fftL, float invScale, std::vector<float>& ir)
    {
        using C = juce::dsp::Complex<float>;
        const int L = fftL.getSize();
        const double ln10over20 = std::log (10.0) / 20.0;

        std::vector<C> a ((size_t) L), b ((size_t) L);

        // 1) log-amplitude symetrique
        for (int k = 0; k <= L / 2; ++k)
        {
            const float lm = (float) (dbAtFreq (corrDb, (double) k * sr / (double) L) * ln10over20);
            a[(size_t) k] = C (lm, 0.0f);
            if (k > 0 && k < L / 2)
                a[(size_t) (L - k)] = C (lm, 0.0f);
        }

        // 2) cepstre reel, puis repliement causal
        fftL.perform (a.data(), b.data(), true);
        for (int n = 0; n < L; ++n)
        {
            const float c = b[(size_t) n].real() * invScale;
            float v = 0.0f;
            if (n == 0 || n == L / 2) v = c;
            else if (n < L / 2)       v = 2.0f * c;
            a[(size_t) n] = C (v, 0.0f);
        }

        // 3) log-spectre complexe -> spectre complexe
        fftL.perform (a.data(), b.data(), false);
        for (int k = 0; k < L; ++k)
        {
            const float mag = std::exp (b[(size_t) k].real());
            const float ph  = b[(size_t) k].imag();
            a[(size_t) k] = C (mag * std::cos (ph), mag * std::sin (ph));
        }

        // 4) reponse impulsionnelle, tronquee avec un fondu sur la fin
        fftL.perform (a.data(), b.data(), true);

        ir.assign ((size_t) kIRSize, 0.0f);
        const int fade = kIRSize / 8;
        for (int n = 0; n < kIRSize; ++n)
        {
            float w = 1.0f;
            if (n >= kIRSize - fade)
                w = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (n - (kIRSize - fade)) / (float) fade);
            ir[(size_t) n] = b[(size_t) n].real() * invScale * w;
        }
    }
}
