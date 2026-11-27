#define SDL_MAIN_HANDLED
#include <SDL.h>

#include "art.hpp"
#include "game.hpp"
#include "save.hpp"
#include "sound.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace galious;

template <typename T, void(*Delete)(T*)>
using Handle = std::unique_ptr<T, decltype(Delete)>;
using Controller = Handle<SDL_GameController, SDL_GameControllerClose>;

int report_error(const char* operation) {
    std::fprintf(stderr, "%s: %s\n", operation, SDL_GetError());
    return 1;
}

uint8_t keyboard_button(SDL_Scancode key) {
    switch (key) {
        case SDL_SCANCODE_A: case SDL_SCANCODE_LEFT: return Left;
        case SDL_SCANCODE_D: case SDL_SCANCODE_RIGHT: return Right;
        case SDL_SCANCODE_UP: case SDL_SCANCODE_W: return Up;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: return Down;
        case SDL_SCANCODE_C: return Shoot;
        case SDL_SCANCODE_Z: case SDL_SCANCODE_SPACE: return Jump;
        case SDL_SCANCODE_X: return Attack;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return Start;
        default: return 0;
    }
}

uint8_t controller_button(Uint8 button) {
    switch (button) {
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return Left;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return Right;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return Up;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return Down;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Shoot;
        case SDL_CONTROLLER_BUTTON_A: return Jump;
        case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_X: return Attack;
        case SDL_CONTROLLER_BUTTON_START: return Start;
        default: return 0;
    }
}

class Input {
public:
    void connect() {
        if (controller_) return;
        for (int i = 0; i < SDL_NumJoysticks(); ++i) {
            if (SDL_IsGameController(i)) controller_.reset(SDL_GameControllerOpen(i));
            if (controller_) break;
        }
    }

    void event(const SDL_Event& e) {
        switch (e.type) {
            case SDL_KEYDOWN:
            case SDL_KEYUP: {
                const auto code = e.key.keysym.scancode;
                const auto bit = keyboard_button(code);
                if (!bit) break;
                if (e.type == SDL_KEYDOWN && !e.key.repeat && !(keyboard_ & bit)) key_pending_ |= bit;
                keys_[code] = e.type == SDL_KEYDOWN ? bit : 0;
                keyboard_ = 0;
                for (auto key : keys_) keyboard_ |= key;
                break;
            }
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    keys_.fill(0);
                    keyboard_ = key_pending_ = pad_pending_ = 0;
                    focused_ = false;
                } else if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                    focused_ = true;
                }
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!controller_) controller_.reset(SDL_GameControllerOpen(e.cdevice.which));
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (controller_ && instance() == e.cdevice.which) {
                    controller_.reset();
                    pad_pending_ = 0;
                    connect();
                }
                break;
            case SDL_CONTROLLERBUTTONDOWN:
                if (focused_ && controller_ && instance() == e.cbutton.which)
                    pad_pending_ |= controller_button(e.cbutton.button);
                break;
        }
    }

    uint8_t next() {
        uint8_t bits = keyboard_ | key_pending_ | pad_pending_;
        key_pending_ = pad_pending_ = 0;
        if (!focused_ || !controller_) return bits;
        constexpr std::array buttons{SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
                                     SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B,
                                     SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_START,
                                     SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
                                     SDL_CONTROLLER_BUTTON_RIGHTSHOULDER};
        for (const auto button : buttons)
            if (SDL_GameControllerGetButton(controller_.get(), button)) bits |= controller_button(button);
        const int x = SDL_GameControllerGetAxis(controller_.get(), SDL_CONTROLLER_AXIS_LEFTX);
        if (x < -11000) bits |= Left;
        if (x > 11000) bits |= Right;
        return bits;
    }

    void clear() {keys_.fill(0);keyboard_=key_pending_=pad_pending_=0;}
    void connect_virtual_for_test(int index) { controller_.reset(SDL_GameControllerOpen(index)); }
    void focus_for_test() { focused_ = true; }

private:
    SDL_JoystickID instance() const { return SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller_.get())); }
    Controller controller_{nullptr, SDL_GameControllerClose};
    std::array<uint8_t, SDL_NUM_SCANCODES> keys_{};
    uint8_t keyboard_ = 0, key_pending_ = 0, pad_pending_ = 0;
    bool focused_ = true;
};

class Display {
public:
    Display(SDL_Window* window) :
        renderer(SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC), SDL_DestroyRenderer),
        texture(nullptr, SDL_DestroyTexture) {
        if (!renderer) renderer.reset(SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE));
        if (!renderer) return;
        texture.reset(SDL_CreateTexture(renderer.get(), SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                        width, height));
        if (texture && SDL_SetTextureScaleMode(texture.get(), SDL_ScaleModeNearest) != 0) texture.reset();
    }

    bool frame(const Canvas& canvas, const char* capture = nullptr) {
        int w = 0, h = 0;
        if (SDL_GetRendererOutputSize(renderer.get(), &w, &h) != 0) return false;
        SDL_Rect whole{0, 0, w, h};
        SDL_RenderSetViewport(renderer.get(), &whole);
        const auto v = integer_viewport(w, h);
        const SDL_Rect dest{v.x,v.y,v.w,v.h};
        if (SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255) != 0 || SDL_RenderClear(renderer.get()) != 0)
            return false;
        if (v.scale && (SDL_UpdateTexture(texture.get(), nullptr, canvas.data(), width * 4) != 0 ||
                        SDL_RenderCopy(renderer.get(), texture.get(), nullptr, &dest) != 0)) return false;
        if (capture && !inspect(canvas,w,h,v,capture)) return false;
        SDL_RenderPresent(renderer.get());
        return true;
    }

    Handle<SDL_Renderer, SDL_DestroyRenderer> renderer;
    Handle<SDL_Texture, SDL_DestroyTexture> texture;

private:
    bool inspect(const Canvas& canvas, int w, int h, Viewport v, const char* path) {
        if (v.scale < 1) return SDL_SetError("Drawable too small for proof"), false;
        std::vector<uint32_t> actual(static_cast<size_t>(w)*h);
        if (SDL_RenderReadPixels(renderer.get(), nullptr, SDL_PIXELFORMAT_ARGB8888, actual.data(), w * 4) != 0)
            return false;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const bool visible = x >= v.x && x < v.x+v.w && y >= v.y && y < v.y+v.h;
                const uint32_t expected = visible ? canvas[((y-v.y)/v.scale)*width + (x-v.x)/v.scale] : 0;
                if (((actual[static_cast<size_t>(y)*w+x] ^ expected) & 0x00ffffffu) != 0) {
                    SDL_SetError("Pixel mismatch at (%d,%d)",x,y);
                    return false;
                }
            }
        }
        Handle<SDL_Surface,SDL_FreeSurface> surface(SDL_CreateRGBSurfaceWithFormatFrom(
            actual.data(),w,h,32,w*4,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
        if (!surface || SDL_SaveBMP(surface.get(),path) != 0) return false;
        std::fprintf(stderr,"%s: drawable=%dx%d viewport=%d,%d %dx%d scale=%d; all RGB pixels exact\n",
                     path,w,h,v.x,v.y,v.w,v.h,v.scale);
        return true;
    }
};

bool key_event(SDL_Event& e, SDL_Scancode code) {
    return e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == code;
}

void settle_window() {
    for (int i = 0; i < 20; ++i) {
        SDL_PumpEvents();
        SDL_Delay(20);
    }
}

State demo_scene() {
    State s;
    step(s, Start);
    for (int i=0; i<30; ++i) step(s, 0);
    step(s, Start);
    for (int i=0; i<17; ++i) step(s, 0);
    step(s, Right);
    step(s, Jump);
    for (int i=0; i<15; ++i) step(s, 0);
    step(s, Jump | Attack);
    for (int i=0; i<4; ++i) step(s, 0);
    return s;
}

int proof(SDL_Window* window, Display& display, bool one, const std::string& directory) {
    SDL_RaiseWindow(window);
    settle_window();
    Canvas canvas;
    draw_pixel_probe(canvas);
    const std::string first = directory + (one ? "/1x.bmp" : "/retina.bmp");
    int win_w = 0, win_h = 0, pixels_w = 0, pixels_h = 0;
    SDL_GetWindowSize(window, &win_w, &win_h);
    if (SDL_GetRendererOutputSize(display.renderer.get(), &pixels_w, &pixels_h) != 0)
        return report_error("drawable size");
    std::fprintf(stderr, "window=%dx%d backend=%s\n", win_w, win_h, SDL_GetCurrentVideoDriver());
    if ((one && integer_viewport(pixels_w,pixels_h).scale != 1) ||
        (!one && (pixels_w <= win_w || pixels_h <= win_h))) {
        return SDL_SetError("Expected %s drawable",one ? "1x" : "HiDPI"), report_error("proof mode");
    }
    if (!display.frame(canvas,first.c_str())) return report_error("windowed proof");
    if (one) return 0;
    State title;
    draw(canvas,title);
    if (!display.frame(canvas,(directory+"/title.bmp").c_str())) return report_error("title proof");
    draw(canvas,demo_scene());
    if (!display.frame(canvas,(directory+"/castle.bmp").c_str())) return report_error("castle proof");
    if (SDL_SetWindowFullscreen(window,SDL_WINDOW_FULLSCREEN_DESKTOP) != 0) return report_error("fullscreen");
    settle_window();
    if ((SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP) != SDL_WINDOW_FULLSCREEN_DESKTOP) {
        return SDL_SetError("fullscreen flag not set"), report_error("fullscreen");
    }
    draw_pixel_probe(canvas);
    if (!display.frame(canvas,(directory+"/fullscreen.bmp").c_str())) return report_error("fullscreen proof");
    if (SDL_SetWindowFullscreen(window,0) != 0) return report_error("leave fullscreen");
    settle_window();
    int restored_w = 0, restored_h = 0;
    SDL_GetWindowSize(window,&restored_w,&restored_h);
    if (restored_w != win_w || restored_h != win_h)
        return SDL_SetError("Window size did not restore"), report_error("leave fullscreen");
    return 0;
}

int frontend_check() {
    Input input;
    auto pump = [&] {
        SDL_Event e;
        while (SDL_PollEvent(&e)) input.event(e);
        input.focus_for_test();
    };
    auto push_key = [](Uint32 type, SDL_Scancode code) {
        SDL_Event e{};
        e.type = type; e.key.type = type; e.key.keysym.scancode = code;
        return SDL_PushEvent(&e) == 1;
    };
    State s;
    const int virtual_id = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
                                                    SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    if (virtual_id < 0) return report_error("attach virtual controller");
    Handle<SDL_Joystick,SDL_JoystickClose> joy(SDL_JoystickOpen(virtual_id),SDL_JoystickClose);
    if (!joy) return report_error("open virtual controller");
    input.connect_virtual_for_test(virtual_id);
    pump();
    if (!push_key(SDL_KEYDOWN, SDL_SCANCODE_RETURN) || !push_key(SDL_KEYUP, SDL_SCANCODE_RETURN))
        return report_error("push keyboard events");
    pump();
    step(s,input.next());
    if (s.mode != Mode::Entering) return SDL_SetError("keyboard did not start"), report_error("input proof");
    for (int i=0; i<30; ++i) step(s,input.next());
    auto button = [&](SDL_GameControllerButton b, Uint8 pressed) {
        if (SDL_JoystickSetVirtualButton(joy.get(),b,pressed) != 0) return false;
        SDL_JoystickUpdate(); pump(); step(s,input.next());
        return true;
    };
    if (!button(SDL_CONTROLLER_BUTTON_START,1) || !button(SDL_CONTROLLER_BUTTON_START,0) ||
        s.mode != Mode::SelectOpening)
        return SDL_SetError("virtual Start not received (mode=%d)",static_cast<int>(s.mode)), report_error("input proof");
    for (int i=0; i<17; ++i) step(s,input.next());
    if (!button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT,1) || !button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT,0) ||
        !button(SDL_CONTROLLER_BUTTON_A,1) || !button(SDL_CONTROLLER_BUTTON_A,0)) return report_error("controller select");
    for (int i=0; i<15; ++i) step(s,input.next());
    if (s.hero != Hero::Aphrodite || s.mode != Mode::Castle)
        return SDL_SetError("virtual pad did not switch hero"), report_error("input proof");
    if (SDL_JoystickSetVirtualAxis(joy.get(),SDL_CONTROLLER_AXIS_LEFTX,25000) != 0) return report_error("controller axis");
    SDL_JoystickUpdate(); pump();
    step(s,input.next());
    if (s.x != (spawn_x+1)*unit) return SDL_SetError("virtual axis did not move"), report_error("input proof");
    SDL_JoystickSetVirtualAxis(joy.get(),SDL_CONTROLLER_AXIS_LEFTX,0);
    if (SDL_JoystickSetVirtualButton(joy.get(),SDL_CONTROLLER_BUTTON_DPAD_DOWN,1)!=0 ||
        SDL_JoystickSetVirtualButton(joy.get(),SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,1)!=0)
        return report_error("virtual door/arrow buttons");
    SDL_JoystickUpdate();pump();
    if((input.next()&(Down|Shoot))!=(Down|Shoot))
        return SDL_SetError("Down/RB inputs not mapped"),report_error("input proof");
    joy.reset();
    if (SDL_JoystickDetachVirtual(virtual_id) != 0) return report_error("detach virtual controller");
    pump();
    if (input.next() != 0) return SDL_SetError("disconnected pad left input active"), report_error("input proof");
    std::puts("keyboard key taps + SDL virtual controller Start/D-pad/A/RB/axis/hotplug passed");
    return 0;
}

int run(int argc, char* argv[]) {
    const std::string_view option = argc > 1 ? argv[1] : "";
    const bool one = option == "--proof-1x";
    const bool checking_input = option == "--verify-input";
    const bool proving_display = one || option == "--proof-retina";
    uint32_t flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    if (!one) flags |= SDL_WINDOW_ALLOW_HIGHDPI;
    Handle<SDL_Window, SDL_DestroyWindow> window(SDL_CreateWindow("Galious FC - Five Worlds",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, one ? 321 : 641, one ? 285 : 481, flags),SDL_DestroyWindow);
    if (!window) return report_error("SDL_CreateWindow");
    SDL_SetWindowMinimumSize(window.get(),width,height);
    if (checking_input) return frontend_check();
    Display display(window.get());
    if (!display.texture) return report_error("SDL renderer / canvas");
    if (proving_display) return argc == 3 ? proof(window.get(),display,one,argv[2]) : 2;

    const Uint64 frequency = SDL_GetPerformanceFrequency();
    Input input;
    input.connect();
    State s;
    Canvas canvas;
    Sound sound;
    const auto* home=SDL_getenv("HOME");
    const auto path=home&&*home?std::filesystem::path(home)/"Library/Application Support/local.galiousfc.macos/checkpoint.g3":
        std::filesystem::path{};
    auto stored=path.empty()?std::optional<Checkpoint>{}:read_checkpoint(path);
    if(!stored&&!path.empty()) stored=read_checkpoint(path.parent_path()/"checkpoint.g2");
    auto save=[&] {
        const auto data=checkpoint(s);
        if(path.empty()||!write_checkpoint(path,data)) {announce(s,"SAVE FAILED");return;}
        stored=data;
        announce(s,"SAVED / F6 COPIES PASSWORD");
        sound.play(Event::Save);
    };
    bool editing=false;
    std::string code;
    std::string_view error;
    auto close_editor=[&] {editing=false;SDL_StopTextInput();input.clear();s.previous=0;};
    draw(canvas,s);
    if (!display.frame(canvas)) return report_error("first frame");
    Uint64 last = SDL_GetPerformanceCounter(), accumulator = 0;
    for (;;) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT || (!editing&&key_event(event,SDL_SCANCODE_ESCAPE)) ||
                (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE)) return 0;
            if (key_event(event,SDL_SCANCODE_F11)) {
                const bool fullscreen = SDL_GetWindowFlags(window.get()) & SDL_WINDOW_FULLSCREEN;
                if (SDL_SetWindowFullscreen(window.get(),fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
                    std::fprintf(stderr,"Fullscreen: %s\n",SDL_GetError());
            }
            if(editing) {
                if(key_event(event,SDL_SCANCODE_ESCAPE)) {close_editor();continue;}
                if(key_event(event,SDL_SCANCODE_RETURN)||key_event(event,SDL_SCANCODE_KP_ENTER)) {
                    if(auto data=decode_password(code)) {close_editor();resume(s,*data);s.previous=Start;}
                    else error="INVALID PASSWORD";
                } else if(key_event(event,SDL_SCANCODE_BACKSPACE)&&!code.empty()) code.pop_back();
                else if(key_event(event,SDL_SCANCODE_V)&&(event.key.keysym.mod&(KMOD_GUI|KMOD_CTRL))) {
                    if(char* clip=SDL_GetClipboardText()) {code.assign(clip,std::min<size_t>(std::char_traits<char>::length(clip),password_size));SDL_free(clip);}
                } else if(event.type==SDL_TEXTINPUT) {
                    for(char ch:std::string_view(event.text.text)) if(code.size()<password_size&&
                        ((ch>='0'&&ch<='9')||(ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||ch=='-'))
                        code+=ch>='a'&&ch<='z'?char(ch-'a'+'A'):ch;
                }
                continue;
            }
            if(key_event(event,SDL_SCANCODE_F9)&&(s.mode==Mode::Title||(s.mode==Mode::Dead&&!s.timer))) {
                editing=true;code.clear();error={};input.clear();SDL_StartTextInput();continue;
            }
            if(key_event(event,SDL_SCANCODE_F5)&&(s.mode==Mode::Castle||s.mode==Mode::Ending)) save();
            if(key_event(event,SDL_SCANCODE_F6)&&(s.mode==Mode::Castle||s.mode==Mode::Ending||stored)) {
                const auto value=password(s.mode==Mode::Castle||s.mode==Mode::Ending?checkpoint(s):*stored);
                announce(s,!value.empty()&&SDL_SetClipboardText(value.c_str())==0?"PASSWORD COPIED":"COPY FAILED");
            }
            input.event(event);
        }
        const Uint64 now = SDL_GetPerformanceCounter();
        accumulator += std::min(now-last,frequency/4) * hz;
        last = now;
        while (accumulator >= frequency) {
            if(!editing) {
                const uint8_t b=input.next();
                if((b&Down)&&!(s.previous&Down)&&(s.mode==Mode::Title||(s.mode==Mode::Dead&&!s.timer))) {
                    if(stored) {resume(s,*stored);s.previous=b;}
                    else {announce(s,"NO CHECKPOINT");step(s,b&~(Start|Jump|Attack));}
                } else {
                    step(s,b);
                    if(s.event==Event::Save) save(); else sound.play(s.event);
                }
            }
            accumulator -= frequency;
        }
        draw(canvas,s);
        if(editing)draw_password(canvas,code,error);
        if (!display.frame(canvas)) return report_error("render frame");
        SDL_Delay(1);
    }
}
}  // namespace

int main(int argc, char* argv[]) {
    SDL_SetMainReady();
    if (argc > 1 && std::string_view(argv[1]) == "--verify-audio") {
        if (SDL_Init(0) != 0) return report_error("SDL_Init");
        int code;
        {
            Sound sound;
            code = sound.verify_output() ? 0 : report_error("audio proof");
            if (!code) std::printf("%s: save tone queued and consumed\n",SDL_GetCurrentAudioDriver());
        }
        SDL_Quit();
        return code;
    }
    // Use borderless desktop fullscreen on the current display; don't create a Cocoa Space.
    SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, "0");
    if (argc > 1 && std::string_view(argv[1]) == "--verify-input")
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) return report_error("SDL_Init");
    const int code = run(argc,argv);
    SDL_Quit();
    return code;
}
