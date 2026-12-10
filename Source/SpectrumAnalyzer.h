#pragma once

#include "MatchCurve.h"

// Accumule le spectre de puissance moyen du signal d'entree (par canal, fenetre de Hann, 50 % de recouvrement).
// process() est appele depuis le thread audio ; reset() / getAverage() depuis le thread principal.

namespace nm
{
    class SpectrumAnalyzer
    {
    public:
        SpectrumAnalyzer()
            : fft (kAnalysisOrder)
        {
            window.resize ((size_t) kAnalysisSize);
            for (int i = 0; i < kAnalysisSize; ++i)
                window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) kAnalysisSize);

            work.assign ((size_t) kAnalysisSize * 2, 0.0f);
            acc.assign ((size_t) kAnalysisBins, 0.0);

            for (auto& f : fifo) f.assign ((size_t) kAnalysisSize, 0.0f);
        }

        void prepare (int numChannels, double sampleRate)
        {
            channels = juce::jlimit (1, 2, numChannels);
            sr       = sampleRate;
            for (int ch = 0; ch < 2; ++ch) pos[ch] = 0;
        }

        void reset()
        {
            const juce::SpinLock::ScopedLockType lock (accLock);
            std::fill (acc.begin(), acc.end(), 0.0);
            frames = 0;
        }

        // Thread audio
        void process (const juce::AudioBuffer<float>& buffer)
        {
            const int n   = buffer.getNumSamples();
            const int chs = juce::jmin (buffer.getNumChannels(), channels);

            for (int ch = 0; ch < chs; ++ch)
            {
                const float* in = buffer.getReadPointer (ch);
                auto& f = fifo[ch];
                int& p  = pos[ch];

                for (int i = 0; i < n; ++i)
                {
                    f[(size_t) p++] = in[i];

                    if (p == kAnalysisSize)
                    {
                        analyseFrame (ch);
                        std::copy (f.begin() + kAnalysisSize / 2, f.end(), f.begin());
                        p = kAnalysisSize / 2;
                    }
                }
            }
        }

        // Thread principal : renvoie false si rien n'a encore ete analyse
        bool getAverage (std::vector<float>& out, double& secondsAnalysed) const
        {
            const juce::SpinLock::ScopedLockType lock (accLock);

            if (frames <= 0)
                return false;

            out.resize ((size_t) kAnalysisBins);
            for (int k = 0; k < kAnalysisBins; ++k)
                out[(size_t) k] = (float) (acc[(size_t) k] / (double) frames);

            // chaque trame couvre kAnalysisSize/2 echantillons "nouveaux" par canal
            secondsAnalysed = ((double) frames / (double) channels) * (kAnalysisSize / 2) / (sr > 0.0 ? sr : 44100.0);
            return true;
        }

    private:
        void analyseFrame (int ch)
        {
            const auto& f = fifo[ch];

            // Porte : on ignore les trames (quasi) silencieuses, sous -80 dBFS RMS
            double energy = 0.0;
            for (int i = 0; i < kAnalysisSize; ++i)
                energy += (double) f[(size_t) i] * (double) f[(size_t) i];

            if (energy / (double) kAnalysisSize < 1.0e-8)
                return;

            for (int i = 0; i < kAnalysisSize; ++i)
                work[(size_t) i] = f[(size_t) i] * window[(size_t) i];
            std::fill (work.begin() + kAnalysisSize, work.end(), 0.0f);

            fft.performRealOnlyForwardTransform (work.data(), true);

            const juce::SpinLock::ScopedLockType lock (accLock);
            for (int k = 0; k < kAnalysisBins; ++k)
            {
                const double re = (double) work[(size_t) (2 * k)];
                const double im = (double) work[(size_t) (2 * k + 1)];
                acc[(size_t) k] += re * re + im * im;
            }
            ++frames;
        }

        juce::dsp::FFT fft;
        std::vector<float> window, work;
        std::array<std::vector<float>, 2> fifo;
        int pos[2] { 0, 0 };
        int channels = 2;
        double sr = 44100.0;

        mutable juce::SpinLock accLock;
        std::vector<double> acc;
        long long frames = 0;
    };
}
