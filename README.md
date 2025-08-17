# yellow-rca — Digital PAL (CVBS) generator

A small C++ library that **encodes a PAL-B/G composite video signal** (CVBS) into a WAV file at **Fs = 4 × f<sub>SC</sub> = 17,734,475 Hz**.
It draws an RGB frame (e.g., color bars) into active video, inserts proper line sync, back/front porch, **color burst**, and performs **PAL line alternation** of V.
This is an **offline encoder** for experimentation, analysis, or SDR playback — not a soundcard real-time tool.

> ⚠️ File sizes are big. At 17.734475 MHz, 1 second ≈ 35.5 million 16‑bit samples ≈ ~67.8 MB mono WAV.

## Features (v1.0)

- PAL line timing (64 µs per line; active ≈ 52 µs).
- Horizontal sync pulses and blanking (front/back porch).
- Color burst (~10 cycles at ±135°; line-alternating).
- Y'CbCr conversion and quadrature chroma modulation (U, V with V inverted on alternate lines).
- Generates **WAV (16‑bit PCM)** with sample rate **17,734,475 Hz**.
- Example: **SMPTE-like color bars** frame to `out_pal.wav`.

## Limitations

- Vertical sync interval is simplified but present (equalizing/serration timing is approximated).
- No anti‑alias / pre‑emphasis filters, no notch filters — it's a clean digital model.
- Interlace is approximated (fields share the same active image; half-line offset is simplified).
- Strict compliance & fine voltage scaling may vary against professional gear.
- Meant for **offline generation** and laboratory testing. For RF output, upconvert or play via SDR/DAC.

## Build

Requirements: CMake ≥ 3.16, a C++17 compiler.

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
```

This builds:
- `libyellow_rca.a` / `yellow_rca.lib`
- Example app `yrca_color_bars`

Run example:
```bash
./examples/yrca_color_bars out_pal.wav 0.2
```

Generates ~0.2 s PAL composite WAV with color bars.

## API quick look

```cpp
#include <yellow_rca.h>
using namespace yrca;

PalParams p; // defaults (Fs=17.734475 MHz, PAL-B/G timing)
PalEncoder enc(p);

FrameRGB frame = make_color_bars_720x576(); // helper in examples
enc.encode_frame_to_wav(frame, "out_pal.wav", /*seconds=*/0.2, /*fps=*/25.0);
```

## Notes

- Amplitude mapping (IRE-like) is modeled to 16‑bit PCM. Sync ≈ 0, blank ≈ 0.3, white ≈ 1.0 of a normalized 1.0, then scaled to PCM range.
- Burst is ~0.3 of full-scale chroma. U=0.492×(B−Y), V=0.877×(R−Y).
- Subcarrier: f<sub>SC</sub> = 4.433 618 75 MHz, sample rate: 4×f<sub>SC</sub>.
