#include "rom_import.hpp"
#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: galious_extract_media INPUT.nes OUTPUT_DIRECTORY\n";
        return 2;
    }
    try {
        galious::rom::import_media(argv[2], argv[1]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
