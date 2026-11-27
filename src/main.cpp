#include "rom_import.hpp"
#ifndef GALIOUS_IOS
#define SDL_MAIN_HANDLED
#endif
#include <SDL.h>
#ifdef GALIOUS_IOS
#include "ios_platform.hpp"
#include "mobile_controls.hpp"
#include <TargetConditionals.h>
#endif

#include "art.hpp"
#include "game.hpp"
#include "save.hpp"
#include "sound.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cmath>
#include <utility>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace galious;

template <typename T, void(*Delete)(T*)>
using Handle = std::unique_ptr<T, decltype(Delete)>;
using Controller = Handle<SDL_GameController, SDL_GameControllerClose>;
using Window = Handle<SDL_Window, SDL_DestroyWindow>;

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

    bool frame(const Canvas& canvas, const char* capture = nullptr
#ifdef GALIOUS_IOS
               , const MobileLayout* mobile = nullptr, uint16_t held = 0, bool overlay = true
#endif
    ) {
        int w = 0, h = 0;
        if (SDL_GetRendererOutputSize(renderer.get(), &w, &h) != 0) return false;
        SDL_Rect whole{0, 0, w, h};
        SDL_RenderSetViewport(renderer.get(), &whole);
        const auto v =
#ifdef GALIOUS_IOS
            mobile ? mobile->canvas :
#endif
            integer_viewport(w, h);
        const SDL_Rect dest{v.x,v.y,v.w,v.h};
        if (SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255) != 0 || SDL_RenderClear(renderer.get()) != 0)
            return false;
        if (v.scale && (SDL_UpdateTexture(texture.get(), nullptr, canvas.data(), width * 4) != 0 ||
                        SDL_RenderCopy(renderer.get(), texture.get(), nullptr, &dest) != 0)) return false;
        if (capture && !inspect(canvas,w,h,v,capture)) return false;
#ifdef GALIOUS_IOS
        if (mobile && overlay) draw_controls(*mobile,held);
#endif
        SDL_RenderPresent(renderer.get());
        return true;
    }

    Handle<SDL_Renderer, SDL_DestroyRenderer> renderer;
    Handle<SDL_Texture, SDL_DestroyTexture> texture;

private:
#ifdef GALIOUS_IOS
    void draw_controls(const MobileLayout& mobile, uint16_t held) {
        auto* r=renderer.get();
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
        for (const auto& button : mobile.buttons) {
            const auto b=button.rect;
            if (b.w<10) continue;
            const int inset=std::max(1,b.w/24);
            const SDL_Rect box{b.x+inset,b.y+inset,b.w-2*inset,b.h-2*inset};
            const bool pressed=held&button.bit;
            SDL_SetRenderDrawColor(r,pressed?46:26,pressed?76:40,pressed?110:58,pressed?232:166);
            SDL_RenderFillRect(r,&box);
            SDL_SetRenderDrawColor(r,126,159,196,pressed?234:146);
            SDL_RenderDrawRect(r,&box);
            SDL_SetRenderDrawColor(r,button.bit==Jump?120:238,button.bit==Attack?163:236,228,237);
            const int len=static_cast<int>(button.label.size());
            const int scale=std::max(1,std::min(b.w/(6*len+6),b.h/13));
            const int x=b.x+(b.w-(6*len-1)*scale)/2, y=b.y+(b.h-7*scale)/2;
            for (int i=0; i<len; ++i) {
                auto glyph=pixel_glyph(button.label[i]);
                if (button.bit==Up) glyph={4,14,21,4,4,4,4};
                if (button.bit==Down) glyph={4,4,4,4,21,14,4};
                for (int row=0; row<7; ++row) for (int col=0; col<5; ++col) {
                    if (glyph[row]&(16>>col)) {
                        const SDL_Rect px{x+(6*i+col)*scale,y+row*scale,scale,scale};
                        SDL_RenderFillRect(r,&px);
                    }
                }
            }
        }
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    }
#endif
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

bool key_event(const SDL_Event& e, SDL_Scancode code) {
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

std::filesystem::path checkpoint_path() {
#ifdef GALIOUS_IOS
    std::unique_ptr<char, decltype(&SDL_free)> dir(SDL_GetPrefPath("","local.galiousfc"),SDL_free);
    return dir ? std::filesystem::path(dir.get())/"checkpoint.g3" : std::filesystem::path{};
#else
    const auto* home=SDL_getenv("HOME");
    return home&&*home ? std::filesystem::path(home)/"Library/Application Support/local.galiousfc.macos/checkpoint.g3"
                       : std::filesystem::path{};
#endif
}

// One presentation frame; simulation/event semantics are shared by UIKit and macOS.
class Session {
public:
    explicit Session(Window window,const std::filesystem::path& source={}) : window_(std::move(window)), display_(window_.get()) {
        input_.connect();
        bool bundled=false;
#ifdef GALIOUS_IOS_BUNDLED_MEDIA
        try {
            std::unique_ptr<char, decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
            if(base) {
                auto media=rom::load_media(std::filesystem::path(base.get())/"BundledMedia");
                if(media.art&&media.sound&&media.map) {
                    apply_media(std::move(media));
                    bundled=true;
                    SDL_Log("Original media source: read-only iOS bundle");
                }
            }
        } catch(const std::exception& e) {SDL_Log("Bundled media: %s",e.what());}
#endif
        if(!bundled) {
            try {apply_media(rom::load_media(path_.parent_path()));}
            catch(const std::exception& e) {SDL_Log("ROM cache: %s",e.what());}
            if(!source.empty()) {
                const auto error=import_rom(source);
                if(!error.empty())SDL_Log("ROM import: %s",error.c_str());
            }
#ifdef GALIOUS_IOS
            ios_add_import(window_.get(),this,[](void* context,const char* file) {
                return static_cast<Session*>(context)->import_rom(file);
            });
#endif
        }
        if (!path_.empty()) {
            stored_=read_checkpoint(path_);
            if (!stored_) stored_=read_checkpoint(path_.parent_path()/"checkpoint.g2");
        }
    }
    ~Session() {
#ifdef GALIOUS_IOS
        ios_remove_import(window_.get());
#endif
    }
    enum class Result { Continue, Quit, Error };

    bool ready() { return display_.texture && paint(); }
    SDL_Window* window() const { return window_.get(); }
    Result frame() {
#ifdef GALIOUS_IOS
        bool active=false;
        const auto generation=ios_lifecycle(active);
        active=active&&!ios_import_modal(window_.get());
        if (generation!=lifecycle_ || active!=active_) {
            lifecycle_=generation; active_=active;
            reset_touch(); input_.clear();
            SDL_FlushEvents(SDL_FINGERDOWN,SDL_FINGERMOTION);
            accumulator_=0;
            last_=SDL_GetPerformanceCounter();
        }
        if (SDL_GetRendererOutputSize(display_.renderer.get(),&pixel_w_,&pixel_h_)==0) update_layout();
#endif
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT ||
                (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE)) return Result::Quit;
#ifndef GALIOUS_IOS
            if (!editing_&&key_event(event,SDL_SCANCODE_ESCAPE)) return Result::Quit;
            if (key_event(event,SDL_SCANCODE_F11)) {
                const bool fullscreen = SDL_GetWindowFlags(window_.get()) & SDL_WINDOW_FULLSCREEN;
                if (SDL_SetWindowFullscreen(window_.get(),fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
                    std::fprintf(stderr,"Fullscreen: %s\n",SDL_GetError());
            }
#endif
            if (editing_) { edit(event); continue; }
            if (!map_&&key_event(event,SDL_SCANCODE_F9)&&can_resume()) {
                editing_=true; code_.clear(); error_={}; input_.clear();
#ifdef GALIOUS_IOS
                reset_touch();
#endif
                SDL_StartTextInput(); continue;
            }
            if (key_event(event,SDL_SCANCODE_F5)&&can_save()) save();
            if (!map_&&key_event(event,SDL_SCANCODE_F6)&&(can_save()||stored_)) {
                const auto value=password(can_save()?checkpoint(state_):*stored_);
                announce(state_,!value.empty()&&SDL_SetClipboardText(value.c_str())==0?"PASSWORD COPIED":"COPY FAILED");
            }
#ifdef GALIOUS_IOS
            if (!active_) continue;
            touch_event(event);
#endif
            input_.event(event);
        }
#ifdef GALIOUS_IOS
        if (!active_) return Result::Continue;
#endif
        const auto now=SDL_GetPerformanceCounter();
        accumulator_ += std::min(now-last_,frequency_/4) * hz;
        last_=now;
        while (accumulator_>=frequency_) {
            if (!editing_) tick();
            accumulator_-=frequency_;
        }
        return paint() ? Result::Continue : Result::Error;
    }

private:
    void apply_media(rom::LocalMedia media) {
        if(media.map) {
            native_=fc::Run{};
            stored_native_=fc::read_save(native_path());
            SDL_Log("Native FC map ready");
        } else if(media.art) SDL_Log("Re-import [f1] to enable the native FC map");
        map_=std::move(media.map);
        art_=std::move(media.art);
        sound_.set_original(std::move(media.sound));
        if(art_) SDL_Log("Original media ready");
    }
    std::string import_rom(const std::filesystem::path& source) {
        try {apply_media(rom::import_media(path_.parent_path(),source));return {};}
        catch(const std::exception& e){return e.what();}
    }
    Mode mode() const {return map_?native_.mode:state_.mode;}
    bool can_resume() const {return mode()==Mode::Title||(mode()==Mode::Dead&&!(map_?native_.timer:state_.timer));}
    bool can_save() const {return map_?fc::can_save(native_):state_.mode==Mode::Castle||state_.mode==Mode::Ending;}
    std::filesystem::path native_path() const {return path_.empty()?path_:path_.parent_path()/"checkpoint.fc1";}
    void save() {
        if(map_) {
            if(!fc::can_save(native_))return;
            const auto data=fc::checkpoint(native_);
            try {
                fc::write_save(native_path(),data);
                stored_native_=data;
                fc::announce(native_,"CHECKPOINT SAVED");
                sound_.play(Event::Save);
            } catch(const std::exception&) {fc::announce(native_,"SAVE FAILED");}
            return;
        }
        const auto data=checkpoint(state_);
        if (path_.empty()||!write_checkpoint(path_,data)) {announce(state_,"SAVE FAILED"); return;}
        stored_=data;
#ifdef GALIOUS_IOS
        announce(state_,"CHECKPOINT SAVED");
#else
        announce(state_,"SAVED / F6 COPIES PASSWORD");
#endif
        sound_.play(Event::Save);
    }
    void close_editor() {
        editing_=false; SDL_StopTextInput(); input_.clear(); state_.previous=0;
    }
    void edit(const SDL_Event& event) {
        if (key_event(event,SDL_SCANCODE_ESCAPE)) {close_editor(); return;}
        if (key_event(event,SDL_SCANCODE_RETURN)||key_event(event,SDL_SCANCODE_KP_ENTER)) {
            if (auto data=decode_password(code_)) {close_editor(); resume(state_,*data); state_.previous=Start;}
            else error_="INVALID PASSWORD";
        } else if (key_event(event,SDL_SCANCODE_BACKSPACE)&&!code_.empty()) code_.pop_back();
        else if (key_event(event,SDL_SCANCODE_V)&&(event.key.keysym.mod&(KMOD_GUI|KMOD_CTRL))) {
            if (char* clip=SDL_GetClipboardText()) {code_.assign(clip,std::min<size_t>(std::char_traits<char>::length(clip),password_size));SDL_free(clip);}
        } else if (event.type==SDL_TEXTINPUT) {
            for(char ch:std::string_view(event.text.text)) if (code_.size()<password_size&&
                ((ch>='0'&&ch<='9')||(ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||ch=='-'))
                code_+=ch>='a'&&ch<='z'?char(ch-'a'+'A'):ch;
        }
    }
    void tick() {
        uint8_t bits=input_.next();
#ifdef GALIOUS_IOS
        const auto mobile=touches_.consume();
        bits|=static_cast<uint8_t>(mobile);
        if ((mobile&mobile_select)&&!(previous_mobile_&mobile_select)) {
            if (can_resume()) bits|=Down;
            else if (can_save()) save();
        }
        previous_mobile_=mobile;
#endif
        if(map_) {
            if((bits&Down)&&!(native_.previous&Down)&&can_resume()) {
                if(stored_native_&&fc::restore(*map_,native_,*stored_native_))sound_.play(Event::Save);
                else fc::announce(native_,"NO NATIVE CHECKPOINT");
                native_.previous=bits;
            } else {
                fc::step(*map_,native_,bits);
                if(native_.event==Event::Save) save(); else sound_.play(native_.event);
            }
            return;
        }
        if ((bits&Down)&&!(state_.previous&Down)&&can_resume()) {
            if (stored_) {resume(state_,*stored_);state_.previous=bits;}
            else {announce(state_,"NO CHECKPOINT");step(state_,bits&~(Start|Jump|Attack));}
        } else {
            step(state_,bits);
            if (state_.event==Event::Save) save(); else sound_.play(state_.event);
        }
    }
    bool paint() {
        if(map_) {
            sound_.scene(*map_,native_);
            draw_fc(canvas_,*map_,native_,art_.get());
        } else {
            sound_.scene(state_);
            draw(canvas_,state_,art_.get(),true);
        }
        sound_.pump();
        if (editing_) draw_password(canvas_,code_,error_);
#ifdef GALIOUS_IOS
        if (SDL_GetRendererOutputSize(display_.renderer.get(),&pixel_w_,&pixel_h_)!=0) return false;
        update_layout();
        ios_show_import(window_.get(),mode()==Mode::Title&&!editing_);
        return display_.frame(canvas_,nullptr,&layout_,touches_.held(),!editing_);
#else
        return display_.frame(canvas_);
#endif
    }
#ifdef GALIOUS_IOS
    void reset_touch() {touches_.clear(); previous_mobile_=0;}
    void update_layout() {
        int w=0,h=0;
        SDL_GetWindowSize(window_.get(),&w,&h);
        if (w<=0 || h<=0 || pixel_w_<=0 || pixel_h_<=0) return;
        const double sx=static_cast<double>(pixel_w_)/w, sy=static_cast<double>(pixel_h_)/h;
        const auto insets=ios_safe_insets(window_.get());
        const int l=static_cast<int>(std::ceil(insets.left*sx)), r=static_cast<int>(std::ceil(insets.right*sx));
        const int t=static_cast<int>(std::ceil(insets.top*sy)), b=static_cast<int>(std::ceil(insets.bottom*sy));
        const Rect safe{l,t,std::max(0,pixel_w_-l-r),std::max(0,pixel_h_-t-b)};
        if (std::tie(safe.x,safe.y,safe.w,safe.h)==std::tie(safe_.x,safe_.y,safe_.w,safe_.h) && ratio_==sx) return;
        safe_=safe; ratio_=sx;
        layout_=mobile_layout(safe_,ratio_);
        reset_touch();
    }
    void touch_event(const SDL_Event& e) {
        using Phase=MobileTouches::Phase;
        Phase phase;
        switch (e.type) {
            case SDL_FINGERDOWN: phase=Phase::Begin; break;
            case SDL_FINGERMOTION: phase=Phase::Move; break;
            case SDL_FINGERUP: phase=Phase::End; break;
            default: return;
        }
        if (e.tfinger.windowID!=SDL_GetWindowID(window_.get())) return;
        const auto bit=mobile_hit(layout_,static_cast<int>(std::floor(e.tfinger.x*pixel_w_)),
                                         static_cast<int>(std::floor(e.tfinger.y*pixel_h_)));
        touches_.event(phase,e.tfinger.touchId,e.tfinger.fingerId,bit);
    }
    MobileTouches touches_;
    MobileLayout layout_{};
    Rect safe_{};
    double ratio_=0;
    int pixel_w_=0,pixel_h_=0;
    uint16_t previous_mobile_=0;
    bool active_=true;
    unsigned lifecycle_=0;
#endif
    Window window_;
    Display display_;
    Input input_;
    State state_;
    fc::Run native_;
    std::unique_ptr<fc::Map> map_;
    std::optional<fc::Save> stored_native_;
    Canvas canvas_;
    Sound sound_;
    const std::filesystem::path path_=checkpoint_path();
    std::optional<Checkpoint> stored_;
    std::unique_ptr<rom::Art> art_;
    bool editing_=false;
    std::string code_;
    std::string_view error_;
    const Uint64 frequency_=SDL_GetPerformanceFrequency();
    Uint64 last_=SDL_GetPerformanceCounter(), accumulator_=0;
};

#ifdef GALIOUS_IOS
void ios_frame(void* data) {
    auto* session=static_cast<Session*>(data);
    const auto result=session->frame();
    if (result==Session::Result::Continue) return;
    if (result==Session::Result::Error) SDL_LogError(SDL_LOG_CATEGORY_RENDER,"render frame: %s",SDL_GetError());
    SDL_iPhoneSetAnimationCallback(session->window(),1,nullptr,nullptr);
    delete session;
    SDL_Quit();
}
int run(bool portrait,const std::filesystem::path& source) {
    Window window(SDL_CreateWindow("Galious FC",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,800,480,
        SDL_WINDOW_FULLSCREEN|SDL_WINDOW_ALLOW_HIGHDPI|SDL_WINDOW_RESIZABLE),SDL_DestroyWindow);
    if (!window) return report_error("SDL_CreateWindow");
    if (!portrait) ios_prefer_landscape(window.get());
    auto session=std::make_unique<Session>(std::move(window),source);
    if (!session->ready()) return report_error("first frame");
    if (SDL_iPhoneSetAnimationCallback(session->window(),1,ios_frame,session.get())!=0)
        return report_error("SDL_iPhoneSetAnimationCallback");
    // SDL2main returns to UIKit's run loop; the display-link owns session updates.
    session.release();
    return 0;
}
#else
int run(int argc, char* argv[]) {
    const std::string_view option = argc > 1 ? argv[1] : "";
    const bool one = option == "--proof-1x";
    const bool checking_input = option == "--verify-input";
    const bool proving_display = one || option == "--proof-retina";
    uint32_t flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    if (!one) flags |= SDL_WINDOW_ALLOW_HIGHDPI;
    Window window(SDL_CreateWindow("Galious FC - Five Worlds",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        one ? 321 : 641, one ? 285 : 481, flags),SDL_DestroyWindow);
    if (!window) return report_error("SDL_CreateWindow");
    SDL_SetWindowMinimumSize(window.get(),width,height);
    if (checking_input) return frontend_check();
    if (proving_display) {
        Display display(window.get());
        if (!display.texture) return report_error("SDL renderer / canvas");
        return argc == 3 ? proof(window.get(),display,one,argv[2]) : 2;
    }
    Session session(std::move(window),option=="--rom"&&argc==3?std::filesystem::path(argv[2]):std::filesystem::path{});
    if (!session.ready()) return report_error("first frame");
    for (;;) {
        const auto result=session.frame();
        if (result==Session::Result::Quit) return 0;
        if (result==Session::Result::Error) return report_error("render frame");
        SDL_Delay(1);
    }
}
#endif
}  // namespace

int main(int argc, char* argv[]) {
#ifdef GALIOUS_IOS
#if TARGET_OS_SIMULATOR
    // Reproducible portrait smoke test without Simulator window/rotation settings.
    const bool portrait=argc>1 && std::string_view(argv[1])=="--portrait";
#else
    (void)argc; (void)argv;
    constexpr bool portrait=false;
#endif
    SDL_SetHint(SDL_HINT_ORIENTATIONS,portrait?"Portrait":"LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS,"0");
#else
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
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) return report_error("SDL_Init");
#ifdef GALIOUS_IOS
    const int code=run(portrait,argc==3&&std::string_view(argv[1])=="--rom"?std::filesystem::path(argv[2]):std::filesystem::path{});
    if (code) SDL_Quit();
#else
    const int code=run(argc,argv);
    SDL_Quit();
#endif
    return code;
}
