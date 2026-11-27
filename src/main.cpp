#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <memory>

namespace {
int report_error(const char* operation) {
    std::fprintf(stderr, "%s: %s\n", operation, SDL_GetError());
    return 1;
}

int run_window(bool probe) {
    const std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Galious FC - M0", SDL_WINDOWPOS_CENTERED,
                         SDL_WINDOWPOS_CENTERED, 640, 480,
                         SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI),
        SDL_DestroyWindow);
    if (!window) {
        return report_error("SDL_CreateWindow");
    }

    // The window has no game content; paint it once and after expose/resize.
    const std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(), -1, 0), SDL_DestroyRenderer);
    if (!renderer) {
        return report_error("SDL_CreateRenderer");
    }
    auto paint = [&] {
        if (SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255) != 0 ||
            SDL_RenderClear(renderer.get()) != 0) {
            return false;
        }
        SDL_RenderPresent(renderer.get());
        return true;
    };
    if (!paint()) {
        return report_error("draw empty window");
    }

    if (probe) {
        int width, height, pixels_w, pixels_h;
        SDL_GetWindowSize(window.get(), &width, &height);
        if (SDL_GetRendererOutputSize(renderer.get(), &pixels_w, &pixels_h) != 0) {
            return report_error("SDL_GetRendererOutputSize");
        }
        std::fprintf(stderr, "window=%dx%d drawable=%dx%d video=%s shown=%d\n",
                     width, height, pixels_w, pixels_h, SDL_GetCurrentVideoDriver(),
                     (SDL_GetWindowFlags(window.get()) & SDL_WINDOW_SHOWN) != 0);
    }

    SDL_Event event;
    while (SDL_WaitEvent(&event) != 0) {
        if (event.type == SDL_QUIT ||
            (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE) ||
            (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
            return 0;
        }
        if (event.type == SDL_WINDOWEVENT &&
            (event.window.event == SDL_WINDOWEVENT_EXPOSED ||
             event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) && !paint()) {
            return report_error("redraw empty window");
        }
    }
    return report_error("SDL_WaitEvent");
}
}  // namespace

int main(int argc, char* argv[]) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        return report_error("SDL_Init");
    }
    const bool probe = argc == 2 && std::strcmp(argv[1], "--window-probe") == 0;
    const int result = run_window(probe);
    SDL_Quit();
    return result;
}
