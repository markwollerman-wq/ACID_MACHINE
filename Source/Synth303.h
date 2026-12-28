#pragma once
//==============================================================================
//  A small 303-style preview synth: saw or square, a resonant 4-pole filter with
//  its own decaying envelope, accent (louder + more squelch on loud notes) and
//  glide on slides (overlapping notes). A few voices so pluck chords play too.
//==============================================================================
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace acid
{
    struct SynthParams
    {
        float cutoff = 0.35f;     // 0..1
        float resonance = 0.6f;   // 0..1
        float envMod = 0.55f;     // 0..1
        float decay = 0.4f;       // 0..1
        float drive = 0.3f;       // 0..1
        float volume = 0.7f;      // 0..1
        bool square = false;
    };

    class Synth303
    {
    public:
        void prepare (double sr)
        {
            sampleRate = sr;
            for (auto& v : voices) v = Voice();
        }

        // glide: this note slides from the single note still sounding (a 303 slide)
        void noteOn (int pitch, int velocity, bool glide)
        {
            if (glide)
                for (auto& v : voices)
                    if (v.gate)
                    {
                        v.target = pitch;
                        v.note = pitch;
                        v.gliding = true;
                        v.accent = velocity >= 110;
                        return;
                    }
            Voice* use = nullptr;
            for (auto& v : voices) if (! v.active) { use = &v; break; }
            if (use == nullptr)                                   // steal the quietest
            {
                use = &voices[0];
                for (auto& v : voices) if (v.amp < use->amp) use = &v;
            }
            auto& v = *use;
            const bool wasActive = v.active;
            v.active = v.gate = true;
            v.note = v.target = pitch;
            v.freqNote = (float) pitch;
            v.gliding = false;
            v.accent = velocity >= 110;
            v.vel = juce::jlimit (0.2f, 1.0f, (float) velocity / 127.0f);
            v.fenv = 1.0f;
            v.release = false;
            if (! wasActive) { v.amp = 0.0f; v.phase = 0.0; for (auto& s : v.s) s = 0.0f; }
        }

        void noteOff (int pitch)
        {
            for (auto& v : voices)
                if (v.active && v.gate && v.note == pitch) { v.gate = false; v.release = true; }
        }

        void allOff()
        {
            for (auto& v : voices) { v.gate = false; v.release = true; }
        }

        void render (float* L, float* R, int n, const SynthParams& p)
        {
            const float sr = (float) sampleRate;
            const float baseCut = 60.0f * std::pow (2.0f, p.cutoff * 7.5f);          // 60 Hz .. 11 kHz
            const float res = p.resonance * 3.6f;
            const float decaySec = 0.06f + p.decay * p.decay * 1.6f;
            const float fenvCoef = std::exp (-1.0f / (decaySec * sr));
            const float glideCoef = std::exp (-1.0f / (0.045f * sr));                // ~45 ms slides
            const float atk = 1.0f - std::exp (-1.0f / (0.002f * sr));
            const float rel = 1.0f - std::exp (-1.0f / (0.012f * sr));
            const float drive = 1.0f + p.drive * 6.0f;
            const float outGain = p.volume * 0.35f;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                for (int i = 0; i < n; ++i)
                {
                    if (v.gliding) v.freqNote = (float) v.target + (v.freqNote - (float) v.target) * glideCoef;
                    const float f = 440.0f * std::pow (2.0f, (v.freqNote - 69.0f) / 12.0f);
                    const double inc = f / sampleRate;
                    v.phase += inc;
                    if (v.phase >= 1.0) v.phase -= 1.0;
                    const float ph = (float) v.phase;
                    // band-limited saw / square (polyBLEP)
                    float osc = 2.0f * ph - 1.0f - blep (ph, (float) inc);
                    if (p.square)
                    {
                        float ph2 = ph + 0.5f; if (ph2 >= 1.0f) ph2 -= 1.0f;
                        osc = osc - (2.0f * ph2 - 1.0f - blep (ph2, (float) inc));
                    }
                    // filter: cutoff swept by its own envelope, accent adds more sweep
                    v.fenv *= fenvCoef;
                    const float mod = p.envMod * (v.accent ? 1.5f : 1.0f) * v.fenv * 4.5f;
                    const float fc = juce::jlimit (20.0f, sr * 0.45f, baseCut * std::pow (2.0f, mod) * (0.6f + 0.4f * v.vel));
                    const float g = std::tan (juce::MathConstants<float>::pi * fc / sr);
                    const float G = g / (1.0f + g);
                    float x = std::tanh (osc - res * v.s[3]);
                    for (auto& st : v.s)
                    {
                        const float vv = (x - st) * G;
                        const float y = vv + st;
                        st = y + vv;
                        x = y;
                    }
                    // amp: gate with fast attack / release
                    const float tgt = v.gate ? 1.0f : 0.0f;
                    v.amp += (tgt - v.amp) * (v.gate ? atk : rel);
                    const float level = v.amp * (v.accent ? 1.25f : 0.85f) * (0.55f + 0.45f * v.vel);
                    const float out = std::tanh (x * drive) / std::tanh (drive) * level * outGain;
                    L[i] += out;
                    R[i] += out;
                    if (v.release && v.amp < 1.0e-4f) { v.active = false; break; }
                }
            }
        }

    private:
        static float blep (float t, float dt)
        {
            if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
            if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
            return 0.0f;
        }

        struct Voice
        {
            bool active = false, gate = false, gliding = false, accent = false, release = false;
            int note = 0, target = 0;
            float freqNote = 60.0f, vel = 0.8f, fenv = 0.0f, amp = 0.0f;
            double phase = 0.0;
            float s[4] = { 0, 0, 0, 0 };
        };
        Voice voices[6];
        double sampleRate = 44100.0;
    };
}
