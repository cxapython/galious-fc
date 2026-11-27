#pragma once
#include <string>
struct SDL_Window;

namespace galious {
struct SafeInsets { double left, top, right, bottom; };
SafeInsets ios_safe_insets(SDL_Window* window);
unsigned ios_lifecycle(bool& active);
void ios_prefer_landscape(SDL_Window* window);
using RomSelection=std::string(*)(void*,const char*);
void ios_add_import(SDL_Window*,void*,RomSelection);
void ios_remove_import(SDL_Window*);
void ios_show_import(SDL_Window*,bool visible);
bool ios_import_modal(SDL_Window*);
}
