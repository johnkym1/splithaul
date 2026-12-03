// Read-only input adapter for the MIT SII decoder. Always requires a separate
// output path; Unicode filenames work without changing the vendor library.
#include "vendor/sii-decrypt/src/core/sii_decryptor.h"
#include <filesystem>
#include <fstream>
#include <iostream>
int wmain(int argc,wchar_t** argv) {
    try {
        if(argc!=3)throw std::runtime_error("Two paths required");
        const std::filesystem::path input=argv[1],output=argv[2];
        if(std::filesystem::exists(output))throw std::runtime_error("Output must be a new file");
        std::ifstream in(input,std::ios::binary|std::ios::ate);
        const auto length=in.tellg();if(length<8||length>128*1024*1024)throw std::runtime_error("Invalid input size");
        std::vector<uint8_t> data(static_cast<size_t>(length));in.seekg(0);if(!in.read(reinterpret_cast<char*>(data.data()),length))throw std::runtime_error("Read failed");
        if(data.size()>=56&&memcmp(data.data(),"ScsC",4)==0){uint32_t size=0;memcpy(&size,data.data()+52,4);if(size>128*1024*1024)throw std::runtime_error("Decoded file too large");}
        SIIDecryptor decoder;size_t size=0;std::vector<uint8_t> helper;
        decoder.DecryptAndDecodeMemory(data.data(),data.size(),nullptr,&size,&helper);
        if(!size||size>128*1024*1024)throw std::runtime_error("Unsupported save format");
        std::vector<uint8_t> decoded(size);
        const auto result=decoder.DecryptAndDecodeMemory(data.data(),data.size(),decoded.data(),&size,&helper);
        if(result<0||size<8||memcmp(decoded.data(),"SiiNunit",8))throw std::runtime_error("Could not decode save");
        std::ofstream out(output,std::ios::binary);out.write(reinterpret_cast<char*>(decoded.data()),size);if(!out)throw std::runtime_error("Write failed");
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
