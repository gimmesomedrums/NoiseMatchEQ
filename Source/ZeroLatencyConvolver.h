#pragma once

#include "MatchCurve.h"
#include <atomic>
#include <memory>

// Convolueur a latence nulle, avec changement de filtre par fondu enchaine (sans coupure).
//
//  - Les kBlock premiers coefficients du filtre sont appliques en temps reel (produit direct).
//  - Le reste ("queue") est traite par FFT en partitions de kBlock echantillons. Comme la queue
//    commence au coefficient kBlock, sa sortie peut etre calculee un bloc a l'avance : latence totale = 0.
//  - Quand un nouveau filtre arrive, l'ancien et le nouveau sont calcules sur la meme historique d'entree
//    et mixes progressivement (kFadeLen echantillons) : transition continue.

namespace nm
{
    constexpr int kBlock         = 128;
    constexpr int kFFTOrder      = 8;                              // 2 * kBlock = 256
    constexpr int kFFTSize       = 1 << kFFTOrder;
    constexpr int kBins          = kBlock + 1;
    constexpr int kNumPartitions = (kIRSize - kBlock) / kBlock;
    constexpr int kFadeLen       = 8 * kBlock;                     // ~21 ms a 48 kHz

    static_assert (kFFTSize == 2 * kBlock, "FFT size must be twice the block size");
    static_assert ((kBlock & (kBlock - 1)) == 0, "block size must be a power of two");
    static_assert (kNumPartitions * kBlock + kBlock == kIRSize, "IR size must be a multiple of the block size");

    struct Filter
    {
        std::vector<float> headRev;   // kBlock premiers coefficients, ordre inverse
        std::vector<float> G;         // spectres des partitions de la queue (kNumPartitions * kBins complexes)
    };

    // Thread principal
    inline std::shared_ptr<Filter> makeFilter (const std::vector<float>& ir, juce::dsp::FFT& fft)
    {
        auto f = std::make_shared<Filter>();
        f->headRev.assign ((size_t) kBlock, 0.0f);
        f->G.assign ((size_t) kNumPartitions * kBins * 2, 0.0f);

        for (int j = 0; j < kBlock; ++j)
            f->headRev[(size_t) j] = ir[(size_t) (kBlock - 1 - j)];

        std::vector<float> buf ((size_t) kFFTSize * 2);
        for (int p = 0; p < kNumPartitions; ++p)
        {
            std::fill (buf.begin(), buf.end(), 0.0f);
            for (int i = 0; i < kBlock; ++i)
                buf[(size_t) i] = ir[(size_t) (kBlock + p * kBlock + i)];

            fft.performRealOnlyForwardTransform (buf.data(), true);
            std::copy (buf.begin(), buf.begin() + 2 * kBins, f->G.begin() + (size_t) p * 2 * kBins);
        }
        return f;
    }

    class ZeroLatencyConvolver
    {
    public:
        ZeroLatencyConvolver() : fft (kFFTOrder) {}

        // Thread principal / prepareToPlay. Les filtres restent la propriete de l'appelant.
        void prepare (int numChannels, const Filter* initial)
        {
            channels = juce::jlimit (1, 2, numChannels);

            for (auto& c : chan)
            {
                c.hist2.assign ((size_t) kBlock * 2, 0.0f);
                c.prevBlock.assign ((size_t) kBlock, 0.0f);
                c.curBlock.assign ((size_t) kBlock, 0.0f);
                c.fdl.assign ((size_t) kNumPartitions * kBins * 2, 0.0f);
                c.tailCur.assign ((size_t) kBlock, 0.0f);
                c.tailNext.assign ((size_t) kBlock, 0.0f);
                c.fftBuf.assign ((size_t) kFFTSize * 2, 0.0f);
                c.hp = 0;
            }

            current  = initial;
            next     = nullptr;
            fadePos  = 0;
            blockPos = 0;
            fdlPos   = 0;
            pending.store (nullptr);
        }

        // Thread principal : propose un nouveau filtre (pris en compte au prochain bloc, avec fondu)
        void submit (const Filter* f) noexcept { pending.store (f); }

        // Thread audio
        void process (float* const* data, int numCh, int numSamples) noexcept
        {
            if (current == nullptr)
                return;

            numCh = juce::jmin (numCh, channels);
            int done = 0;

            while (done < numSamples)
            {
                const int seg = juce::jmin (numSamples - done, kBlock - blockPos);

                for (int ch = 0; ch < numCh; ++ch)
                    processSegment (chan[ch], data[ch] + done, seg);

                blockPos += seg;
                if (next != nullptr) fadePos += seg;
                done += seg;

                if (blockPos == kBlock)
                {
                    blockBoundary (numCh);
                    blockPos = 0;
                }
            }
        }

    private:
        struct Chan
        {
            std::vector<float> hist2, prevBlock, curBlock, fdl, tailCur, tailNext, fftBuf;
            int hp = 0;
        };

        static inline float dot (const float* a, const float* b) noexcept
        {
            float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
            for (int i = 0; i < kBlock; i += 4)
            {
                s0 += a[i]     * b[i];
                s1 += a[i + 1] * b[i + 1];
                s2 += a[i + 2] * b[i + 2];
                s3 += a[i + 3] * b[i + 3];
            }
            return (s0 + s1) + (s2 + s3);
        }

        void processSegment (Chan& c, float* x, int seg) noexcept
        {
            const float* hc = current->headRev.data();
            const float* hn = next != nullptr ? next->headRev.data() : nullptr;

            for (int i = 0; i < seg; ++i)
            {
                const float in = x[i];

                c.hist2[(size_t) c.hp]           = in;
                c.hist2[(size_t) (c.hp + kBlock)] = in;
                const float* w = &c.hist2[(size_t) (c.hp + 1)];
                c.hp = (c.hp + 1) & (kBlock - 1);

                c.curBlock[(size_t) (blockPos + i)] = in;

                float y = dot (hc, w) + c.tailCur[(size_t) (blockPos + i)];

                if (hn != nullptr)
                {
                    const float yn = dot (hn, w) + c.tailNext[(size_t) (blockPos + i)];
                    const float g  = (float) (fadePos + i) / (float) kFadeLen;
                    y += g * (yn - y);
                }

                x[i] = y;
            }
        }

        // Calcule la sortie "queue" du prochain bloc a partir de l'historique des FFT d'entree
        void computeTail (Chan& c, const Filter* f, std::vector<float>& out) noexcept
        {
            auto& acc = c.fftBuf;
            std::fill (acc.begin(), acc.end(), 0.0f);

            for (int p = 0; p < kNumPartitions; ++p)
            {
                const float* X = &c.fdl[(size_t) (((fdlPos - p + kNumPartitions) % kNumPartitions) * 2 * kBins)];
                const float* G = &f->G[(size_t) (p * 2 * kBins)];

                for (int k = 0; k < kBins; ++k)
                {
                    const float xr = X[2 * k], xi = X[2 * k + 1];
                    const float gr = G[2 * k], gi = G[2 * k + 1];
                    acc[(size_t) (2 * k)]     += xr * gr - xi * gi;
                    acc[(size_t) (2 * k + 1)] += xr * gi + xi * gr;
                }
            }

            fft.performRealOnlyInverseTransform (acc.data());

            for (int i = 0; i < kBlock; ++i)
                out[(size_t) i] = acc[(size_t) (kBlock + i)];
        }

        void blockBoundary (int numCh) noexcept
        {
            const int newSlot = (fdlPos + 1) % kNumPartitions;

            for (int ch = 0; ch < numCh; ++ch)
            {
                auto& c = chan[ch];

                std::copy (c.prevBlock.begin(), c.prevBlock.end(), c.fftBuf.begin());
                std::copy (c.curBlock.begin(),  c.curBlock.end(),  c.fftBuf.begin() + kBlock);
                std::fill (c.fftBuf.begin() + kFFTSize, c.fftBuf.end(), 0.0f);

                fft.performRealOnlyForwardTransform (c.fftBuf.data(), true);
                std::copy (c.fftBuf.begin(), c.fftBuf.begin() + 2 * kBins, c.fdl.begin() + (size_t) newSlot * 2 * kBins);

                c.prevBlock = c.curBlock;
            }
            fdlPos = newSlot;

            // Fin de fondu ?
            if (next != nullptr && fadePos >= kFadeLen)
            {
                current = next;
                next    = nullptr;
                fadePos = 0;
            }

            // Nouveau filtre en attente ?
            if (next == nullptr)
            {
                const Filter* p = pending.exchange (nullptr);
                if (p != nullptr && p != current)
                {
                    next    = p;
                    fadePos = 0;
                }
            }

            for (int ch = 0; ch < numCh; ++ch)
            {
                computeTail (chan[ch], current, chan[ch].tailCur);
                if (next != nullptr)
                    computeTail (chan[ch], next, chan[ch].tailNext);
            }
        }

        juce::dsp::FFT fft;
        std::array<Chan, 2> chan;
        int channels = 2;

        const Filter* current = nullptr;
        const Filter* next    = nullptr;
        std::atomic<const Filter*> pending { nullptr };

        int fadePos = 0, blockPos = 0, fdlPos = 0;
    };
}
