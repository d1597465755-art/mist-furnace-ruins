#import <Cocoa/Cocoa.h>

@interface Launcher : NSObject <NSApplicationDelegate>
@property(strong) NSWindow *window;
@property(strong) NSTask *task;
@end

@implementation Launcher
- (void)problem:(NSString*)message {
    [self.window orderOut:nil];
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert *a = [NSAlert new];
    a.messageText = @"暂时无法打开无尽余烬";
    a.informativeText = message;
    [a addButtonWithTitle:@"好"];
    [a runModal];
    [NSApp terminate:nil];
}

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    NSBundle *b = NSBundle.mainBundle;
    NSString *path = [b pathForResource:@"start" ofType:@"sh"];
    if (!path) {
        [self problem:@"请重新完整解压 Mac 版。"];
        return;
    }
    NSString *home = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/EmberPath-E5-8BED77B7"];
    BOOL first = ![NSFileManager.defaultManager fileExistsAtPath:[home stringByAppendingPathComponent:@"Prefix/.fonts-e5"]];
    self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 460, 164)
                                              styleMask:NSWindowStyleMaskTitled
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    self.window.title = @"余烬行者 · E5 音效直连     8BED77B7";
    [self.window center];
    NSView *v = self.window.contentView;
    NSTextField *title = [NSTextField labelWithString:first ? @"正在准备双人远征…" : @"正在打开局域网音效直连版…"];
    title.frame = NSMakeRect(28, 98, 404, 36);
    title.font = [NSFont systemFontOfSize:23 weight:NSFontWeightSemibold];
    [v addSubview:title];
    NSTextField *desc = [NSTextField labelWithString:first ? @"首次启动需要解压运行环境，请稍候。" : @"进入「局域网合作」，用房主的 IPv4 地址加入（版本 8BED77B7）。"];
    desc.frame = NSMakeRect(28, 60, 404, 26);
    desc.font = [NSFont systemFontOfSize:14];
    desc.textColor = NSColor.secondaryLabelColor;
    [v addSubview:desc];
    NSProgressIndicator *bar = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(28, 29, 404, 14)];
    bar.indeterminate = YES;
    [v addSubview:bar];
    [bar startAnimation:nil];
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];

    self.task = [NSTask new];
    self.task.executableURL = [NSURL fileURLWithPath:@"/bin/bash"];
    self.task.arguments = @[path];
    __weak Launcher *weakLauncher = self;
    self.task.terminationHandler = ^(NSTask *t) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (t.terminationStatus == 0) {
                [NSApp terminate:nil];
            } else {
                [weakLauncher problem:t.terminationStatus == 23
                    ? @"这台 Apple 芯片 Mac 需要 Rosetta 才能启动 Wine。"
                    : @"请检查磁盘空间及压缩包是否完整。运行记录在用户资源库的 Application Support/EmberPath-E5-8BED77B7/start.log。"];
            }
        });
    };
    NSError *e = nil;
    if (![self.task launchAndReturnError:&e]) {
        [self problem:e.localizedDescription];
        return;
    }
    [NSTimer scheduledTimerWithTimeInterval:0.5 repeats:YES block:^(NSTimer *timer) {
        if (!self.task.running) {
            [timer invalidate];
            return;
        }
        if ([NSFileManager.defaultManager fileExistsAtPath:[home stringByAppendingPathComponent:@"Prefix/.fonts-e5"]]) {
            [timer invalidate];
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
                [self.window orderOut:nil];
                [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            });
        }
    }];
}
@end

int main() {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        Launcher *launcher __attribute__((objc_precise_lifetime)) = [Launcher new];
        app.delegate = launcher;
        [app run];
    }
    return 0;
}
