#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

// Coeur du Match EQ : calcul de la courbe de correction et du filtre FIR a phase lineaire.
// Aucune dependance a l'interface : ce fichier peut etre teste seul.

namespace nm
{
    constexpr int kAnalysisOrder = 13;                         // FFT d'analyse : 8192 points
    constexpr int kAnalysisSize  = 1 << kAnalysisOrder;
    constexpr int kAnalysisBins  = kAnalysisSize / 2 + 1;

    constexpr int kIROrder   = 13;                             // Reponse impulsionnelle : 8192 echantillons
    constexpr int kIRSize    = 1 << kIROrder;
    constexpr int kIRLatency = kIRSize / 2;                    // latence de la phase lineaire

    constexpr int   kGridPerOctave = 24;
    constexpr int   kGridSize      = 240;                      // 10 octaves : 20 Hz -> ~19,7 kHz
    constexpr float kGridFMin      = 20.0f;

    inline double gridFreq (int i) noexcept
    {
        return (double) kGridFMin * std::pow (2.0, (double) i / (double) kGridPerOctave);
    }

    struct Settings
    {
        int    reference    = 0;        // 0 = bruit rose, 1 = bruit brun
        double tiltDbPerOct = 0.0;      // pente supplementaire ajoutee a la cible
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
        const double slope = (s.reference == 0 ? -3.0103 : -6.0206) + s.tiltDbPerOct;

        std::array<double, kGridSize> M {}, T {};

        for (int i = 0; i < kGridSize; ++i)
        {
            const double f  = gridFreq (i);
            const double fc = std::min (f, nyq * 0.98);

            const double kLoF = fc / half / binHz;
            const double kHiF = fc * half / binHz;

            int lo = std::max (1, (int) std::floor (kLoF));
            int hi = std::min (kAnalysisBins - 1, (int) std::ceil (kHiF));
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

        const double maxG = std::max (0.5, s.maxGainDb);

        for (int i = 0; i < kGridSize; ++i)
        {
            const double f  = gridFreq (i);
            const double mN = M[(size_t) i] - meanM;
            const double tN = T[(size_t) i] - meanT;
            const double d  = tN - mN;

            const double soft = maxG * std::tanh (d / maxG);    // ecretage doux
            const double w    = rangeWeight (f, s.rangeLoHz, s.rangeHiHz);

            c.measured[(size_t) i]   = (float) mN;
            c.target[(size_t) i]     = (float) tN;
            c.correction[(size_t) i] = (float) (soft * w * s.amount);
        }

        c.valid = true;
        return c;
    }

    // Reponse unitaire, centree (pic a kIRLatency) : aucun changement de son, meme latence.
    inline void buildIdentityIR (std::vector<float>& ir)
    {
        ir.assign ((size_t) kIRSize, 0.0f);
        ir[(size_t) kIRLatency] = 1.0f;
    }

    // Calibre la normalisation de la FFT inverse (au cas ou elle varie selon le moteur utilise)
    inline float calibrateInverseFFT (juce::dsp::FFT& fft)
    {
        std::vector<float> data ((size_t) kIRSize * 2, 0.0f);
        for (int k = 0; k <= kIRSize / 2; ++k)
            data[(size_t) (2 * k)] = 1.0f;

        fft.performRealOnlyInverseTransform (data.data());

        const float v = data[0];
        return std::abs (v) > 1.0e-9f ? 1.0f / v : 1.0f;
    }

    // Construit un FIR a phase lineaire a partir de la courbe de correction (dB, grille log).
    inline void buildIR (const std::array<float, kGridSize>& corrDb, double sr,
                         juce::dsp::FFT& fft, float calib, std::vector<float>& ir)
    {
        const int N = kIRSize;
        ir.assign ((size_t) N, 0.0f);

        std::vector<float> data ((size_t) N * 2, 0.0f);

        const double f0    = gridFreq (0);
        const double fLast = gridFreq (kGridSize - 1);

        for (int k = 0; k <= N / 2; ++k)
        {
            const double f = (double) k * sr / (double) N;
            double dB;

            if (f <= f0)
            {
                const double r = f / f0;                       // retombe vers 0 dB a 0 Hz
                dB = (double) corrDb[0] * r * r;
            }
            else if (f >= fLast)
            {
                dB = (double) corrDb[(size_t) (kGridSize - 1)];
            }
            else
            {
                const double pos  = std::log2 (f / f0) * (double) kGridPerOctave;
                const int    i0   = juce::jlimit (0, kGridSize - 2, (int) std::floor (pos));
                const double frac = pos - (double) i0;
                dB = (double) corrDb[(size_t) i0] * (1.0 - frac) + (double) corrDb[(size_t) (i0 + 1)] * frac;
            }

            data[(size_t) (2 * k)] = (float) std::pow (10.0, dB / 20.0);
        }

        fft.performRealOnlyInverseTransform (data.data());

        const double twoPi = juce::MathConstants<double>::twoPi;
        for (int n = 0; n < N; ++n)
        {
            const double w = 0.5 * (1.0 - std::cos (twoPi * (double) n / (double) N));   // Hann centre
            ir[(size_t) n] = (float) ((double) data[(size_t) ((n + N / 2) % N)] * (double) calib * w);
        }
    }
}
