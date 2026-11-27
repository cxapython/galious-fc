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

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <objc/runtime.h>

@interface GaliousRomPicker : NSObject <UIDocumentPickerDelegate>
@property(nonatomic, weak) UIViewController* host;
@property(nonatomic, strong) UIButton* button;
@property(nonatomic) void* context;
@property(nonatomic) galious::RomSelection selection;
@end

@implementation GaliousRomPicker
- (void)open {
    if (!self.host || self.host.presentedViewController) return;
    // Generic data includes NES images without registering a global file association.
    // The shared importer verifies both size and fingerprint before writing anything.
    UIDocumentPickerViewController* picker=[[UIDocumentPickerViewController alloc]
        initForOpeningContentTypes:@[UTTypeData] asCopy:NO];
    picker.delegate=self;
    picker.allowsMultipleSelection=NO;
    [self.host presentViewController:picker animated:YES completion:nil];
}
- (void)documentPicker:(UIDocumentPickerViewController*)picker didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
    if (!self.selection || !urls.count) return;
    NSURL* url=urls.firstObject;
    const BOOL scoped=[url startAccessingSecurityScopedResource];
    __block NSString* errorText=nil;
    NSError* coordinationError=nil;
    NSFileCoordinator* coordinator=[[NSFileCoordinator alloc] initWithFilePresenter:nil];
    [coordinator coordinateReadingItemAtURL:url options:0 error:&coordinationError byAccessor:^(NSURL* accessible) {
        const char* path=accessible.fileSystemRepresentation;
        if (!path) { errorText=@"The selected file could not be opened.";return; }
        const auto error=self.selection(self.context,path);
        if (!error.empty()) errorText=[NSString stringWithUTF8String:error.c_str()] ?: @"ROM import failed.";
    }];
    if (scoped) [url stopAccessingSecurityScopedResource];
    if (coordinationError) errorText=coordinationError.localizedDescription;
    if (errorText) SDL_Log("ROM import failed: %s",errorText.UTF8String);
    else SDL_Log("ROM import complete (Files)");
    UIAlertController* alert=[UIAlertController alertControllerWithTitle:errorText?@"ROM not imported":@"ROM imported"
        message:errorText?:@"Original artwork and music are cached on this device. You can remove the source file."
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
    // The picker may still be animating its dismissal when it delivers the URL.
    if (picker.presentingViewController)
        [picker dismissViewControllerAnimated:YES completion:^{[self.host presentViewController:alert animated:YES completion:nil];}];
    else
        dispatch_async(dispatch_get_main_queue(),^{[self.host presentViewController:alert animated:YES completion:nil];});
}
@end

namespace galious {
namespace {
char import_key;
GaliousRomPicker* importer(SDL_Window* window) {
    return objc_getAssociatedObject(ui_window(window),&import_key);
}
}
void ios_add_import(SDL_Window* window,void* context,RomSelection selection) {
    UIWindow* ui=ui_window(window);
    UIViewController* host=ui.rootViewController;
    if (!host) return;
    auto importer=[[GaliousRomPicker alloc] init];
    importer.host=host;
    importer.context=context;
    importer.selection=selection;
    UIButtonConfiguration* config=[UIButtonConfiguration tintedButtonConfiguration];
    config.title=@"Import ROM";
    config.buttonSize=UIButtonConfigurationSizeSmall;
    UIButton* button=[UIButton buttonWithConfiguration:config primaryAction:nil];
    button.accessibilityIdentifier=@"galious.import-rom";
    button.translatesAutoresizingMaskIntoConstraints=NO;
    [button addTarget:importer action:@selector(open) forControlEvents:UIControlEventTouchUpInside];
    importer.button=button;
    [host.view addSubview:button];
    UILayoutGuide* safe=host.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[[button.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:8],
        [button.topAnchor constraintEqualToAnchor:safe.topAnchor constant:4],
        [button.heightAnchor constraintGreaterThanOrEqualToConstant:44]]];
    objc_setAssociatedObject(ui,&import_key,importer,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
void ios_remove_import(SDL_Window* window) {
    GaliousRomPicker* controller=importer(window);
    if (!controller) return;
    controller.selection=nullptr;
    controller.context=nullptr;
    [controller.button removeFromSuperview];
    objc_setAssociatedObject(ui_window(window),&import_key,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
void ios_show_import(SDL_Window* window,bool visible) { importer(window).button.hidden=!visible; }
bool ios_import_modal(SDL_Window* window) { return importer(window).host.presentedViewController!=nil; }
}
