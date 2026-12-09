// NOISE CLEAN - motor de limpieza de voz (DSP clasico, sin dependencias)
// Separa cada frame del espectro en tres partes: VOZ, RUIDO y REVERB,
// y deja que cada parte tenga su propio volumen (igual que las 3 perillas).
//
//  - STFT con ventana sqrt-Hann, solape 75 %
//  - Ruido: seguimiento de minimos (adaptativo) o perfil aprendido (LEARN)
//  - Reverb: modelo de reverb tardia (Lebart / Habets) con T60 ajustable
//  - Mascara Wiener con SNR "decision-directed" (evita el ruido musical)
//  - Las tres mascaras suman 1 -> con todo a 0 dB el plugin es transparente
//  - Stereo: una sola mascara para todos los canales (imagen estable)
#pragma once

#include <vector>
#include <complex>
#include <cmath>
#include <atomic>
#include <algorithm>
#include "rnnoise.h"

namespace frisao
{

class SimpleFFT
{
public:
    void prepare (int n)
    {
        size = n;
        levels = 0;
        while ((1 << levels) < n) ++levels;
        cosT.resize ((size_t) n / 2);
        sinT.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
        {
            const double a = 2.0 * M_PI * i / n;
            cosT[(size_t) i] = (float) std::cos (a);
            sinT[(size_t) i] = (float) std::sin (a);
        }
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < levels; ++b)
                if (i & (1 << b)) r |= 1 << (levels - 1 - b);
            rev[(size_t) i] = r;
        }
    }

    // inverse = true -> sin normalizar
    void perform (std::complex<float>* d, bool inverse) const
    {
        const int n = size;
        for (int i = 0; i < n; ++i)
            if (rev[(size_t) i] > i) std::swap (d[i], d[rev[(size_t) i]]);

        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float c = cosT[(size_t) (j * step)];
                    const float s = inverse ? sinT[(size_t) (j * step)] : -sinT[(size_t) (j * step)];
                    const std::complex<float> w (c, s);
                    const auto t = w * d[i + j + half];
                    d[i + j + half] = d[i + j] - t;
                    d[i + j] += t;
                }
        }
    }

    int getSize() const { return size; }

private:
    int size = 0, levels = 0;
    std::vector<float> cosT, sinT;
    std::vector<int> rev;
};

struct CleanerParams
{
    float voiceGain   = 1.0f;   // lineal
    float noiseGain   = 0.0f;   // lineal (0 = ruido eliminado)
    float reverbGain  = 0.25f;  // lineal
    float strength    = 1.0f;   // 0.5 .. 2  (sobre-estimacion del ruido)
    float t60         = 0.6f;   // segundos, tamano de la sala estimado
    bool  learn       = false;  // capturando perfil de ruido
    bool  useLearned  = true;   // usar el perfil capturado si existe
    bool  aiMode      = false;  // usar la red neuronal RNNoise para estimar el ruido
    bool  delta       = false;  // escuchar solo lo que se quita
    bool  bypass      = false;  // plugin apagado (misma latencia, sin clics)
    bool  protectSibilance = true; // proteger "S" y respiraciones
};

class VoiceCleaner
{
public:
    static constexpr int maxBins = 2049;

    // Datos para la interfaz (se leen desde el hilo grafico)
    std::atomic<float> inSpec[maxBins];
    std::atomic<float> outSpec[maxBins];
    std::atomic<float> levelVoice { -100.0f }, levelNoise { -100.0f }, levelReverb { -100.0f };
    std::atomic<float> levelIn { -100.0f }, levelOut { -100.0f };
    std::atomic<bool>  hasLearnedProfile { false };
    std::atomic<int>   numBinsForUI { 0 };
    std::atomic<float> voiceActivity { 0.0f };   // 0..1, probabilidad de voz (RNNoise)
    std::atomic<bool>  aiAvailable { true };     // RNNoise solo trabaja a 44.1 / 48 kHz

    static constexpr int aiFrame = 480;
    static constexpr int aiDelay = 2 * aiFrame;  // FIFO + retardo interno de RNNoise

    ~VoiceCleaner() { destroyAI(); }

    VoiceCleaner()
    {
        for (auto& v : inSpec)  v.store (0.0f);
        for (auto& v : outSpec) v.store (0.0f);
    }

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        nCh = std::max (1, numChannels);
        N = sampleRate > 64000.0 ? 1024 : 512;   // ventana corta = menos latencia
        hop = N / 4;
        bins = N / 2 + 1;
        numBinsForUI.store (bins);
        fft.prepare (N);

        window.resize ((size_t) N);
        for (int i = 0; i < N; ++i)
            window[(size_t) i] = (float) std::sqrt (0.5 - 0.5 * std::cos (2.0 * M_PI * i / N)); // sqrt-Hann periodica

        inBuf.assign ((size_t) nCh, std::vector<float> ((size_t) N, 0.0f));
        outBuf.assign ((size_t) nCh, std::vector<float> ((size_t) N, 0.0f));
        spec.assign ((size_t) nCh, std::vector<std::complex<float>> ((size_t) N));

        P.assign ((size_t) bins, 0.0f);
        S.assign ((size_t) bins, 0.0f);
        noise.assign ((size_t) bins, 1.0e-9f);
        learned.assign ((size_t) bins, 0.0f);
        prevSpeech.assign ((size_t) bins, 0.0f);
        gS.assign ((size_t) bins, 1.0f);
        gTmp.assign ((size_t) bins, 1.0f);
        finalG.assign ((size_t) bins, 1.0f);
        uiIn.assign ((size_t) bins, 0.0f);
        uiOut.assign ((size_t) bins, 0.0f);

        delayFrames = std::max (1, (int) std::round (0.05 * sr / hop));   // reverb tardia: > 50 ms
        hist.assign ((size_t) (delayFrames + 1), std::vector<float> ((size_t) bins, 0.0f));
        histPos = 0;

        hopCount = 0;
        framesSeen = 0;
        learnFrames = 0;
        wasLearning = false;
        hasLearnedProfile.store (false);

        // ---- RNNoise ----
        destroyAI();
        for (int c = 0; c < nCh; ++c) aiStates.push_back (rnnoise_create (nullptr));
        aiIn.assign ((size_t) nCh, std::vector<float> ((size_t) aiFrame, 0.0f));
        aiOut.assign ((size_t) nCh, std::vector<float> ((size_t) aiFrame, 0.0f));
        dryDelay.assign ((size_t) nCh, std::vector<float> ((size_t) aiDelay, 0.0f));
        refBuf.assign ((size_t) nCh, std::vector<float> ((size_t) N, 0.0f));
        refSpec.assign ((size_t) nCh, std::vector<std::complex<float>> ((size_t) N));
        noiseAI.assign ((size_t) bins, 1.0e-9f);
        aiPos = 0; delayPos = 0;
        aiAvailable.store (sampleRate > 40000.0 && sampleRate < 50000.0);
        vadSmooth = 0.0f;

        const double fps = sr / hop;
        ddAlpha  = (float) std::pow (0.96, 187.5 / fps);
        sCoef    = (float) std::pow (0.8, 187.5 / fps);
        nDown    = (float) std::pow (0.7, 187.5 / fps);
        aiCoef   = (float) std::pow (0.6, 187.5 / fps);          // misma constante de tiempo con cualquier ventana
        relCoef  = (float) std::exp (-1.0 / (0.018 * fps));       // caida suave de 18 ms en agudos
        protLo   = std::max (1, (int) std::round (3500.0 * N / sr));
        protHi   = std::min (bins - 1, (int) std::round (12000.0 * N / sr));
        gsPrev.assign ((size_t) bins, 0.0f);
        nkArr.assign ((size_t) bins, 0.0f);
        rArr.assign ((size_t) bins, 0.0f);
        riseFactor = (float) std::pow (10.0, 4.0 / 10.0 / fps);   // el ruido estimado sube max 4 dB/s
        fastRise   = (float) std::pow (10.0, 60.0 / 10.0 / fps);  // al arrancar: 60 dB/s
        startupFrames = (long) (0.6 * fps);
    }

    int getLatencySamples() const { return N + aiDelay; }

    void setParams (const CleanerParams& p) { params = p; }

    void clearLearnedProfile()
    {
        std::fill (learned.begin(), learned.end(), 0.0f);
        learnFrames = 0;
        hasLearnedProfile.store (false);
    }

    // Copia y restaura el perfil (para guardarlo en el proyecto)
    std::vector<float> getLearnedProfile() const { return hasLearnedProfile.load() ? learned : std::vector<float>(); }
    void setLearnedProfile (const std::vector<float>& prof)
    {
        if ((int) prof.size() == bins)
        {
            learned = prof;
            hasLearnedProfile.store (true);
        }
    }

    // channels: punteros a cada canal, procesado in-place
    void process (float* const* channels, int numChannels, int numSamples)
    {
        const int chs = std::min (numChannels, nCh);
        for (int i = 0; i < numSamples; ++i)
        {
            for (int c = 0; c < chs; ++c)
            {
                const float x = channels[c][i];

                // etapa IA: la senal seca se retrasa lo mismo que la salida de RNNoise
                auto& dl = dryDelay[(size_t) c];
                const float xDel = dl[(size_t) delayPos];
                dl[(size_t) delayPos] = x;
                aiIn[(size_t) c][(size_t) aiPos] = x;
                const float yAI = aiOut[(size_t) c][(size_t) aiPos];

                inBuf[(size_t) c][(size_t) (N - hop + hopCount)] = xDel;
                refBuf[(size_t) c][(size_t) (N - hop + hopCount)] = yAI;
                channels[c][i] = outBuf[(size_t) c][(size_t) hopCount];
            }
            if (++delayPos == aiDelay) delayPos = 0;
            if (++aiPos == aiFrame)
            {
                aiPos = 0;
                processAI (chs);
            }
            if (++hopCount == hop)
            {
                hopCount = 0;
                processFrame (chs);
            }
        }
    }

private:
    void destroyAI()
    {
        for (auto* st : aiStates) if (st != nullptr) rnnoise_destroy (st);
        aiStates.clear();
    }

    void processAI (int chs)
    {
        const bool run = params.aiMode && aiAvailable.load();
        float vad = 0.0f;
        float tmpIn[aiFrame], tmpOut[aiFrame];
        for (int c = 0; c < chs; ++c)
        {
            auto& in = aiIn[(size_t) c];
            auto& out = aiOut[(size_t) c];
            if (run && c < (int) aiStates.size())
            {
                for (int k = 0; k < aiFrame; ++k) tmpIn[k] = in[(size_t) k] * 32768.0f;
                vad += rnnoise_process_frame (aiStates[(size_t) c], tmpOut, tmpIn);
                for (int k = 0; k < aiFrame; ++k) out[(size_t) k] = tmpOut[k] * (1.0f / 32768.0f);
            }
            else
            {
                std::fill (out.begin(), out.end(), 0.0f);
            }
        }
        if (run)
        {
            vad /= (float) chs;
            vadSmooth = vad > vadSmooth ? 0.5f * vadSmooth + 0.5f * vad : 0.85f * vadSmooth + 0.15f * vad;
            voiceActivity.store (vadSmooth);
        }
    }

    void processFrame (int chs)
    {
        // ---- analisis ----
        std::fill (P.begin(), P.end(), 0.0f);
        for (int c = 0; c < chs; ++c)
        {
            auto& X = spec[(size_t) c];
            auto& ib = inBuf[(size_t) c];
            for (int i = 0; i < N; ++i)
                X[(size_t) i] = { ib[(size_t) i] * window[(size_t) i], 0.0f };
            fft.perform (X.data(), false);
            for (int k = 0; k < bins; ++k)
                P[(size_t) k] += std::norm (X[(size_t) k]);
        }
        const float invCh = 1.0f / (float) chs;
        for (int k = 0; k < bins; ++k) P[(size_t) k] = P[(size_t) k] * invCh + 1.0e-12f;

        const bool ai = params.aiMode && aiAvailable.load() && framesSeen > 8;
        if (params.aiMode && aiAvailable.load())
        {
            // ruido segun la IA = lo que RNNoise quito (X - Y)
            std::fill (gTmp.begin(), gTmp.end(), 0.0f);
            for (int c = 0; c < chs; ++c)
            {
                auto& Y = refSpec[(size_t) c];
                auto& rb = refBuf[(size_t) c];
                for (int i = 0; i < N; ++i)
                    Y[(size_t) i] = { rb[(size_t) i] * window[(size_t) i], 0.0f };
                fft.perform (Y.data(), false);
                const auto& X = spec[(size_t) c];
                for (int k = 0; k < bins; ++k)
                    gTmp[(size_t) k] += std::norm (X[(size_t) k] - Y[(size_t) k]);
            }
            for (int k = 0; k < bins; ++k)
                noiseAI[(size_t) k] = aiCoef * noiseAI[(size_t) k] + (1.0f - aiCoef) * gTmp[(size_t) k] * invCh;
        }
        for (int c = 0; c < chs; ++c)
        {
            auto& rb = refBuf[(size_t) c];
            std::copy (rb.begin() + hop, rb.end(), rb.begin());
        }

        // silencio digital (antes de dar play, huecos entre clips): no actualizar el estimador de ruido
        float totalP = 0.0f;
        for (int k = 0; k < bins; ++k) totalP += P[(size_t) k];
        const bool digitalSilence = totalP < 1.0e-9f * (float) bins;
        if (! digitalSilence) ++framesSeen;

        // ---- ruido: seguimiento de minimos sobre potencia suavizada ----
        for (int k = 0; k < bins && ! digitalSilence; ++k)
        {
            float& s = S[(size_t) k];
            s = (framesSeen == 1) ? P[(size_t) k] : sCoef * s + (1.0f - sCoef) * P[(size_t) k];
            float& n = noise[(size_t) k];
            if (framesSeen == 1) n = s;
            else if (s < n) n = nDown * n + (1.0f - nDown) * s;      // baja rapido
            else            n = std::min (n * (framesSeen < startupFrames ? fastRise : riseFactor), s); // sube despacio
        }

        // ---- LEARN: perfil fijo de ruido ----
        if (params.learn)
        {
            if (! wasLearning) { std::fill (learned.begin(), learned.end(), 0.0f); learnFrames = 0; }
            ++learnFrames;
            const float a = 1.0f / (float) learnFrames;
            for (int k = 0; k < bins; ++k)
                learned[(size_t) k] += a * (P[(size_t) k] - learned[(size_t) k]);
            if (learnFrames > 10) hasLearnedProfile.store (true);
        }
        wasLearning = params.learn;
        const bool fixedProfile = params.useLearned && hasLearnedProfile.load() && ! params.learn;

        // ---- reverb tardia (Lebart) ----
        const float t60 = std::max (0.1f, params.t60);
        const float delta = 3.0f * std::log (10.0f) / t60;
        const float decay = std::exp (-2.0f * delta * (float) (delayFrames * hop) / (float) sr);
        const auto& old = hist[(size_t) ((histPos + 1) % (delayFrames + 1))]; // el mas antiguo
        auto& cur = hist[(size_t) histPos];

        // ---- mascaras ----
        const float over = 1.5f * params.strength;   // compensa el sesgo del minimo
        float eV = 0.0f, eN = 0.0f, eR = 0.0f, eIn = 0.0f, eOut = 0.0f;

        for (int k = 0; k < bins; ++k)
        {
            const float p = P[(size_t) k];
            float nk = ai ? std::max (noiseAI[(size_t) k] * 1.3f * params.strength, 0.3f * noise[(size_t) k] * over)
                          : fixedProfile ? std::max (learned[(size_t) k], 0.5f * noise[(size_t) k] * over)
                                         : noise[(size_t) k] * over;
            nk = std::max (nk, 1.0e-12f);

            // la reverb sale de la energia "limpia" de hace >50 ms
            const float r = 0.35f * decay * old[(size_t) k] * params.strength;
            const float interf = nk + r + 1.0e-12f;
            nkArr[(size_t) k] = nk;
            rArr[(size_t) k] = r;

            const float post = p / interf;
            const float prio = ddAlpha * (prevSpeech[(size_t) k] / interf) + (1.0f - ddAlpha) * std::max (post - 1.0f, 0.0f);
            float g = prio / (1.0f + prio);
            g = std::clamp (g, 0.0f, 1.0f);
            gTmp[(size_t) k] = g;

        }

        // suavizado en frecuencia de la mascara de voz (menos "ruido musical")
        for (int k = 0; k < bins; ++k)
        {
            const float a = gTmp[(size_t) std::max (0, k - 1)];
            const float b = gTmp[(size_t) k];
            const float c = gTmp[(size_t) std::min (bins - 1, k + 1)];
            gS[(size_t) k] = 0.25f * a + 0.5f * b + 0.25f * c;
        }

        // ---- proteccion de "S" y respiraciones ----
        // Si la banda de agudos (3.5-12 kHz) sube claramente por encima del ruido, es una consonante
        // o una respiracion: no se recorta, y su cola cae despacio para que no suene cortada.
        if (params.protectSibilance)
        {
            float hb = 0.0f, hn = 0.0f;
            for (int k = protLo; k <= protHi; ++k) { hb += P[(size_t) k]; hn += nkArr[(size_t) k] + rArr[(size_t) k]; }
            const float snrHB = hb / (hn + 1.0e-12f);
            const float protect = std::clamp ((snrHB - 2.0f) / 4.0f, 0.0f, 1.0f);
            protEnv = std::max (protect, protEnv * relCoef);
            if (protEnv > 0.02f)
                for (int k = protLo; k < bins; ++k)
                {
                    float& gsk = gS[(size_t) k];
                    gsk = std::max (gsk, 0.95f * protect);
                    gsk = std::max (gsk, gsPrev[(size_t) k] * relCoef * std::min (1.0f, protEnv * 2.0f));
                }
        }
        std::copy (gS.begin(), gS.end(), gsPrev.begin());

        for (int k = 0; k < bins; ++k)
        {
            const float p = P[(size_t) k];
            const float gs = gS[(size_t) k];
            const float nk = nkArr[(size_t) k];
            const float r = rArr[(size_t) k];
            const float rest = 1.0f - gs;
            const float tot = nk + r + 1.0e-12f;
            const float gn = rest * nk / tot;
            const float gr = rest * r / tot;

            float g = params.voiceGain * gs + params.noiseGain * gn + params.reverbGain * gr;
            if (params.delta) g = 1.0f - g;   // escuchar solo lo que se quita
            if (params.bypass) g = 1.0f;
            finalG[(size_t) k] = g;

            prevSpeech[(size_t) k] = gs * gs * p;
            cur[(size_t) k] = std::max (p - nk, 0.0f);   // energia sin ruido -> genera la cola de reverb

            eIn += p;
            eOut += p * g * g;
            eV += gs * gs * p;
            eN += gn * gn * p;
            eR += gr * gr * p;

            uiIn[(size_t) k]  = 0.7f * uiIn[(size_t) k]  + 0.3f * p;
            uiOut[(size_t) k] = 0.7f * uiOut[(size_t) k] + 0.3f * p * g * g;
        }
        histPos = (histPos + 1) % (delayFrames + 1);

        // ---- sintesis ----
        const float scale = 0.5f / (float) N;  // 1/N de la IFFT y 1/2 por solape sqrt-Hann^2 al 75 %
        for (int c = 0; c < chs; ++c)
        {
            auto& X = spec[(size_t) c];
            for (int k = 0; k < bins; ++k) X[(size_t) k] *= finalG[(size_t) k];
            for (int k = bins; k < N; ++k) X[(size_t) k] = std::conj (X[(size_t) (N - k)]);
            fft.perform (X.data(), true);

            auto& ob = outBuf[(size_t) c];
            std::copy (ob.begin() + hop, ob.end(), ob.begin());
            std::fill (ob.end() - hop, ob.end(), 0.0f);
            for (int i = 0; i < N; ++i)
                ob[(size_t) i] += X[(size_t) i].real() * window[(size_t) i] * scale;

            auto& ib = inBuf[(size_t) c];
            std::copy (ib.begin() + hop, ib.end(), ib.begin());
        }

        // ---- datos para la interfaz ----
        const float norm = 4.0f / ((float) N * (float) N);
        for (int k = 0; k < bins; ++k)
        {
            inSpec[k].store (uiIn[(size_t) k] * norm, std::memory_order_relaxed);
            outSpec[k].store (uiOut[(size_t) k] * norm, std::memory_order_relaxed);
        }
        auto toDb = [norm] (float e) { return 10.0f * std::log10 (e * norm + 1.0e-12f); };
        auto smooth = [] (std::atomic<float>& a, float v) { a.store (0.8f * a.load() + 0.2f * v); };
        smooth (levelVoice, toDb (eV));
        smooth (levelNoise, toDb (eN));
        smooth (levelReverb, toDb (eR));
        smooth (levelIn, toDb (eIn));
        smooth (levelOut, toDb (eOut));

        if (! (params.aiMode && aiAvailable.load()))
        {
            // sin IA: actividad de voz aproximada por la proporcion de energia de voz
            const float ratio = eV / (eV + eN + eR + 1.0e-12f);
            const float v = std::clamp ((ratio - 0.3f) / 0.5f, 0.0f, 1.0f);
            vadSmooth = v > vadSmooth ? 0.6f * vadSmooth + 0.4f * v : 0.9f * vadSmooth + 0.1f * v;
            voiceActivity.store (vadSmooth);
        }
    }

    double sr = 48000.0;
    int nCh = 2, N = 1024, hop = 256, bins = 513;
    SimpleFFT fft;
    std::vector<float> window;
    std::vector<std::vector<float>> inBuf, outBuf;
    std::vector<std::vector<std::complex<float>>> spec;
    std::vector<float> P, S, noise, learned, prevSpeech, gS, gTmp, finalG, uiIn, uiOut;
    std::vector<std::vector<float>> hist;
    int histPos = 0, delayFrames = 9;
    int hopCount = 0;
    long framesSeen = 0;
    int learnFrames = 0;
    bool wasLearning = false;
    float riseFactor = 1.0f, fastRise = 1.0f;
    float ddAlpha = 0.96f, relCoef = 0.9f, sCoef = 0.8f, nDown = 0.7f, aiCoef = 0.6f;
    int protLo = 40, protHi = 128;
    std::vector<float> gsPrev, nkArr, rArr;
    float protEnv = 0.0f;
    long startupFrames = 100;
    CleanerParams params;

    std::vector<DenoiseState*> aiStates;
    std::vector<std::vector<float>> aiIn, aiOut, dryDelay, refBuf;
    std::vector<std::vector<std::complex<float>>> refSpec;
    std::vector<float> noiseAI;
    int aiPos = 0, delayPos = 0;
    float vadSmooth = 0.0f;
};

} // namespace frisao
