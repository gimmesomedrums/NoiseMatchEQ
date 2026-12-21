#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

// Coeur du Match EQ : calcul de la courbe de correction et du filtre FIR a phase lineaire.
// Aucune dependance a l'interface : ce fichier peut etre teste seul.

namespace nm
{
    constexpr int kAnalysisOrder = 13;                         // FFT d'analyse : 8192 points
    constexpr int kAnalysisSize  = 1 << kAnalysisOrder;
    constexpr int kAnalysisBins  = kAnalysisSize / 2 + 1;

    constexpr int kIRSize         = 4096;                      // longueur du filtre a phase minimale
    constexpr int kMinPhaseOrder  = 15;                        // FFT de 32768 points pour le calcul du cepstre

    constexpr int   kGridPerOctave = 24;
    constexpr int   kGridSize      = 240;                      // 10 octaves : 20 Hz -> ~19,7 kHz
    constexpr float kGridFMin      = 20.0f;

    // Bande d'alignement de niveau de la correction (modifiable a la compilation pour les tests)
#ifndef NM_ALIGN_LO_HZ
 #define NM_ALIGN_LO_HZ 20.0
#endif
#ifndef NM_ALIGN_HI_HZ
 #define NM_ALIGN_HI_HZ 20000.0
#endif
    constexpr double kAlignLoHz = NM_ALIGN_LO_HZ;
    constexpr double kAlignHiHz = NM_ALIGN_HI_HZ;


    inline double gridFreq (int i) noexcept
    {
        return (double) kGridFMin * std::pow (2.0, (double) i / (double) kGridPerOctave);
    }

    struct Settings
    {
        int    reference = 0;           // 0 = pink noise (fraise), 1 = white noise (vanille), 2 = brown noise (chocolat)
        double smoothingOct = 1.0 / 3.0;
        double amount       = 1.0;      // 0..1

        // FILTRE : zone d'action de la correction (ne touche jamais au signal ni au calcul)
        double lowCutHz     = 20.0;     // <= 20,5 Hz : desactive
        double highCutHz    = 20000.0;  // >= 19990 Hz : desactive
        double lowCutSlopeDb  = 12.0;   // pente de chaque coupure : 6, 12 ou 24 dB/octave
        double highCutSlopeDb = 12.0;

        // RESULTAT FINAL
        double toneDb       = 0.0;      // tilt EQ global : +toneDb a 20 kHz, -toneDb a 20 Hz (pivot ~632 Hz)
        double outLowCutHz  = 20.0;     // vrais coupe-bas / coupe-haut sur le signal
        double outHighCutHz = 20000.0;
        double outLowSlopeDb  = 12.0;
        double outHighSlopeDb = 12.0;
    };

    struct OutCuts
    {
        double lowHz = 20.0, highHz = 20000.0, lowSlopeDb = 12.0, highSlopeDb = 12.0;
        bool active() const noexcept { return lowHz > 20.5 || highHz < 19990.0; }
    };

    struct Curves
    {
        std::array<float, kGridSize> measured {};     // dB, centre sur la bande d'alignement
        std::array<float, kGridSize> target {};       // dB, centre sur la bande d'alignement
        std::array<float, kGridSize> correction {};   // dB, correction du FILTRE (limitee par Low cut / High cut du filtre)
        std::array<float, kGridSize> shape {};        // dB, correction + Tone : ce qui alimente le filtre
        std::array<float, kGridSize> total {};        // dB, reponse totale = shape + coupures du resultat final (affichage)
        OutCuts outCuts;
        double autoGainDb = 0.0;                      // compensation de niveau (dB) pour garder le meme volume percu
        bool valid = false;
    };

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

    // Pente en dB/octave -> ordre de Butterworth (6 -> 1, 12 -> 2, 24 -> 4)
    inline double butterworthOrder (double slopeDbPerOct) noexcept { return std::max (1.0, slopeDbPerOct / 6.0); }

    // Low cut / High cut du FILTRE : ils limitent la zone d'action de la correction (en dB) et ne touchent jamais au signal.
    // Hors de la plage, la correction retombe vers 0 dB. Poids = reponse en puissance d'un Butterworth : 1 dans la plage,
    // 0,5 a la frequence de coupure. N'intervient pas dans le calcul de la correction.
    inline double cutWeight (double f, double lowHz, double highHz, double lowSlopeDb, double highSlopeDb) noexcept
    {
        double w = 1.0;
        if (lowHz > 20.5)
            w *= 1.0 / (1.0 + std::pow (lowHz / std::max (f, 0.01), 2.0 * butterworthOrder (lowSlopeDb)));
        if (highHz < 19990.0)
            w *= 1.0 / (1.0 + std::pow (f / highHz, 2.0 * butterworthOrder (highSlopeDb)));
        return w;
    }

    // Low cut / High cut du RESULTAT FINAL : vrais filtres (Butterworth) sur le signal, en dB.
    inline double outCutDb (double f, const OutCuts& oc) noexcept
    {
        double dB = 0.0;
        if (oc.lowHz > 20.5)
            dB -= 10.0 * std::log10 (1.0 + std::pow (oc.lowHz / std::max (f, 0.01), 2.0 * butterworthOrder (oc.lowSlopeDb)));
        if (oc.highHz < 19990.0)
            dB -= 10.0 * std::log10 (1.0 + std::pow (f / oc.highHz, 2.0 * butterworthOrder (oc.highSlopeDb)));
        return std::max (-100.0, dB);
    }

    // --- Auto-Gain : compensation de loudness (ponderation K, norme BS.1770) -------------------------------
    struct Biquad { double b0, b1, b2, a1, a2; };

    inline Biquad kShelf (double fs)
    {
        const double G = 3.999843853973347, Q = 0.7071752369554196, fc = 1681.9744509555319;
        const double K  = std::tan (juce::MathConstants<double>::pi * fc / fs);
        const double Vh = std::pow (10.0, G / 20.0);
        const double Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        return { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
    }

    inline Biquad kHighPass (double fs)
    {
        const double Q = 0.5003270373253953, fc = 38.13547087613982;
        const double K = std::tan (juce::MathConstants<double>::pi * fc / fs);
        const double d = 1.0 + K / Q + K * K;
        return { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / d, (1.0 - K / Q + K * K) / d };
    }

    inline double biquadPower (const Biquad& q, double f, double fs)
    {
        const std::complex<double> z1 = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * f / fs);
        const std::complex<double> z2 = z1 * z1;
        return std::norm (q.b0 + q.b1 * z1 + q.b2 * z2) / std::norm (1.0 + q.a1 * z1 + q.a2 * z2);
    }

    // Gain (dB) a AJOUTER pour que le niveau percu apres traitement (correction, Tone, coupures finales) soit le meme qu'avant.
    // On pondere le gain de la correction par le spectre de puissance du signal appris (K-weighted).
    // Sans analyse, on suppose un spectre de bruit rose.
    inline double computeAutoGainDb (const std::array<float, kGridSize>& corr, const std::vector<float>& avgPower, double sr,
                                     const OutCuts& outCuts = OutCuts())
    {
        if (sr <= 0.0)
            return 0.0;

        double total = 0.0;
        const bool useMeasured = (int) avgPower.size() == kAnalysisBins;
        if (useMeasured)
            for (float p : avgPower) total += (double) p;

        const bool measured = useMeasured && total > 1.0e-12;

        const Biquad shelf = kShelf (sr), hp = kHighPass (sr);
        const double binHz = sr / (double) kAnalysisSize;

        double num = 0.0, den = 0.0;
        for (int k = 1; k < kAnalysisBins; ++k)
        {
            const double f = (double) k * binHz;
            if (f < 20.0 || f > 20000.0)
                continue;

            const double p = measured ? (double) avgPower[(size_t) k] : 1.0 / f;
            const double w = p * biquadPower (shelf, f, sr) * biquadPower (hp, f, sr);

            num += w * std::pow (10.0, (dbAtFreq (corr, f) + outCutDb (f, outCuts)) / 10.0);   // correction + Tone + coupures finales
            den += w;
        }

        if (! (den > 0.0) || ! (num > 0.0))
            return 0.0;

        return juce::jlimit (-24.0, 24.0, -10.0 * std::log10 (num / den));
    }

    // Tilt classique : pivot au centre geometrique de 20 Hz - 20 kHz (~632 Hz),
    // +toneDb a 20 kHz et -toneDb a 20 Hz, pente constante en dB/octave entre les deux.
    inline double tiltDb (double f, double toneDb) noexcept
    {
        const double pivot     = std::sqrt (20.0 * 20000.0);
        const double halfSpanO = 0.5 * std::log2 (20000.0 / 20.0);
        return toneDb * std::log2 (f / pivot) / halfSpanO;
    }

    // avgPower : puissance moyenne par bin (kAnalysisBins valeurs) mesuree a la frequence sr.
    inline Curves computeCurves (const std::vector<float>& avgPower, double sr, const Settings& s)
    {
        Curves c;
        c.outCuts = { s.outLowCutHz, s.outHighCutHz, s.outLowSlopeDb, s.outHighSlopeDb };

        std::array<double, kGridSize> tone {}, wCut {};
        for (int i = 0; i < kGridSize; ++i)
        {
            wCut[(size_t) i] = cutWeight (gridFreq (i), s.lowCutHz, s.highCutHz, s.lowCutSlopeDb, s.highCutSlopeDb);
            tone[(size_t) i] = tiltDb (gridFreq (i), s.toneDb);
        }

        // shape = correction du filtre + Tone ; total = shape + coupures du resultat final (affichage)
        auto finish = [&] (const std::vector<float>& power)
        {
            for (int i = 0; i < kGridSize; ++i)
            {
                c.shape[(size_t) i] = (float) ((double) c.correction[(size_t) i] + tone[(size_t) i]);
                c.total[(size_t) i] = (float) ((double) c.shape[(size_t) i] + outCutDb (gridFreq (i), c.outCuts));
            }
            c.autoGainDb = computeAutoGainDb (c.shape, power, sr, c.outCuts);   // Auto-Gain : correction + Tone + coupures finales
        };

        if ((int) avgPower.size() != kAnalysisBins || sr <= 0.0)
        {
            finish ({});
            return c;
        }

        double energy = 0.0;
        for (float p : avgPower) energy += (double) p;
        if (! (energy > 1.0e-12))
        {
            finish ({});
            return c;
        }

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
        // Pente de la densite spectrale de puissance de la reference : pink -3 dB/oct, white 0, brown -6 dB/oct
        const double slope = s.reference == 1 ? 0.0 : (s.reference == 2 ? -6.0206 : -3.0103);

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

        // Alignement de niveau : moyenne (en dB, uniforme en log-frequence) sur une bande FIXE (par defaut tout le
        // spectre 20 Hz - 20 kHz), independante de tous les Low cut / High cut.
        double alignM = 0.0, alignT = 0.0;
        int alignCount = 0;
        for (int i = 0; i < kGridSize; ++i)
        {
            const double f = gridFreq (i);
            if (f >= kAlignLoHz && f <= kAlignHiHz)
            {
                alignM += M[(size_t) i];
                alignT += T[(size_t) i];
                ++alignCount;
            }
        }
        alignM /= (double) std::max (1, alignCount);
        alignT /= (double) std::max (1, alignCount);

        for (int i = 0; i < kGridSize; ++i)
        {
            const double mN = M[(size_t) i] - alignM;
            const double tN = T[(size_t) i] - alignT;
            const double d  = tN - mN;

            // Correction "miroir" exacte : pas d'ecretage, seulement le pourcentage (amount). Low cut / High cut du filtre
            // ne font que limiter la zone d'action du resultat (poids wCut), apres le calcul.
            c.measured[(size_t) i]   = (float) mN;
            c.target[(size_t) i]     = (float) tN;
            c.correction[(size_t) i] = (float) (d * s.amount * wCut[(size_t) i]);
        }

        finish (avgPower);
        c.valid = true;
        return c;
    }

    // Reponse unitaire : aucun changement de son
    inline void buildIdentityIR (std::vector<float>& ir)
    {
        ir.assign ((size_t) kIRSize, 0.0f);
        ir[0] = 1.0f;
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
                                 juce::dsp::FFT& fftL, float invScale, std::vector<float>& ir,
                                 const OutCuts& outCuts = OutCuts())
    {
        using C = juce::dsp::Complex<float>;
        const int L = fftL.getSize();
        const double ln10over20 = std::log (10.0) / 20.0;

        std::vector<C> a ((size_t) L), b ((size_t) L);

        // 1) log-amplitude symetrique
        for (int k = 0; k <= L / 2; ++k)
        {
            const double fk = (double) k * sr / (double) L;
            const double dB = std::max (-100.0, dbAtFreq (corrDb, fk) + outCutDb (fk, outCuts));
            const float lm = (float) (dB * ln10over20);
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
