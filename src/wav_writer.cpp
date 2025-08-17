#include "wav_writer.h"
#include <cstring>

namespace yrca {

static void write_le32(std::FILE* f, uint32_t v){ std::fwrite(&v,1,4,f); }
static void write_le16(std::FILE* f, uint16_t v){ std::fwrite(&v,1,2,f); }

WavWriter::WavWriter(const std::string& path, uint32_t sample_rate)
: sample_rate_(sample_rate)
{
    f_ = std::fopen(path.c_str(), "wb");
    if(f_) write_header();
}

WavWriter::~WavWriter(){
    if(f_){
        finalize();
        std::fclose(f_);
    }
}

void WavWriter::write(const int16_t* samples, size_t count){
    if(!f_) return;
    data_bytes_ += (uint32_t)(count * sizeof(int16_t));
    std::fwrite(samples, sizeof(int16_t), count, f_);
}

void WavWriter::write_header(){
    // RIFF header with placeholder sizes
    std::fwrite("RIFF",1,4,f_);
    write_le32(f_, 0); // filesize-8 (placeholder)
    std::fwrite("WAVE",1,4,f_);

    // fmt chunk
    std::fwrite("fmt ",1,4,f_);
    write_le32(f_, 16); // PCM
    write_le16(f_, 1);  // PCM format
    write_le16(f_, 1);  // mono
    write_le32(f_, sample_rate_);
    write_le32(f_, sample_rate_ * 2); // byte rate (mono 16-bit)
    write_le16(f_, 2);  // block align
    write_le16(f_, 16); // bits per sample

    // data chunk
    std::fwrite("data",1,4,f_);
    write_le32(f_, 0); // placeholder
}

void WavWriter::finalize(){
    long file_end = std::ftell(f_);
    std::fseek(f_, 4, SEEK_SET);
    uint32_t riff_size = (uint32_t)(file_end - 8);
    write_le32(f_, riff_size);
    std::fseek(f_, 40, SEEK_SET);
    write_le32(f_, data_bytes_);
    std::fseek(f_, file_end, SEEK_SET);
}

} // namespace yrca
