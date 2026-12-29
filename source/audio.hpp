#pragma once
#ifdef __3DS__
#include <3ds.h>
#endif
#include <cstdint>

enum SfxId : uint8_t {
    SFX_WAKA1 = 0,
    SFX_WAKA2,
    SFX_POWER,
    SFX_GHOST_EATEN,
    SFX_DEATH,
    SFX_EXTRA_LIFE,
    SFX_FRUIT,
    SFX_START,
    SFX_LEVEL_CLEAR,
    SFX_CLICK,
    SFX_SELECT,
    SFX_COUNT
};

struct SfxBuffer {
    int16_t* pcm = nullptr;
    uint32_t sampleCount = 0;
#ifdef __3DS__
    ndspWaveBuf waveBuf;
#endif
};

class AudioSystem {
public:
    bool init();
    void shutdown();
    void setEnabled(bool en);
    bool isEnabled() const { return m_enabled; }
    bool isReady() const { return m_ready; }

    // Looping frightened-mode music on a dedicated channel.
    // rateMult > 1 raises pitch/speed (used as the power-up runs out).
    void setFrightenedMusic(bool active, float rateMult);

    void play(SfxId id, float volume = 1.0f);
    void playWaka(bool alt) { play(alt ? SFX_WAKA2 : SFX_WAKA1, 0.8f); }
    void playPower()        { play(SFX_POWER, 0.9f); }
    void playGhostEaten()   { play(SFX_GHOST_EATEN, 1.0f); }
    void playDeath()        { play(SFX_DEATH, 1.0f); }
    void playExtraLife()    { play(SFX_EXTRA_LIFE, 0.95f); }
    void playFruit()        { play(SFX_FRUIT, 0.95f); }
    void playStart()        { play(SFX_START, 0.95f); }
    void playLevelClear()   { play(SFX_LEVEL_CLEAR, 0.95f); }
    void playClick()        { play(SFX_CLICK, 0.8f); }
    void playSelect()       { play(SFX_SELECT, 0.9f); }

private:
    static constexpr int SAMPLE_RATE = 22050;
#ifdef __3DS__
    static constexpr int NUM_CHANNELS = 8;
    static constexpr int NUM_SFX_CHANNELS = 7; // channel 7 is reserved for music
    static constexpr int MUSIC_CHANNEL = 7;
#endif

    bool m_ready = false;
    bool m_enabled = true;
#ifdef __3DS__
    int m_nextChannel = 0;
#endif
    SfxBuffer m_sfx[SFX_COUNT];
    SfxBuffer m_music;
    bool m_frightenedPlaying = false;
    float m_frightenedRate = 1.0f;
};
