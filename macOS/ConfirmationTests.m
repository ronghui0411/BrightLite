#define main productionMain
#import "BrightLite.m"
#undef main
@interface FakeSwitcher : Switcher
@property int calls;
@end
@implementation FakeSwitcher
- (void)request:(BOOL)write { if (write) self.calls++; }
- (void)refresh:(NSNotification *)note {}
@end
static NSButton *button(NSView *v, NSString *name) {
    if ([v isKindOfClass:NSButton.class] && [[(NSButton *)v title] isEqual:name]) return (NSButton *)v;
    for (NSView *sub in v.subviews) { NSButton *b=button(sub,name); if (b) return b; }
    return nil;
}
int main() { @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    FakeSwitcher *s=[FakeSwitcher new];
    s.model=@"BrightLite 测试"; s.current=17; s.target=18;
    for(int i=0;i<6;i++){
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,150*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
            NSWindow *w=NSApp.modalWindow;
            NSButton *cancel=button(w.contentView,@"取消"), *confirm=button(w.contentView,@"确认切换");
            assert(cancel && confirm && w.defaultButtonCell==cancel.cell);
            if(i==0 || i==4) {
                NSString *key=i==0 ? @"\r" : @"\033";
                [NSApp sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:w.windowNumber context:nil characters:key charactersIgnoringModifiers:key isARepeat:NO keyCode:i==0 ? 36 : 53]];
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,400*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    if (NSApp.modalWindow==w) { abort(); }
                });
            }
            if(i==5) [w.defaultButtonCell performClick:cancel];
            if(i==1) [cancel performClick:nil];
            if(i==2) { s.revision++; [confirm performClick:nil]; }
            if(i==3) [confirm performClick:nil];
        });
        [s confirmSwitch];
        assert(s.calls==(i>=3));
    }
    puts("Confirmation checks passed");
} }
