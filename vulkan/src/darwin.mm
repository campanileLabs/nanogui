#include <nanogui/object.h>
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>

NAMESPACE_BEGIN(nanogui)

std::vector<std::string> file_dialog(const std::vector<std::pair<std::string, std::string>> &filetypes, bool save, bool multiple) {
    if (save && multiple) {
        throw std::invalid_argument("save and multiple must not both be true.");
    }

    std::vector<std::string> result;
    if (save) {
        NSSavePanel *saveDlg = [NSSavePanel savePanel];

        NSMutableArray *types = [NSMutableArray new];
        for (size_t idx = 0; idx < filetypes.size(); ++idx)
            [types addObject: [NSString stringWithUTF8String: filetypes[idx].first.c_str()]];

        [saveDlg setAllowedFileTypes: types];

        if ([saveDlg runModal] == NSModalResponseOK)
            result.emplace_back([[[saveDlg URL] path] UTF8String]);
    } else {
        NSOpenPanel *openDlg = [NSOpenPanel openPanel];

        [openDlg setCanChooseFiles:YES];
        [openDlg setCanChooseDirectories:NO];
        [openDlg setAllowsMultipleSelection:multiple];
        NSMutableArray *types = [NSMutableArray new];
        for (size_t idx = 0; idx < filetypes.size(); ++idx)
            [types addObject: [NSString stringWithUTF8String: filetypes[idx].first.c_str()]];

        [openDlg setAllowedFileTypes: types];

        if ([openDlg runModal] == NSModalResponseOK) {
            for (NSURL* url in [openDlg URLs]) {
                result.emplace_back((char*) [[url path] UTF8String]);
            }
        }
    }
    return result;
}

void chdir_to_bundle_parent() {
    NSString *path = [[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent];
    chdir([path fileSystemRepresentation]);
}

/* During a live resize the window changes size before the next frame arrives.
 * Keep the previous frame at its true size, anchored top left, instead of
 * letting it stretch to fill the new bounds. */
void pin_content_top_left_osx(void *nswindow) {
    NSView *view = [(__bridge NSWindow *) nswindow contentView];
    view.layerContentsPlacement = NSViewLayerContentsPlacementTopLeft;
    view.layer.contentsGravity = kCAGravityTopLeft;

    /* Shows in any area the previous frame doesn't cover while the window
     * grows. Matches the clear colour used by sample::clear_frame. */
    if ([(__bridge NSWindow *) nswindow isOpaque]) {
        CGColorRef gray = CGColorCreateSRGB(0.3, 0.3, 0.32, 1.0);
        view.layer.backgroundColor = gray;
        CGColorRelease(gray);
    }
}

/* Let AppKit move the window with the mouse. Call while handling the mouse press;
 * AppKit keeps the release for itself. */
void begin_window_drag_osx(void *nswindow) {
    NSEvent *event = [NSApp currentEvent];
    if (event.type == NSEventTypeLeftMouseDown)
        [(__bridge NSWindow *) nswindow performWindowDragWithEvent:event];
}

void disable_saved_application_state_osx() {
    [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"NSQuitAlwaysKeepsWindows"];
}

NAMESPACE_END(nanogui)
