// Test hors-plugin : verifie que pink noise -> correction plate, brown -> pente, et que le FIR reproduit la courbe.
#include "../Source/SpectrumAnalyzer.h"
#include <iostream>
#include <random>
#include <complex>

int main()
{
    const double sr = 48000.0;
    const int total = (int) (sr * 20);

    // Bruit rose (Voss-McCartney simplifie via filtre de Paul Kellet)
    std::mt19937 rng (1); std::normal_distribution<float> nd (0.f, 0.1f);
    juce::AudioBuffer<float> buf (2, 4096);
    nm::SpectrumAnalyzer an; an.prepare (2, sr);
    float b0=0,b1=0,b2=0,b3=0,b4=0,b5=0,b6=0;
    int done = 0;
    while (done < total) {
        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 4096; ++i) {
            float w = nd (rng);
            b0=0.99886f*b0+w*0.0555179f; b1=0.99332f*b1+w*0.0750759f; b2=0.96900f*b2+w*0.1538520f;
            b3=0.86650f*b3+w*0.3104856f; b4=0.55000f*b4+w*0.5329522f; b5=-0.7616f*b5-w*0.0168980f;
            float pink=b0+b1+b2+b3+b4+b5+b6+w*0.5362f; b6=w*0.115926f;
            buf.setSample (ch, i, pink * 0.2f);
        }
        an.process (buf); done += 4096;
    }
    std::vector<float> avg; double secs; an.getAverage (avg, secs);

    nm::Settings s;
    auto run = [&](int ref, const char* name) {
        s.reference = ref;
        auto c = nm::computeCurves (avg, sr, s);
        float mx = 0; int mi = 0;
        for (int i = 0; i < nm::kGridSize; ++i) { double f = nm::gridFreq(i); if (f>=60 && f<=14000 && std::abs(c.correction[i])>mx) { mx=std::abs(c.correction[i]); mi=i; } }
        std::cout << name << ": analyse " << secs << " s, correction max (60Hz-14kHz) = " << mx << " dB @ " << nm::gridFreq(mi) << " Hz\n";
        return c;
    };
    auto cPink = run (0, "Rose  -> cible rose ");
    auto cBrown = run (1, "Rose  -> cible brune");
    auto at = [&](const nm::Curves& c, double f){ int i = (int) std::round (std::log2 (f/20.0)*24); return c.correction[i]; };
    std::cout << "Cible brune: correction @100Hz=" << at(cBrown,100) << " @1k=" << at(cBrown,1000) << " @10k=" << at(cBrown,10000)
              << " (attendu: ~ +9.. 0 ..-9 : pente -3 dB/oct supplementaire)\n";

    // Verifie le FIR : reponse mesuree vs courbe voulue
    juce::dsp::FFT fft (nm::kIROrder);
    float calib = nm::calibrateInverseFFT (fft);
    std::cout << "calib = " << calib << "\n";
    std::vector<float> ir; nm::buildIR (cBrown.correction, sr, fft, calib, ir);
    for (double f : { 100.0, 300.0, 1000.0, 3000.0, 10000.0 }) {
        std::complex<double> h = 0; 
        for (int n = 0; n < nm::kIRSize; ++n) h += (double) ir[n] * std::polar (1.0, -2*M_PI*f*n/sr);
        std::cout << "f=" << f << " Hz  FIR=" << 20*std::log10 (std::abs (h)) << " dB   voulu=" << at (cBrown, f) << " dB\n";
    }
    return 0;
}
