#pragma once
struct SDL_Window;

namespace galious {
struct SafeInsets { double left, top, right, bottom; };
SafeInsets ios_safe_insets(SDL_Window* window);
unsigned ios_lifecycle(bool& active);
void ios_prefer_landscape(SDL_Window* window);
}
