#include "audio.hpp"
#include "audio_synth.hpp"
#include <emscripten/emscripten.h>
#include <cmath>
#include <vector>

EM_JS(void, webAudioInit, (int count), {
    if (!window._msAudio) {
        window._msAudio = {
            ctx: null,
            bufs: new Array(count).fill(null),
            pending: [],
            musicPending: null,
            musicBuf: null,
            musicNode: null,
            musicGain: null
        };
    }
    const ensure = () => {
        const AC = window.AudioContext || window.webkitAudioContext;
        if (!AC) return;
        if (!window._msAudio.ctx) window._msAudio.ctx = new AC();
        if (window._msAudio.ctx.state === 'suspended') window._msAudio.ctx.resume().catch(() => {});
    };
    if (!window._msAudioUnlockBound) {
        window._msAudioUnlockBound = true;
        ['pointerdown', 'keydown', 'touchstart', 'mousedown'].forEach((ev) => {
            window.addEventListener(ev, ensure, { passive: true });
        });
    }
});

EM_JS(void, webAudioUploadSfx, (int id, const int16_t* pcmPtr, int sampleCount, int sampleRate), {
    const a = window._msAudio;
    if (!a) return;
    const data = new Float32Array(sampleCount);
    const heap = HEAP16;
    const off = pcmPtr >> 1;
    for (let i = 0; i < sampleCount; i++) {
        data[i] = heap[off + i] / 32768.0;
    }
    a.pending[id] = { data, sampleRate };
});

EM_JS(void, webAudioUploadMusic, (const int16_t* pcmPtr, int sampleCount, int sampleRate), {
    const a = window._msAudio;
    if (!a) return;
    const data = new Float32Array(sampleCount);
    const heap = HEAP16;
    const off = pcmPtr >> 1;
    for (let i = 0; i < sampleCount; i++) {
        data[i] = heap[off + i] / 32768.0;
    }
    a.musicPending = { data, sampleRate };
});

EM_JS(void, webAudioPlaySfx, (int id, float volume), {
    const a = window._msAudio;
    if (!a) return;
    if (!a.ctx) {
        const AC = window.AudioContext || window.webkitAudioContext;
        if (!AC) return;
        a.ctx = new AC();
    }
    if (a.ctx.state === 'suspended') a.ctx.resume().catch(() => {});
    if (!a.bufs[id] && a.pending[id]) {
        const p = a.pending[id];
        const buf = a.ctx.createBuffer(1, p.data.length, p.sampleRate);
        buf.getChannelData(0).set(p.data);
        a.bufs[id] = buf;
    }
    const buf = a.bufs[id];
    if (!buf) return;
    const src = a.ctx.createBufferSource();
    src.buffer = buf;
    const gain = a.ctx.createGain();
    gain.gain.value = Math.max(0, Math.min(1, volume));
    src.connect(gain);
    gain.connect(a.ctx.destination);
    src.start();
});

EM_JS(void, webAudioMusicStop, (), {
    const a = window._msAudio;
    if (!a || !a.musicNode) return;
    try { a.musicNode.stop(); } catch (e) {}
    try { a.musicNode.disconnect(); } catch (e) {}
    a.musicNode = null;
    if (a.musicGain) {
        try { a.musicGain.disconnect(); } catch (e) {}
        a.musicGain = null;
    }
});

EM_JS(void, webAudioMusicStart, (float rateMult), {
    const a = window._msAudio;
    if (!a) return;
    if (!a.ctx) {
        const AC = window.AudioContext || window.webkitAudioContext;
        if (!AC) return;
        a.ctx = new AC();
    }
    if (a.ctx.state === 'suspended') a.ctx.resume().catch(() => {});
    if (!a.musicBuf && a.musicPending) {
        const p = a.musicPending;
        const buf = a.ctx.createBuffer(1, p.data.length, p.sampleRate);
        buf.getChannelData(0).set(p.data);
        a.musicBuf = buf;
    }
    if (!a.musicBuf) return;
    if (a.musicNode) {
        try { a.musicNode.stop(); } catch (e) {}
        try { a.musicNode.disconnect(); } catch (e) {}
        a.musicNode = null;
    }
    if (a.musicGain) {
        try { a.musicGain.disconnect(); } catch (e) {}
        a.musicGain = null;
    }
    const src = a.ctx.createBufferSource();
    src.buffer = a.musicBuf;
    src.loop = true;
    src.playbackRate.value = rateMult;
    const gain = a.ctx.createGain();
    gain.gain.value = 0.75;
    src.connect(gain);
    gain.connect(a.ctx.destination);
    src.start();
    a.musicNode = src;
    a.musicGain = gain;
});

EM_JS(void, webAudioMusicSetRate, (float rateMult), {
    const a = window._msAudio;
    if (!a || !a.musicNode) return;
    a.musicNode.playbackRate.value = rateMult;
});

namespace {
static uint32_t g_noiseSeed = 0xCAFEBABEu;
}

bool AudioSystem::init() {
    webAudioInit(SFX_COUNT);
    std::vector<int16_t> pcm;
    for (int i = 0; i < SFX_COUNT; i++) {
        AudioSynth::synthSfxPcm((SfxId)i, SAMPLE_RATE, pcm, g_noiseSeed);
        if (!pcm.empty()) {
            webAudioUploadSfx(i, pcm.data(), (int)pcm.size(), SAMPLE_RATE);
            m_sfx[i].sampleCount = (uint32_t)pcm.size();
        }
    }
    AudioSynth::synthFrightenedLoopPcm(SAMPLE_RATE, pcm);
    if (!pcm.empty()) {
        webAudioUploadMusic(pcm.data(), (int)pcm.size(), SAMPLE_RATE);
        m_music.sampleCount = (uint32_t)pcm.size();
    }
    m_ready = true;
    return true;
}

void AudioSystem::shutdown() {
    webAudioMusicStop();
    m_ready = false;
    m_frightenedPlaying = false;
    m_frightenedRate = 1.0f;
}

void AudioSystem::play(SfxId id, float volume) {
    if (!m_ready || !m_enabled || id >= SFX_COUNT) return;
    webAudioPlaySfx((int)id, volume);
}

void AudioSystem::setEnabled(bool en) {
    m_enabled = en;
    if (!en && m_frightenedPlaying) {
        webAudioMusicStop();
        m_frightenedPlaying = false;
        m_frightenedRate = 1.0f;
    }
}

void AudioSystem::setFrightenedMusic(bool active, float rateMult) {
    if (!m_ready || m_music.sampleCount == 0) return;
    if (active && m_enabled) {
        if (!m_frightenedPlaying) {
            webAudioMusicStart(rateMult);
            m_frightenedPlaying = true;
            m_frightenedRate = rateMult;
        } else if (fabsf(rateMult - m_frightenedRate) > 0.02f) {
            webAudioMusicSetRate(rateMult);
            m_frightenedRate = rateMult;
        }
    } else if (!active && m_frightenedPlaying) {
        webAudioMusicStop();
        m_frightenedPlaying = false;
        m_frightenedRate = 1.0f;
    }
}
