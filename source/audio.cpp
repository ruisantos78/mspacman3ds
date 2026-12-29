#include "audio.hpp"
#include "audio_synth.hpp"
#include <cmath>
#include <cstring>
#include <vector>

namespace {

static uint32_t g_noiseSeed = 0xCAFEBABEu;

static void uploadBuffer(SfxBuffer& out, const std::vector<int16_t>& samples, bool looping) {
    if (samples.empty()) return;
    uint32_t total = (uint32_t)samples.size();
    int16_t* pcm = (int16_t*)linearAlloc(total * sizeof(int16_t));
    if (!pcm) return;

    memcpy(pcm, samples.data(), total * sizeof(int16_t));
    DSP_FlushDataCache(pcm, total * sizeof(int16_t));

    out.pcm = pcm;
    out.sampleCount = total;
    memset(&out.waveBuf, 0, sizeof(out.waveBuf));
    out.waveBuf.data_vaddr = pcm;
    out.waveBuf.nsamples = total;
    out.waveBuf.looping = looping;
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

    std::vector<int16_t> samples;
    for (int i = 0; i < SFX_COUNT; i++) {
        AudioSynth::synthSfxPcm((SfxId)i, SAMPLE_RATE, samples, g_noiseSeed);
        uploadBuffer(m_sfx[i], samples, false);
    }

    AudioSynth::synthFrightenedLoopPcm(SAMPLE_RATE, samples);
    uploadBuffer(m_music, samples, true);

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
