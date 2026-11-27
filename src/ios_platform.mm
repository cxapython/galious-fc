#include "ios_platform.hpp"
#include <SDL.h>
#include <SDL_syswm.h>
#import <UIKit/UIKit.h>

namespace galious {
namespace {
UIWindow* ui_window(SDL_Window* window) {
    SDL_SysWMinfo info{};
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(window,&info) || info.subsystem!=SDL_SYSWM_UIKIT) return nil;
    return info.info.uikit.window;
}
}
SafeInsets ios_safe_insets(SDL_Window* window) {
    UIWindow* ui=ui_window(window);
    if (!ui) return {};
    const auto insets=ui.safeAreaInsets;
    return {insets.left,insets.top,insets.right,insets.bottom};
}
unsigned ios_lifecycle(bool& active) {
    // SDL2main stops pumping UIKit notifications after SDL_main returns. Observe
    // transitions independently, including gaps with no display-link callbacks.
    static unsigned generation=0;
    static const id observer=[NSNotificationCenter.defaultCenter
        addObserverForName:UIApplicationWillResignActiveNotification object:nil queue:nil
        usingBlock:^(NSNotification*) {++generation;}];
    (void)observer;
    active=UIApplication.sharedApplication.applicationState==UIApplicationStateActive;
    return generation;
}
void ios_prefer_landscape(SDL_Window* window) {
    UIWindowScene* scene=ui_window(window).windowScene;
    if (!scene || UIInterfaceOrientationIsLandscape(scene.interfaceOrientation)) return;
    // Make a one-time launch request. The game accepts later portrait rotations.
    UIWindowSceneGeometryPreferencesIOS* prefs=[[UIWindowSceneGeometryPreferencesIOS alloc]
        initWithInterfaceOrientations:UIInterfaceOrientationMaskLandscape];
    [scene requestGeometryUpdateWithPreferences:prefs errorHandler:^(NSError* error) {
        SDL_Log("Landscape launch request: %s",error.localizedDescription.UTF8String);
    }];
}
} // namespace galious
