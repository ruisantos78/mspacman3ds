#pragma once
#include <cstdint>
#include <cmath>
#include <vector>
#include "audio.hpp"

// Shared procedural PCM synthesizer used by both Nintendo 3DS (NDSP) and Web (Web Audio API).
namespace AudioSynth {

enum WaveKind { WAVE_SQUARE, WAVE_TRIANGLE, WAVE_SAW, WAVE_NOISE };

struct NoteStep {
    float f0;
    float f1;
    float dur;
    float vol;
    WaveKind wave;
};

static inline float nextNoise(uint32_t& noiseSeed) {
    uint32_t x = noiseSeed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    noiseSeed = x;
    return ((x & 0xFFFF) / 32768.0f) - 1.0f;
}

static inline void synthSequencePcm(const NoteStep* steps, int count, int sampleRate,
                                    std::vector<int16_t>& out, uint32_t& noiseSeed) {
    uint32_t total = 0;
    for (int i = 0; i < count; i++) total += (uint32_t)(steps[i].dur * sampleRate);
    out.clear();
    if (total == 0) return;
    out.resize(total, 0);

    uint32_t cursor = 0;
    float phase = 0.0f;
    for (int i = 0; i < count; i++) {
        const NoteStep& s = steps[i];
        uint32_t n = (uint32_t)(s.dur * sampleRate);
        for (uint32_t k = 0; k < n && cursor < total; k++, cursor++) {
            float u = (n > 1) ? (k / (float)(n - 1)) : 0.0f;
            float freq = s.f0 + (s.f1 - s.f0) * u;
            phase += freq / (float)sampleRate;
            float frac = phase - floorf(phase);

            float v = 0.0f;
            switch (s.wave) {
                case WAVE_SQUARE:   v = (frac < 0.5f) ? 1.0f : -1.0f; break;
                case WAVE_TRIANGLE: v = (frac < 0.5f) ? (frac * 4.0f - 1.0f) : (3.0f - frac * 4.0f); break;
                case WAVE_SAW:      v = frac * 2.0f - 1.0f; break;
                case WAVE_NOISE:    v = nextNoise(noiseSeed); break;
            }
            float env = 1.0f;
            if (k < 40) env = k / 40.0f;
            else if (n - k < 160) env = (n - k) / 160.0f;

            float sample = v * s.vol * env * 14000.0f;
            if (sample > 32767.0f) sample = 32767.0f;
            if (sample < -32768.0f) sample = -32768.0f;
            out[cursor] = (int16_t)sample;
        }
    }
}

static inline void synthSfxPcm(SfxId id, int sampleRate,
                               std::vector<int16_t>& out, uint32_t& noiseSeed) {
    out.clear();
    switch (id) {
        case SFX_WAKA1: { // waka A: quick downward chirp
            const NoteStep s[] = {{880, 380, 0.07f, 0.8f, WAVE_SQUARE}};
            synthSequencePcm(s, 1, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_WAKA2: { // waka B: quick upward chirp
            const NoteStep s[] = {{380, 880, 0.07f, 0.8f, WAVE_SQUARE}};
            synthSequencePcm(s, 1, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_POWER: { // power pellet siren sweep
            const NoteStep s[] = {
                {180, 620, 0.18f, 0.75f, WAVE_SAW},
                {620, 180, 0.18f, 0.75f, WAVE_SAW},
                {180, 620, 0.14f, 0.7f, WAVE_SAW},
            };
            synthSequencePcm(s, 3, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_GHOST_EATEN: { // ghost eaten: rising sweep
            const NoteStep s[] = {{160, 1400, 0.28f, 0.9f, WAVE_SQUARE}};
            synthSequencePcm(s, 1, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_DEATH: { // death: descending wah-wah then two thuds
            const NoteStep s[] = {
                {520, 520, 0.14f, 0.85f, WAVE_SQUARE}, {440, 440, 0.14f, 0.85f, WAVE_SQUARE},
                {380, 380, 0.14f, 0.85f, WAVE_SQUARE}, {300, 300, 0.16f, 0.85f, WAVE_SQUARE},
                {220, 180, 0.22f, 0.85f, WAVE_SQUARE}, {120, 60, 0.20f, 0.9f, WAVE_TRIANGLE},
                {90, 50, 0.30f, 0.9f, WAVE_TRIANGLE},
            };
            synthSequencePcm(s, 7, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_EXTRA_LIFE: { // extra life arpeggio
            const NoteStep s[] = {
                {660, 660, 0.09f, 0.85f, WAVE_SQUARE}, {880, 880, 0.09f, 0.85f, WAVE_SQUARE},
                {990, 990, 0.09f, 0.85f, WAVE_SQUARE}, {1320, 1320, 0.22f, 0.9f, WAVE_SQUARE},
            };
            synthSequencePcm(s, 4, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_FRUIT: { // fruit ding
            const NoteStep s[] = {
                {1046, 1046, 0.10f, 0.85f, WAVE_SQUARE}, {1568, 1568, 0.25f, 0.85f, WAVE_SQUARE},
            };
            synthSequencePcm(s, 2, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_START: { // READY! start jingle: bouncy arpeggio
            const NoteStep s[] = {
                {523, 523, 0.10f, 0.85f, WAVE_SQUARE}, {659, 659, 0.10f, 0.85f, WAVE_SQUARE},
                {784, 784, 0.10f, 0.85f, WAVE_SQUARE}, {1046, 1046, 0.12f, 0.9f, WAVE_SQUARE},
                {784, 784, 0.10f, 0.85f, WAVE_SQUARE}, {1046, 1318, 0.30f, 0.9f, WAVE_SQUARE},
            };
            synthSequencePcm(s, 6, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_LEVEL_CLEAR: { // level clear run
            const NoteStep s[] = {
                {523, 523, 0.08f, 0.85f, WAVE_SQUARE}, {659, 659, 0.08f, 0.85f, WAVE_SQUARE},
                {784, 784, 0.08f, 0.85f, WAVE_SQUARE}, {1046, 1046, 0.08f, 0.85f, WAVE_SQUARE},
                {1318, 1318, 0.25f, 0.9f, WAVE_SQUARE},
            };
            synthSequencePcm(s, 5, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_CLICK: {
            const NoteStep s[] = {{740, 740, 0.05f, 0.7f, WAVE_SQUARE}};
            synthSequencePcm(s, 1, sampleRate, out, noiseSeed);
            break;
        }
        case SFX_SELECT: {
            const NoteStep t[] = {{520, 980, 0.09f, 0.8f, WAVE_SQUARE}};
            synthSequencePcm(t, 1, sampleRate, out, noiseSeed);
            break;
        }
        default:
            break;
    }
}

// Original 2-second looping frightened theme (lead wail + bass).
static inline void synthFrightenedLoopPcm(int sampleRate, std::vector<int16_t>& out) {
    static const float lead[16] = {
        440, 392, 330, 262, 294, 330, 392, 440,
        466, 440, 392, 330, 294, 330, 262, 294,
    };
    const int stepSamples = (int)(0.125f * (float)sampleRate);
    const uint32_t total = (uint32_t)(stepSamples * 16);
    out.clear();
    if (total == 0) return;
    out.resize(total, 0);

    const float TAU = 6.2831853f;
    uint32_t cursor = 0;
    float phaseL = 0.0f, phaseB = 0.0f;
    for (int s = 0; s < 16; s++) {
        float fL = lead[s];
        float fB = lead[s & ~1] * 0.25f;
        for (int k = 0; k < stepSamples && cursor < total; k++, cursor++) {
            float env = 1.0f;
            if (k < 110) env = k / 110.0f;
            else if (stepSamples - k < 660) env = (float)(stepSamples - k) / 660.0f;
            phaseL += fL / (float)sampleRate;
            phaseB += fB / (float)sampleRate;
            float vL = sinf(phaseL * TAU) + 0.35f * sinf(phaseL * TAU * 3.0f);
            float vB = sinf(phaseB * TAU);
            float sample = (vL * 0.55f + vB * 0.45f) * env * 10000.0f;
            if (sample > 32767.0f) sample = 32767.0f;
            if (sample < -32768.0f) sample = -32768.0f;
            out[cursor] = (int16_t)sample;
        }
    }
}

} // namespace AudioSynth
