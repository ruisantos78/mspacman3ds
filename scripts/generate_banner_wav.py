#!/usr/bin/env python3
"""Generate meta/banner.wav: original chiptune loop (44100 Hz stereo), trimmed to 1.4 s for HOME banner limits."""
import math
import struct
import wave
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "meta" / "banner.wav"
SR = 44100  # HOME banner audio must be 44100 Hz stereo

# Cheerful original arpeggio (not a transcription of any copyrighted theme)
NOTES = [
    (523.25, 0.12), (659.25, 0.12), (783.99, 0.12), (1046.50, 0.24),
    (783.99, 0.12), (1046.50, 0.12), (880.00, 0.12), (659.25, 0.24),
    (587.33, 0.12), (739.99, 0.12), (880.00, 0.12), (1174.66, 0.24),
]
BASS = [130.81, 196.00, 146.83, 196.00, 174.61, 196.00, 130.81, 196.00]


def main():
    frames = []
    total = sum(d for _, d in NOTES)
    # pad/cut to exactly ~4.3 s loop
    t = 0.0
    bass_idx = 0
    bass_t = 0.0
    for freq, dur in NOTES:
        n = int(dur * SR)
        for i in range(n):
            tt = i / SR
            lead = 1.0 if (freq * tt) % 1.0 < 0.5 else -1.0
            env = min(1.0, i / 200.0) * (1.0 if n - i > 400 else (n - i) / 400.0)
            bt = bass_t + tt
            bf = BASS[bass_idx % len(BASS)]
            bass = 1.0 if (bf * bt) % 1.0 < 0.5 else -1.0
            sample = (lead * 0.55 + bass * 0.30) * env * 12000.0
            frames.append(struct.pack('<hh', int(max(-32768, min(32767, sample))), int(max(-32768, min(32767, sample)))))
        bass_t += dur
        if bass_t >= 0.48:
            bass_t -= 0.48
            bass_idx += 1
        t += dur
    with wave.open(str(OUT), 'wb') as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(SR)
        f.writeframes(b''.join(frames))
    print(f"Wrote {OUT} ({OUT.stat().st_size} bytes, {t:.2f}s)")


if __name__ == "__main__":
    main()
