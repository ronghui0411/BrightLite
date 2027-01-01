#import <Cocoa/Cocoa.h>
#import "DDC.h"

static NSString *portName(int port) {
    switch (port) {
        case 17: return @"HDMI 1";
        case 18: return @"HDMI 2";
        case 15: return @"DP 1";
        case 16: return @"DP 2";
        default: return @"未知接口";
    }
}

static NSString *monitorID(NSString **name) {
    NSString *uuid = nil;
    for (NSScreen *screen in NSScreen.screens) {
        CGDirectDisplayID display = [screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
        if (CGDisplayIsBuiltin(display)) continue;
        if (uuid) return nil;
        CFUUIDRef idRef = CGDisplayCreateUUIDFromDisplayID(display);
        if (!idRef) return nil;
        uuid = CFBridgingRelease(CFUUIDCreateString(NULL,idRef));
        CFRelease(idRef);
        if (name) *name = screen.localizedName;
    }
    return uuid;
}

@interface Switcher : NSObject <NSApplicationDelegate>
@property(strong) NSStatusItem *item;
@property(copy) NSString *identity, *model, *message;
@property int target, current;
@property BOOL busy, confirming;
@property NSUInteger revision;
- (void)request:(BOOL)write;
@end

@implementation Switcher
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    self.item = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    NSStatusBarButton *button = self.item.button;
    button.target = self;
    button.action = @selector(pressed:);
    [button sendActionOn:NSEventMaskLeftMouseUp | NSEventMaskRightMouseUp];
    [self refresh:nil];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(refresh:)
        name:NSApplicationDidChangeScreenParametersNotification object:nil];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(refresh:)
        name:NSWorkspaceDidWakeNotification object:nil];
}

- (void)refresh:(NSNotification *)note {
    self.revision++;
    if (self.busy) {
        [self performSelector:@selector(refresh:) withObject:nil afterDelay:1];
        return;
    }
    NSString *model = nil;
    self.identity = monitorID(&model);
    self.model = self.identity ? model : @"请只连接一台外接显示器";
    self.target = self.identity ? (int)[NSUserDefaults.standardUserDefaults integerForKey:self.identity] : 0;
    if (!validPort(self.target)) self.target = 0;
    self.current = -1;
    [self request:NO];
}

- (void)render {
    NSString *symbol = self.busy ? @"ellipsis.circle" :
        (self.current>0 ? @"display" : @"exclamationmark.triangle");
    NSImage *image = [NSImage imageWithSystemSymbolName:symbol accessibilityDescription:@"BrightLite"];
    image.template = YES;
    self.item.button.image = image;
    self.item.button.toolTip = [NSString stringWithFormat:@"BrightLite · %@\n%@\n%@ · 右键设置",
        self.model,self.message,self.target ?
        [@"左键确认切至 " stringByAppendingString:portName(self.target)] : @"左键选择目标"];
}

- (void)request:(BOOL)write {
    if (self.busy) return;
    NSString *identity = self.identity;
    if (!identity || ![identity isEqual:monitorID(NULL)]) {
        self.current = -1;
        self.message = @"连接已变化，请右键重新检测";
        [self render];
        return;
    }
    int expected = self.current, target = self.target;
    NSUInteger revision = self.revision;
    self.busy = YES;
    self.message = @"正在读取输入源…";
    [self render];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        CFTypeRef handle = openMonitor();
        int value = handle ? readInput(handle) : -1;
        BOOL sent = NO;
        NSString *status;
        if (!validPort(value)) status = @"无法识别输入源，请检查 DDC/CI";
        else if (!write) status = [@"当前输入  " stringByAppendingString:portName(value)];
        else if (value==target) status = @"已在目标接口，请右键更改目标";
        else if (value!=expected) status = @"输入源已变化，本次未切换";
        else {
            __block BOOL unchanged;
            dispatch_sync(dispatch_get_main_queue(), ^{
                unchanged = revision == self.revision && target == self.target &&
                    [identity isEqual:monitorID(NULL)];
            });
            if (!unchanged) status = @"显示器连接已变化，本次未切换";
            else status = (sent = sendInput(handle,value,target)) ?
                [@"已发送切换请求  →  " stringByAppendingString:portName(target)] : @"发送失败，请检查 DDC/CI";
        }
        if (handle) CFRelease(handle);
        dispatch_async(dispatch_get_main_queue(), ^{
            self.busy = NO;
            if (![identity isEqual:monitorID(NULL)]) { [self refresh:nil]; return; }
            self.current = validPort(value) ? value : -1;
            if (!write && !self.target && self.current==17 && [self.model containsString:@"H25T7"])
                self.target = 18;
            self.message = status;
            NSLog(@"%@ %@ target=%d",self.model,status,self.target);
            [self render];
            if (write && !sent) [self showMenu];
            if (sent) [self performSelector:@selector(refresh:) withObject:nil afterDelay:3];
        });
    });
}

- (void)pressed:(id)sender {
    if (self.busy || self.confirming) return;
    NSEvent *event = NSApp.currentEvent;
    if (event.type==NSEventTypeRightMouseUp || (event.modifierFlags & NSEventModifierFlagControl))
        [self showMenu];
    else [self confirmSwitch];
}

- (void)confirmSwitch {
    int current = self.current, target = self.target;
    if (!validPort(current) || !validPort(target) || current == target) {
        [self showMenu];
        return;
    }
    NSUInteger revision = self.revision;
    self.confirming = YES;
    NSAlert *alert = [NSAlert new];
    alert.messageText = [NSString stringWithFormat:@"将 %@ 从 %@ 切换到 %@？",
        self.model, portName(current), portName(target)];
    alert.informativeText = @"切换后，Mac 画面可能消失。若无法从另一台电脑切回，请使用显示器实体按键。";
    NSButton *cancel = [alert addButtonWithTitle:@"取消"];
    NSButton *confirm = [alert addButtonWithTitle:@"确认切换"];
    cancel.keyEquivalent = @"\r";
    confirm.keyEquivalent = @"";
    alert.window.defaultButtonCell = cancel.cell;
    alert.window.initialFirstResponder = cancel;
    [NSApp activateIgnoringOtherApps:YES];
    id escape = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *event) {
        if (NSApp.modalWindow == alert.window && event.keyCode == 53) {
            [NSApp stopModalWithCode:NSAlertFirstButtonReturn];
            [alert.window orderOut:nil];
            return nil;
        }
        return event;
    }];
    NSModalResponse result = [alert runModal];
    [NSEvent removeMonitor:escape];
    self.confirming = NO;
    if (result != NSAlertSecondButtonReturn) return;
    if (revision != self.revision || current != self.current || target != self.target) {
        NSBeep();
        [self refresh:nil];
        return;
    }
    [self request:YES];
}

- (void)choose:(NSMenuItem *)sender {
    if (!self.identity || self.busy) return;
    self.target = (int)sender.tag;
    [NSUserDefaults.standardUserDefaults setInteger:self.target forKey:self.identity];
    [self render];
}

- (void)showMenu {
    NSMenu *menu = [NSMenu new];
    [menu addItemWithTitle:[@"BrightLite   ·   " stringByAppendingString:self.model] action:NULL keyEquivalent:@""];
    [menu addItemWithTitle:self.message action:NULL keyEquivalent:@""];
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"另一台电脑的接口" action:NULL keyEquivalent:@""];
    for (NSNumber *n in @[@17,@18,@15,@16]) {
        int port = n.intValue;
        NSString *title = portName(port);
        if (port==self.current) title = [title stringByAppendingString:@"   ·   当前"];
        NSMenuItem *entry = [menu addItemWithTitle:title
            action:(self.identity && !self.busy && port!=self.current) ? @selector(choose:) : NULL keyEquivalent:@""];
        entry.target = self;
        entry.tag = port;
        entry.state = self.target==port ? NSControlStateValueOn : NSControlStateValueOff;
    }
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"左键打开切换确认框" action:NULL keyEquivalent:@""];
    [menu addItemWithTitle:@"重新检测" action:@selector(refresh:) keyEquivalent:@"r"].target = self;
    [menu addItemWithTitle:@"退出 BrightLite" action:@selector(terminate:) keyEquivalent:@"q"].target = NSApp;
    self.item.menu = menu;
    [self.item.button performClick:nil];
    self.item.menu = nil;
}
@end

int main(int argc, const char **argv) {
    @autoreleasepool {
        if (argc==2 && !strcmp(argv[1],"--check")) {
            NSString *name = nil;
            NSString *identity = monitorID(&name);
            CFTypeRef handle = identity ? openMonitor() : NULL;
            int input = handle ? readInput(handle) : -1;
            if (handle) CFRelease(handle);
            NSLog(@"%@ %@ input=%d %@",name,identity,input,portName(input));
            return validPort(input) ? 0 : 1;
        }
        NSApplication *app = NSApplication.sharedApplication;
        Switcher *delegate = [Switcher new];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
