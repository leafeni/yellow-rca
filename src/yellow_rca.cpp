\
#include <cmath>
#include <vector>
#include <string>
#include <cstring>
#include <stdexcept>
#include "wav_writer.h"
#include "../include/yellow_rca.h"

namespace yrca {

PalEncoder::PalEncoder(const PalParams& p) : P(p) {}

void PalEncoder::rgb_to_yuv(float r, float g, float b, float& Y, float& U, float& V) const {
    // ITU-R BT.601 luma, with PAL U/V scaling
    Y = 0.299f * r + 0.587f * g + 0.114f * b;
    // U = 0.492*(B - Y), V = 0.877*(R - Y)
    U = 0.492f * (b - Y);
    V = 0.877f * (r - Y);
}

void PalEncoder::float_to_pcm16(const std::vector<float>& in, std::vector<int16_t>& out){
    out.resize(in.size());
    for(size_t i=0;i<in.size();++i){
        float x = in[i];
        if(x < -1.0f) x = -1.0f;
        if(x >  1.0f) x =  1.0f;
        // map normalized video level 0..1 to -32768..32767, with some headroom
        int v = (int)std::lrintf((x * 2.0f - 1.0f) * 30000.0f);
        if(v < -32768) v = -32768;
        if(v >  32767) v =  32767;
        out[i] = (int16_t)v;
    }
}

void PalEncoder::build_line(std::vector<float>& out, int line_idx,
                    const FrameRGB* frame, int field, int field_line,
                    double t0)
{
    // Derived timings
    double fs = P.fs;
    double line_s = P.line_us * 1e-6;
    int samples_per_line = (int)std::llround(fs * line_s);
    double sync_s = P.sync_us * 1e-6;
    double back_s = P.back_porch_us * 1e-6;
    double active_s = P.active_us * 1e-6;
    double front_s = line_s - sync_s - back_s - active_s;
    if(front_s < 0) front_s = 0.0;

    int n_sync   = (int)std::llround(fs * sync_s);
    int n_back   = (int)std::llround(fs * back_s);
    int n_active = (int)std::llround(fs * active_s);
    int n_front  = samples_per_line - n_sync - n_back - n_active;

    // PAL line alternation: invert V on alternate lines
    int alt = ((line_idx % 2) == 0) ? +1 : -1;

    // Vertical sync region (simplified): for lines around top/bottom, extend sync (serrations)
    bool vsync_zone = (line_idx < 5) || (line_idx > (P.total_lines-6));
    int n_sync_eff = n_sync;
    if(vsync_zone){
        // make sync a bit wider in vsync zone to emulate serrations
        n_sync_eff = std::min(samples_per_line, n_sync + (int)std::llround(0.5e-6 * fs));
    }

    out.resize(samples_per_line);
    int idx = 0;

    auto put_level = [&](float level, int count){
        for(int i=0;i<count && idx<(int)out.size();++i) out[idx++] = level;
    };

    // 1) Sync tip
    put_level((float)P.sync_level, n_sync_eff);

    // 2) Back porch (blanking at black level) + color burst window
    int burst_len = (int)std::llround(P.burst_cycles * (fs / P.fsc)); // cycles * samples_per_cycle
    int burst_start = (int)std::llround( (0.8e-6) * fs ); // ~0.8 µs after sync end inside back porch
    for(int i=0;i<n_back && idx<(int)out.size();++i){
        float v = (float)P.black_level;
        // color burst centered in back porch
        int bp_sample = i;
        if(bp_sample >= burst_start && bp_sample < burst_start + burst_len){
            int k = bp_sample - burst_start;
            double t = (t0 + (n_sync_eff + i) ) / fs;
            // PAL burst phase ±135°
            double phi = 2.0*M_PI*P.fsc*t + ((alt>0) ? (3.0*M_PI/4.0) : (-3.0*M_PI/4.0));
            v += (float)(P.burst_amplitude * std::sin(phi));
        }
        out[idx++] = v;
    }

    // 3) Active video
    if(frame && frame->width>0 && frame->height>0){
        // Map this line to a frame scanline (with simple interlace approximation)
        int h = frame->height;
        int active_lines = (int)std::floor((P.total_lines * (P.active_us / P.line_us)));
        // Simple mapping: scale image height to active_lines region
        // We'll map field_line (0-based inside field) to image y
        // For now, keep progressive mapping
        double y_ratio = (double)frame->height / (double)active_lines;
        int img_y = (int)std::floor(field_line * y_ratio);
        if(img_y < 0) img_y = 0;
        if(img_y >= h) img_y = h-1;

        int w = frame->width;
        for(int i=0;i<n_active && idx<(int)out.size();++i){
            double t = (t0 + (n_sync_eff + n_back + i)) / fs;
            // Which pixel?
            int x = (int)std::floor( (double)i * w / (double)n_active );
            if(x < 0) x = 0; if(x >= w) x = w-1;
            const uint8_t* p = &frame->rgb[(img_y*w + x)*3];
            float r = p[0] / 255.0f;
            float g = p[1] / 255.0f;
            float b = p[2] / 255.0f;
            float Y, U, V;
            rgb_to_yuv(r,g,b,Y,U,V);

            // Composite: blanking base + luma + chroma
            float base = (float)P.black_level;
            // Luma span black->white maps to (white-black)
            float y_span = (float)(P.white_level - P.black_level);
            float luma = base + y_span * yrca::PalEncoder::clamp(Y, 0.0f, 1.0f);

            // Chrominance: U*sin + (V*cos) with PAL line alternation on V
            double phi = 2.0*M_PI*P.fsc*t;
            float chroma = (float)(U * std::sin(phi) + (alt*V) * std::cos(phi));
            float v = luma + (float)(P.burst_amplitude) * chroma;

            // clamp composite to safe range around sync..white (add soft clip)
            v = clamp(v, (float)P.sync_level - 0.05f, (float)P.white_level + 0.05f);
            out[idx++] = v;
        }
    }else{
        // No frame: just blanking
        put_level((float)P.black_level, n_active);
    }

    // 4) Front porch
    put_level((float)P.black_level, n_front);

    // If we under-ran due to rounding, pad
    while(idx < (int)out.size()) out[idx++] = (float)P.black_level;
}

void PalEncoder::encode_frame_to_wav(const FrameRGB& frame, const std::string& wav_path, double seconds, double fps){
    if(seconds <= 0) throw std::runtime_error("seconds must be > 0");
    if(fps <= 0) fps = P.fps;

    uint32_t sample_rate = (uint32_t)std::llround(P.fs);
    WavWriter ww(wav_path, sample_rate);
    if(!ww.ok()) throw std::runtime_error("Failed to open WAV for writing");

    double fs = P.fs;
    double line_s = P.line_us * 1e-6;
    int samples_per_line = (int)std::llround(fs * line_s);

    int total_samples = (int)std::llround(seconds * fs);
    int lines_per_field = P.total_lines / 2;
    int lines_written = 0;
    int64_t total_written = 0;
    int frame_lines_active = (int)std::floor(P.total_lines * (P.active_us / P.line_us));

    std::vector<float> linebuf;
    std::vector<int16_t> pcm;

    int field = 0;
    int field_line = 0;
    int line_idx = 0;
    double t0 = 0.0;

    while(total_written < total_samples){
        build_line(linebuf, line_idx, &frame, field, field_line, t0);
        float_to_pcm16(linebuf, pcm);
        ww.write(pcm.data(), pcm.size());
        total_written += (int)pcm.size();
        t0 += linebuf.size(); // in samples

        // advance line counters
        line_idx++;
        field_line++;
        if(field_line >= frame_lines_active) field_line = 0;
        if(line_idx >= P.total_lines){
            line_idx = 0;
            field ^= 1;
        }
    }
}

// ===== Helpers =====

static void put_bar(std::vector<uint8_t>& rgb, int w, int h, int x0, int x1, uint8_t R, uint8_t G, uint8_t B){
    if(x0<0) x0=0; if(x1>w) x1=w;
    for(int y=0;y<h;++y){
        for(int x=x0;x<x1;++x){
            int i = (y*w + x)*3;
            rgb[i+0]=R; rgb[i+1]=G; rgb[i+2]=B;
        }
    }
}

FrameRGB make_color_bars_720x576(){
    FrameRGB f; f.width=720; f.height=576; f.rgb.resize(f.width*f.height*3);
    int w = f.width, h = f.height;
    // SMPTE-like 75% bars (approx): White, Yellow, Cyan, Green, Magenta, Red, Blue
    int seg = w/7;
    put_bar(f.rgb,w,h, 0*seg,1*seg, 191,191,191); // Grey (approx white 75%)
    put_bar(f.rgb,w,h, 1*seg,2*seg, 191,191, 16); // Yellow-ish
    put_bar(f.rgb,w,h, 2*seg,3*seg,  16,191,191); // Cyan-ish
    put_bar(f.rgb,w,h, 3*seg,4*seg,  16,191, 16); // Green-ish
    put_bar(f.rgb,w,h, 4*seg,5*seg, 191, 16,191); // Magenta-ish
    put_bar(f.rgb,w,h, 5*seg,6*seg, 191, 16, 16); // Red-ish
    put_bar(f.rgb,w,h, 6*seg,7*seg,  16, 16,191); // Blue-ish
    return f;
}

} // namespace yrca
