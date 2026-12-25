#import <Cocoa/Cocoa.h>

#include <optional>
#include <string>

std::string mac_resource_dir() {
    return [[[NSBundle mainBundle] resourcePath] fileSystemRepresentation];
}

void mac_open_link(const char* url) {
    [[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:[NSString stringWithUTF8String:url]]];
}

void mac_set_appearance(bool light) {
    NSApp.appearance = [NSAppearance appearanceNamed:light ? NSAppearanceNameAqua : NSAppearanceNameDarkAqua];
}

std::optional<std::string> mac_file_dialog(const char* title, const char* default_name) {
    @autoreleasepool {
        NSSavePanel* panel = default_name ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
        panel.title = [NSString stringWithUTF8String:title];
        if (default_name) panel.nameFieldStringValue = [NSString stringWithUTF8String:default_name];
        if ([panel runModal] != NSModalResponseOK) return std::nullopt;
        return std::string(panel.URL.fileSystemRepresentation);
    }
}
