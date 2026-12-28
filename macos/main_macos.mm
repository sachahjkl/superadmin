#import <AppKit/AppKit.h>
#import <Sparkle/Sparkle.h>

#include "../native/bridge.h"
#include "connection_macos.hpp"
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

namespace {
NSString *const recentKey = @"RecentServers";
constexpr NSModalResponse trainingResponse = 2;

// Match the worker's origin grammar before passing an address to the game or preferences.
NSString *serverAddress(NSString *value) {
    if (!value.length || value.length > 2048) return nil;
    NSString *pattern = @"\\Ahttps?://(?:\\[[a-f0-9:.]+\\]|[a-z0-9.-]+)(?::[0-9]+)?/?\\z";
    if ([value rangeOfString:pattern options:NSRegularExpressionSearch | NSCaseInsensitiveSearch].location == NSNotFound)
        return nil;
    NSURLComponents *parts = [NSURLComponents componentsWithString:value];
    if (!parts.host.length || (parts.port && (parts.port.integerValue < 1 || parts.port.integerValue > 65535)))
        return nil;
    parts.path = @"";
    return parts.URL.absoluteString;
}

dispatch_queue_t preferencesQueue() {
    static dispatch_queue_t queue = dispatch_queue_create("software.froment.superadmin.servers", DISPATCH_QUEUE_SERIAL);
    return queue;
}

NSMutableArray<NSString *> *servers() {
    NSMutableArray *result = [NSMutableArray array];
    for (NSString *value in [NSUserDefaults.standardUserDefaults stringArrayForKey:recentKey]) {
        NSString *address = serverAddress(value);
        if (address && ![result containsObject:address]) [result addObject:address];
    }
    return result;
}

void changeServer(NSString *address, bool keep) {
    if (!address) return;
    dispatch_async(preferencesQueue(), ^{
        NSMutableArray *list = servers();
        [list removeObject:address];
        if (keep) [list insertObject:address atIndex:0];
        [NSUserDefaults.standardUserDefaults setObject:list forKey:recentKey];
    });
}

void remember(std::string origin) {
    changeServer(serverAddress([NSString stringWithUTF8String:origin.c_str()]), true);
}

void prepareApplication() {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    NSMenu *bar = [NSMenu new];
    NSMenu *app = [[NSMenu alloc] initWithTitle:@"Superadmin"];
    [bar addItemWithTitle:@"" action:nullptr keyEquivalent:@""].submenu = app;
    [app addItemWithTitle:@"Quit Superadmin" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenu *edit = [[NSMenu alloc] initWithTitle:@"Edit"];
    [bar addItemWithTitle:@"Edit" action:nullptr keyEquivalent:@""].submenu = edit;
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    NSApp.mainMenu = bar;
    [NSApp finishLaunching];
    [NSApp activate];
}
} // namespace

@interface ServerLauncher : NSObject <NSWindowDelegate, NSTextFieldDelegate>
- (NSModalResponse)choose;
- (NSString *)address;
- (NSString *)password;
@end

@implementation ServerLauncher {
    NSWindow *_window;
    NSTextField *_address;
    NSSecureTextField *_password;
    NSPopUpButton *_recent;
    NSButton *_forget;
    NSTextField *_error;
    BOOL _edited;
}

- (NSString *)address {
    return serverAddress([_address.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet]);
}

- (NSString *)password {
    return _password.stringValue;
}

- (void)controlTextDidChange:(NSNotification *)note {
    _edited = YES;
    _error.stringValue = @"";
    if (note.object == _address) _password.stringValue = @"";
}

- (void)selectServer:(id)sender {
    _edited = YES;
    _address.stringValue = _recent.titleOfSelectedItem;
    _password.stringValue = @"";
    _error.stringValue = @"";
    [_window makeFirstResponder:_password];
}

- (void)forget:(id)sender {
    NSString *address = _recent.titleOfSelectedItem;
    changeServer(address, false);
    [_recent removeItemAtIndex:_recent.indexOfSelectedItem];
    _recent.enabled = _forget.enabled = _recent.numberOfItems > 0;
    if ([self.address isEqualToString:address]) {
        _address.stringValue = @"";
        _password.stringValue = @"";
        [_window makeFirstResponder:_address];
    }
}

- (void)loaded:(NSArray<NSString *> *)list {
    if (!list.count) return;
    [_recent addItemsWithTitles:list];
    _recent.enabled = _forget.enabled = YES;
    if (!_edited) [self selectServer:nil];
}

- (void)connect:(id)sender {
    if (!self.address) {
        _error.stringValue = @"Enter an HTTP or HTTPS address without a path or credentials.";
        [_window makeFirstResponder:_address];
        return;
    }
    [NSApp stopModalWithCode:NSModalResponseOK];
}

- (void)train:(id)sender {
    [NSApp stopModalWithCode:trainingResponse];
}

- (BOOL)windowShouldClose:(NSWindow *)sender {
    [NSApp abortModal];
    return NO;
}

- (NSModalResponse)choose {
    _window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 436, 250)
                                         styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                           backing:NSBackingStoreBuffered defer:NO];
    _window.title = @"Superadmin";
    _window.delegate = self;
    _window.releasedWhenClosed = NO;
    _window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _window.backgroundColor = [NSColor colorWithWhite:0.16 alpha:1];
    NSView *view = _window.contentView;
    auto label = [view](NSString *text, CGFloat y) {
        NSTextField *field = [NSTextField labelWithString:text];
        field.frame = NSMakeRect(18, y, 80, 20);
        field.alignment = NSTextAlignmentRight;
        [view addSubview:field];
    };
    label(@"Recent", 204);
    _recent = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(108, 200, 220, 26) pullsDown:NO];
    _recent.target = self;
    _recent.action = @selector(selectServer:);
    _recent.accessibilityLabel = @"Recent servers";
    [view addSubview:_recent];
    _forget = [NSButton buttonWithTitle:@"Forget" target:self action:@selector(forget:)];
    _forget.frame = NSMakeRect(330, 198, 88, 30);
    _recent.enabled = _forget.enabled = NO;
    [view addSubview:_forget];

    label(@"Address", 161);
    _address = [[NSTextField alloc] initWithFrame:NSMakeRect(110, 158, 304, 24)];
    _address.placeholderString = @"http://workhorse:4096";
    _address.accessibilityLabel = @"Server address";
    _address.delegate = self;
    [view addSubview:_address];
    label(@"Password", 121);
    _password = [[NSSecureTextField alloc] initWithFrame:NSMakeRect(110, 118, 304, 24)];
    _password.accessibilityLabel = @"Password";
    _password.delegate = self;
    [view addSubview:_password];
    _error = [NSTextField wrappingLabelWithString:@""];
    _error.frame = NSMakeRect(20, 66, 396, 40);
    _error.textColor = NSColor.systemOrangeColor;
    [view addSubview:_error];

    NSButton *training = [NSButton buttonWithTitle:@"Training" target:self action:@selector(train:)];
    training.frame = NSMakeRect(14, 16, 106, 34);
    training.toolTip = @"Practice offline without a server.";
    [view addSubview:training];
    NSButton *connect = [NSButton buttonWithTitle:@"Connect" target:self action:@selector(connect:)];
    connect.frame = NSMakeRect(312, 16, 108, 34);
    connect.keyEquivalent = @"\r";
    [view addSubview:connect];
    [_window center];
    [_window makeFirstResponder:_address];
    dispatch_async(preferencesQueue(), ^{
        [self performSelectorOnMainThread:@selector(loaded:) withObject:servers() waitUntilDone:NO
                                   modes:@[NSModalPanelRunLoopMode]];
    });
    NSModalResponse response = [NSApp runModalForWindow:_window];
    [_window orderOut:nil];
    return response;
}
@end

namespace {
int launch(int argc, char **argv) {
    std::vector<std::string> options;
    std::string origin = "http://127.0.0.1:4096";
    std::string password;
    bool check = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.starts_with("-psn_")) continue;
        if (arg == "--check-service") check = true;
        if (arg.starts_with("--url=")) {
            NSString *address = serverAddress([NSString stringWithUTF8String:arg.c_str() + 6]);
            if (!address) {
                std::fputs("Superadmin: use an HTTP or HTTPS origin without credentials.\n", stderr);
                return 2;
            }
            origin = address.UTF8String;
        } else if (arg.starts_with("--server=")) {
            std::fputs("Superadmin: use --url=URL on macOS.\n", stderr);
            return 2;
        }
        options.push_back(std::move(arg));
    }

    const bool finder = options.empty();
    if (finder) {
        prepareApplication();
        @autoreleasepool {
            ServerLauncher *launcher = [ServerLauncher new];
            switch ([launcher choose]) {
                case NSModalResponseOK:
                    origin = launcher.address.UTF8String;
                    password = launcher.password.UTF8String;
                    options.push_back("--url=" + origin);
                    break;
                case trainingResponse:
                    options.emplace_back("--training");
                    break;
                default: return 0;
            }
        }
    }
    std::vector<SaText> args;
    for (const auto &option : options) args.push_back({option.data(), int64_t(option.size())});
    void *handle = sa_create(args.data(), int64_t(args.size()));
    if (!handle) return 1;
    [[maybe_unused]] __attribute__((objc_precise_lifetime)) SPUStandardUpdaterController *updater = nil;
    if (!check && !sa_training(handle)) {
        if (!finder) prepareApplication();
        updater = [[SPUStandardUpdaterController alloc] initWithStartingUpdater:YES updaterDelegate:nil
                                                           userDriverDelegate:nil];
    }
    std::unique_ptr<office::MacConnection> connection;
    if (!sa_training(handle)) {
        if (!finder) {
            if (const char *value = std::getenv("OPENCODE_SERVER_PASSWORD")) password = value;
        }
        connection = office::connectMac(handle, std::move(origin), std::move(password), finder ? remember : nullptr);
    }
    int status = sa_run(handle);
    sa_stop(handle);
    connection.reset();
    sa_destroy(handle);
    return status;
}
} // namespace

int main(int argc, char **argv) {
    @autoreleasepool {
        return launch(argc, argv);
    }
}
