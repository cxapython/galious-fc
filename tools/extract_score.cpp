#include "rom_sound.hpp"
#include <cstdio>
#include <exception>
int main(int argc,char* argv[]) {
    if(argc!=3){std::fputs("usage: galious_extract_score ROM /path/to/local-assets\n",stderr);return 2;}
    try {galious::rom::export_sound(argv[1],argv[2]);}
    catch(const std::exception& e){std::fprintf(stderr,"extract_score: %s\n",e.what());return 1;}
}
