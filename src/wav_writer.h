#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

namespace yrca {

class WavWriter {
public:
    WavWriter(const std::string& path, uint32_t sample_rate);
    ~WavWriter();

    bool ok() const { return f_ != nullptr; }

    // Write mono 16-bit PCM samples
    void write(const int16_t* samples, size_t count);

private:
    void write_header();
    void finalize();

    std::FILE* f_ = nullptr;
    uint32_t sample_rate_ = 0;
    uint32_t data_bytes_ = 0;
};

} // namespace yrca
