#include <iostream>
#include <string>
#include <vector>
#include <yellow_rca.h>

int main(int argc, char** argv){
    using namespace yrca;
    std::string out = "out_pal.wav";
    double seconds = 0.2;

    if(argc >= 2) out = argv[1];
    if(argc >= 3) seconds = std::stod(argv[2]);

    PalParams P;
    PalEncoder enc(P);
    FrameRGB frame = make_color_bars_720x576();
    try{
        enc.encode_frame_to_wav(frame, out, seconds, /*fps*/25.0);
    }catch(const std::exception& e){
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    std::cout << "Wrote " << out << " (" << seconds << " s @ " << (P.fs) << " Hz)" << std::endl;
    return 0;
}
