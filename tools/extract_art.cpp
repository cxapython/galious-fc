#include "rom_assets.hpp"
#include <cstdio>
#include <exception>
int main(int argc,char* argv[]) {
    if(argc!=3) {std::fputs("usage: galious_extract_art ROM /path/to/local-assets\n",stderr);return 2;}
    try {galious::rom::export_art(argv[1],argv[2]);}
    catch(const std::exception& err) {std::fprintf(stderr,"extract_art: %s\n",err.what());return 1;}
}
