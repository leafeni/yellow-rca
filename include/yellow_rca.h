#pragma once
#include <cstdint>
#include <string>
#include <vector>

// pridaj tento header do repo: include/yellow_rca_export.h
// a v CMake pri buildu knižnice definuj YRCA_BUILD
#include "yellow_rca_export.h"

namespace yrca {

struct YRCA_API PalParams {
    double fsc = 4433618.75;          // Hz (PAL subcarrier)
    double fs  = 4.0 * 4433618.75;    // Hz (4x subcarrier sampling)
    int    total_lines = 625;         // PAL-B/G
    double line_us = 64.0;            // microseconds per line
    double active_us = 52.0;          // active video duration
    double sync_us = 4.7;             // H-sync pulse width
    double back_porch_us = 5.8;       // back porch (incl. burst window)
    // front porch = 64 - sync - back_porch - active
    double black_level = 0.300;       // relative to white=1.0, sync=0.0
    double white_level = 1.000;
    double sync_level  = 0.000;
    double burst_amplitude = 0.30;    // relative chroma amplitude
    int    burst_cycles = 10;
    double fps = 25.0;                // nominal frame rate
};

struct YRCA_API FrameRGB {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgb; // size = width * height * 3
};

// interné; neexportujeme implementáciu WAV writeru
class /* YRCA_LOCAL */ WavWriter; // fwd

class YRCA_API PalEncoder {
public:
    explicit PalEncoder(const PalParams& p);
    const PalParams& params() const { return P; }

    // Encode 'seconds' of video as repeating the given frame at 'fps' into a mono 16-bit WAV file.
    void encode_frame_to_wav(const FrameRGB& frame, const std::string& wav_path, double seconds, double fps = 25.0);

private:
    PalParams P;

    // Core line builder.
    void build_line(std::vector<float>& out, int line_idx,
                    const FrameRGB* frame, int field, int field_line,
                    double t0);

    // Map RGB to YUV (PAL scaling), inputs 0..1, outputs: Y in 0..1, U,V ~ -0.5..0.5
    inline void rgb_to_yuv(float r, float g, float b, float& Y, float& U, float& V) const;

    // Utility: clamp
    inline static float clamp(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

    // Convert normalized 0..1 with sync at 0, white at 1 → 16-bit PCM signed
    static void float_to_pcm16(const std::vector<float>& in, std::vector<int16_t>& out);
};

// Helpers for examples
YRCA_API FrameRGB make_color_bars_720x576();

} // namespace yrca
