#include "audio.hpp"
#include <cmath>
#include <cstring>
#include <vector>

namespace {

enum WaveKind { WAVE_SQUARE, WAVE_TRIANGLE, WAVE_SAW, WAVE_NOISE };

struct NoteStep {
    float f0;
    float f1;
    float dur;
    float vol;
    WaveKind wave;
};

static uint32_t g_noiseSeed = 0xCAFEBABEu;
static inline float nextNoise() {
    uint32_t x = g_noiseSeed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_noiseSeed = x;
    return ((x & 0xFFFF) / 32768.0f) - 1.0f;
}

static void synthSequence(SfxBuffer& out, const NoteStep* steps, int count, int sampleRate) {
    uint32_t total = 0;
    for (int i = 0; i < count; i++) total += (uint32_t)(steps[i].dur * sampleRate);
    if (total == 0) return;

    int16_t* pcm = (int16_t*)linearAlloc(total * sizeof(int16_t));
    if (!pcm) return;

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
                case WAVE_NOISE:    v = nextNoise(); break;
            }
            float env = 1.0f;
            if (k < 40) env = k / 40.0f;
            else if (n - k < 160) env = (n - k) / 160.0f;

            float sample = v * s.vol * env * 14000.0f;
            if (sample > 32767.0f) sample = 32767.0f;
            if (sample < -32768.0f) sample = -32768.0f;
            pcm[cursor] = (int16_t)sample;
        }
    }

    DSP_FlushDataCache(pcm, total * sizeof(int16_t));
    out.pcm = pcm;
    out.sampleCount = total;
    memset(&out.waveBuf, 0, sizeof(out.waveBuf));
    out.waveBuf.data_vaddr = pcm;
    out.waveBuf.nsamples = total;
    out.waveBuf.looping = false;
    out.waveBuf.status = NDSP_WBUF_DONE;
}

// Original 2-second looping frightened theme (lead wail + bass), synthesized
// once at init into a looping NDSP buffer on the dedicated music channel.
static void synthFrightenedLoop(SfxBuffer& out, int sampleRate) {
    static const float lead[16] = {
        440, 392, 330, 262, 294, 330, 392, 440,
        466, 440, 392, 330, 294, 330, 262, 294,
    };
    const int stepSamples = (int)(0.125f * (float)sampleRate);
    const uint32_t total = (uint32_t)(stepSamples * 16);
    int16_t* pcm = (int16_t*)linearAlloc(total * sizeof(int16_t));
    if (!pcm) return;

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
            pcm[cursor] = (int16_t)sample;
        }
    }
    DSP_FlushDataCache(pcm, total * sizeof(int16_t));
    out.pcm = pcm;
    out.sampleCount = total;
    memset(&out.waveBuf, 0, sizeof(out.waveBuf));
    out.waveBuf.data_vaddr = pcm;
    out.waveBuf.nsamples = total;
    out.waveBuf.looping = true;
    out.waveBuf.status = NDSP_WBUF_DONE;
}

} // namespace

bool AudioSystem::init() {
    if (R_FAILED(ndspInit())) {
        m_ready = false;
        return false;
    }
    m_ready = true;
    ndspSetOutputMode(NDSP_OUTPUT_MONO);
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
        ndspChnReset(ch);
        ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
        ndspChnSetRate(ch, (float)SAMPLE_RATE);
        ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
    }

    // --- Pac-Man SFX (procedural, no copied assets) ---
    {   // waka A: quick downward chirp
        const NoteStep s[] = {{880, 380, 0.07f, 0.8f, WAVE_SQUARE}};
        synthSequence(m_sfx[SFX_WAKA1], s, 1, SAMPLE_RATE);
    }
    {   // waka B: quick upward chirp
        const NoteStep s[] = {{380, 880, 0.07f, 0.8f, WAVE_SQUARE}};
        synthSequence(m_sfx[SFX_WAKA2], s, 1, SAMPLE_RATE);
    }
    {   // power pellet siren sweep
        const NoteStep s[] = {
            {180, 620, 0.18f, 0.75f, WAVE_SAW},
            {620, 180, 0.18f, 0.75f, WAVE_SAW},
            {180, 620, 0.14f, 0.7f, WAVE_SAW},
        };
        synthSequence(m_sfx[SFX_POWER], s, 3, SAMPLE_RATE);
    }
    {   // ghost eaten: rising sweep
        const NoteStep s[] = {{160, 1400, 0.28f, 0.9f, WAVE_SQUARE}};
        synthSequence(m_sfx[SFX_GHOST_EATEN], s, 1, SAMPLE_RATE);
    }
    {   // death: descending wah-wah then two thuds
        const NoteStep s[] = {
            {520, 520, 0.14f, 0.85f, WAVE_SQUARE}, {440, 440, 0.14f, 0.85f, WAVE_SQUARE},
            {380, 380, 0.14f, 0.85f, WAVE_SQUARE}, {300, 300, 0.16f, 0.85f, WAVE_SQUARE},
            {220, 180, 0.22f, 0.85f, WAVE_SQUARE}, {120, 60, 0.20f, 0.9f, WAVE_TRIANGLE},
            {90, 50, 0.30f, 0.9f, WAVE_TRIANGLE},
        };
        synthSequence(m_sfx[SFX_DEATH], s, 7, SAMPLE_RATE);
    }
    {   // extra life arpeggio
        const NoteStep s[] = {
            {660, 660, 0.09f, 0.85f, WAVE_SQUARE}, {880, 880, 0.09f, 0.85f, WAVE_SQUARE},
            {990, 990, 0.09f, 0.85f, WAVE_SQUARE}, {1320, 1320, 0.22f, 0.9f, WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_EXTRA_LIFE], s, 4, SAMPLE_RATE);
    }
    {   // fruit ding
        const NoteStep s[] = {
            {1046, 1046, 0.10f, 0.85f, WAVE_SQUARE}, {1568, 1568, 0.25f, 0.85f, WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_FRUIT], s, 2, SAMPLE_RATE);
    }
    {   // READY! start jingle: bouncy arpeggio
        const NoteStep s[] = {
            {523, 523, 0.10f, 0.85f, WAVE_SQUARE}, {659, 659, 0.10f, 0.85f, WAVE_SQUARE},
            {784, 784, 0.10f, 0.85f, WAVE_SQUARE}, {1046, 1046, 0.12f, 0.9f, WAVE_SQUARE},
            {784, 784, 0.10f, 0.85f, WAVE_SQUARE}, {1046, 1318, 0.30f, 0.9f, WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_START], s, 6, SAMPLE_RATE);
    }
    {   // level clear run
        const NoteStep s[] = {
            {523, 523, 0.08f, 0.85f, WAVE_SQUARE}, {659, 659, 0.08f, 0.85f, WAVE_SQUARE},
            {784, 784, 0.08f, 0.85f, WAVE_SQUARE}, {1046, 1046, 0.08f, 0.85f, WAVE_SQUARE},
            {1318, 1318, 0.25f, 0.9f, WAVE_SQUARE},
        };
        synthSequence(m_sfx[SFX_LEVEL_CLEAR], s, 5, SAMPLE_RATE);
    }
    {
        const NoteStep s[] = {{740, 740, 0.05f, 0.7f, WAVE_SQUARE}};
        synthSequence(m_sfx[SFX_CLICK], s, 1, SAMPLE_RATE);
        const NoteStep t[] = {{520, 980, 0.09f, 0.8f, WAVE_SQUARE}};
        synthSequence(m_sfx[SFX_SELECT], t, 1, SAMPLE_RATE);
    }

    synthFrightenedLoop(m_music, SAMPLE_RATE);

    return true;
}

void AudioSystem::shutdown() {
    if (m_ready) {
        ndspExit();
        m_ready = false;
    }
    for (auto& s : m_sfx) {
        if (s.pcm) {
            linearFree(s.pcm);
            s.pcm = nullptr;
            s.sampleCount = 0;
        }
    }
    if (m_music.pcm) {
        linearFree(m_music.pcm);
        m_music.pcm = nullptr;
        m_music.sampleCount = 0;
    }
    m_frightenedPlaying = false;
}

void AudioSystem::play(SfxId id, float volume) {
    if (!m_ready || !m_enabled || id >= SFX_COUNT) return;
    SfxBuffer& buf = m_sfx[id];
    if (!buf.pcm || buf.sampleCount == 0) return;

    int ch = m_nextChannel;
    m_nextChannel = (m_nextChannel + 1) % NUM_SFX_CHANNELS;

    float mix[12] = {0};
    mix[0] = volume;
    mix[1] = volume;
    ndspChnWaveBufClear(ch);
    ndspChnSetMix(ch, mix);
    buf.waveBuf.status = NDSP_WBUF_DONE;
    ndspChnWaveBufAdd(ch, &buf.waveBuf);
}

void AudioSystem::setEnabled(bool en) {
    m_enabled = en;
    if (!en && m_frightenedPlaying) {
        ndspChnWaveBufClear(MUSIC_CHANNEL);
        m_frightenedPlaying = false;
        m_frightenedRate = 1.0f;
    }
}

void AudioSystem::setFrightenedMusic(bool active, float rateMult) {
    if (!m_ready || !m_music.pcm) return;
    if (active && m_enabled) {
        if (!m_frightenedPlaying) {
            ndspChnWaveBufClear(MUSIC_CHANNEL);
            float mix[12] = {0};
            mix[0] = 0.75f;
            mix[1] = 0.75f;
            ndspChnSetMix(MUSIC_CHANNEL, mix);
            ndspChnSetRate(MUSIC_CHANNEL, (float)SAMPLE_RATE * rateMult);
            m_music.waveBuf.status = NDSP_WBUF_DONE;
            ndspChnWaveBufAdd(MUSIC_CHANNEL, &m_music.waveBuf);
            m_frightenedPlaying = true;
            m_frightenedRate = rateMult;
        } else if (fabsf(rateMult - m_frightenedRate) > 0.02f) {
            ndspChnSetRate(MUSIC_CHANNEL, (float)SAMPLE_RATE * rateMult);
            m_frightenedRate = rateMult;
        }
    } else if (!active && m_frightenedPlaying) {
        ndspChnWaveBufClear(MUSIC_CHANNEL);
        m_frightenedPlaying = false;
        m_frightenedRate = 1.0f;
        ndspChnSetRate(MUSIC_CHANNEL, (float)SAMPLE_RATE);
    }
}
