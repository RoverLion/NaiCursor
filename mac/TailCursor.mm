#import "Sprites.h"
#import "Settings.h"
#import "Volume.h"
#include "../src/origin.h"
#include "../src/stretch_check.h"
#include "../src/extras_check.h"
#include "../src/extra_menu.h"
#include <cstdio>
#include <cstring>
#include <memory>

namespace tc {
constexpr int sizes[]={36,52,72,96};
inline double seconds() {return NSProcessInfo.processInfo.systemUptime;}
inline pet::Ms now() {return pet::Ms(seconds()*1000);}
inline int pixel(CGFloat n) {return int(std::lround(n));}
enum Command { Pause=1, Eco, Sound, VolumeOn, Call, Open, Reload, Settings, Quit,
               Choose, Size=20, Action=30, Extra=40 };
static_assert(Action+pet::Motion::stretchAction<Extra);
static_assert(pet::Motion::stretchAction==4);
inline NSString *title(NSString *pack) {
    return [pack isEqualToString:@"Nailoong"] ? @"奶蛙" : pack;
}
}

@interface TCApp : NSObject <NSApplicationDelegate, NSMenuDelegate>
- (void)play:(int)i;
- (void)tick;
- (void)mouse:(NSEvent *)event;
- (void)react;
- (void)updateShortcuts;
@end

static OSStatus hotkey(EventHandlerCallRef next, EventRef event, void *owner) {
    EventHotKeyID key{};
    if (GetEventParameter(event,kEventParamDirectObject,typeEventHotKeyID,nullptr,
            sizeof(key),nullptr,&key)!=noErr || key.signature!=tc::signature ||
            key.id<1 || key.id>tc::actionCount) return eventNotHandledErr;
    [(__bridge TCApp *)owner play:int(key.id)-1];
    return noErr;
}

@implementation TCApp {
    pet::Motion _motion;
    std::unique_ptr<tc::Sprites> _sprites;
    tc::Volume _volume;
    tc::Shortcuts _shortcuts;
    TCSettings *_settings;
    NSWindow *_overlay;
    NSImageView *_image;
    NSStatusItem *_status;
    NSTimer *_timer;
    id _globalMonitor, _localMonitor;
    NSSound *_chirp;
    NSString *_pack;
    int _index;
    bool _paused, _menuOpen, _eco, _sound, _volumeOn;
    double _lastSound, _deadline, _phase, _nextClockCheck;
}

- (void)save {
    NSUserDefaults *d=NSUserDefaults.standardUserDefaults;
    [d setObject:_pack forKey:@"Character"];
    [d setInteger:_index forKey:@"Size"];
    [d setBool:_sound forKey:@"Sound"];
    [d setBool:_volumeOn forKey:@"Volume"];
    [d setBool:_eco forKey:@"Eco"];
}
- (BOOL)selectPack:(NSString *)name index:(int)i {
    auto sprites=std::make_unique<tc::Sprites>();
    NSString *dir=tc::packPath(name);
    if (!sprites->load(dir,tc::sizes[i])) return NO;
    _sprites=std::move(sprites);
    _pack=[name copy];
    _index=i;
    [_chirp stop];
    _chirp=[[NSSound alloc] initWithContentsOfFile:[dir stringByAppendingPathComponent:@"chirp.wav"] byReference:NO];
    if (!_chirp) _chirp=[[NSSound alloc] initWithContentsOfFile:
        [NSBundle.mainBundle pathForResource:@"chirp" ofType:@"wav"] byReference:NO];
    _motion.reset();
    _sprites->configure(_motion);
    [self updateShortcuts];
    const int p=_sprites->extent();
    [_overlay setContentSize:NSMakeSize(p,p)];
    return YES;
}
- (void)cancelTimer {
    [_timer invalidate];
    _timer=nil;
    _deadline=_phase=0;
}
- (void)schedule:(double)deadline {
    if (_paused || _menuOpen) return;
    if (_timer && _deadline<=deadline) return;
    [_timer invalidate];
    _deadline=deadline;
    __weak TCApp *owner=self;
    NSTimeInterval dt=std::max(.0002,deadline-tc::seconds());
    _timer=[NSTimer timerWithTimeInterval:dt repeats:NO block:^(NSTimer *timer) {
        [owner tick];
    }];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}
- (void)wake {
    // Coalesce high-rate pointer packets onto one pending animation frame.
    if (!_timer || !_phase) [self schedule:tc::seconds()+.0005];
}
- (void)tick {
    _timer=nil;
    if (_paused || _menuOpen) return;
    const NSPoint pt=NSEvent.mouseLocation;
    NSScreen *screen=NSScreen.mainScreen;
    for (NSScreen *s in NSScreen.screens) if (NSPointInRect(pt,s.frame)) {screen=s;break;}
    if (!screen) {_phase=0;[self schedule:tc::seconds()+1];return;}
    NSRect bounds=screen.frame;
    const pet::Rect area{tc::pixel(NSMinX(bounds)),tc::pixel(-NSMaxY(bounds)),
                         tc::pixel(NSMaxX(bounds)),tc::pixel(-NSMinY(bounds))};
    const auto t=tc::seconds();
    if (t>=_nextClockCheck) {
        NSInteger hour=[NSCalendar.currentCalendar component:NSCalendarUnitHour fromDate:NSDate.date];
        _motion.night(hour>=22 || hour<6);
        _nextClockCheck=t+60.;
    }
    const auto v=_motion.frame(pet::Ms(t*1000),tc::pixel(pt.x),tc::pixel(-pt.y),tc::sizes[_index],area,_eco);
    int span=_sprites->extent();
    if (_sprites->changed(v)) {
        CGImageRef frame=_sprites->render(v);
        _image.image=[[NSImage alloc] initWithCGImage:frame size:NSMakeSize(span,span)];
        CGImageRelease(frame);
    }
    _overlay.alphaValue=v.alpha/255.;
    [_overlay setFrameOrigin:NSMakePoint(v.x-span*.5,-v.y-span*.5)];
    if (!_overlay.visible) [_overlay orderFrontRegardless];
    if (v.delay==pet::View::Animate) {
        double rate=60.;
        if (@available(macOS 12.0,*)) {
            if (screen.maximumFramesPerSecond>0) rate=screen.maximumFramesPerSecond;
        }
        double step=_eco?std::ceil(rate/45.)/rate:1./std::min(165.,rate);
        _phase=_phase ? std::max(_phase+step,t+step*.5) : t+step;
        [self schedule:_phase];
    } else {
        _phase=0;
        if (v.delay) [self schedule:t+v.delay*.001];
    }
}
- (void)mouse:(NSEvent *)event {
    if (_paused || _menuOpen) return;
    switch (event.type) {
        case NSEventTypeLeftMouseDown:
        case NSEventTypeLeftMouseUp:
        case NSEventTypeRightMouseDown: {
            NSPoint p=NSEvent.mouseLocation;
            const bool secondary=event.type==NSEventTypeRightMouseDown ||
                (event.type==NSEventTypeLeftMouseDown && (event.modifierFlags&NSEventModifierFlagControl));
            _motion.click(tc::now(),!secondary,
                event.type!=NSEventTypeLeftMouseUp,tc::pixel(p.x),tc::pixel(-p.y));
            break;
        }
        case NSEventTypeOtherMouseDown:
            if (event.buttonNumber!=2) return;
            _motion.middle(tc::now());
            break;
        case NSEventTypeScrollWheel: {
            CGFloat dy=event.scrollingDeltaY;
            if (!dy) dy=event.scrollingDeltaX;
            if (!dy) return;
            int strength=event.hasPreciseScrollingDeltas ?
                std::clamp(tc::pixel(std::abs(dy)*5),1,360) : 120;
            _motion.wheel(tc::now(),dy>0?strength:-strength);
            break;
        }
        default: break;
    }
    [self wake];
}
- (void)react {
    if (_paused || _menuOpen) return;
    _motion.action(tc::now(),pet::Call,525);
    if (_sound && tc::seconds()-_lastSound>.85 && !_chirp.playing) {
        [_chirp play];
        _lastSound=tc::seconds();
    }
    [self wake];
}
- (void)bindVolume {
    [_chirp stop];
    _volume.stop();
    if (!_volumeOn || _paused) return;
    __weak TCApp *owner=self;
    _volume.start(^(UInt32 n, const AudioObjectPropertyAddress *addresses) {
        TCApp *app=owner;
        if (app) app->_volume.refresh();
    }, ^(UInt32 n, const AudioObjectPropertyAddress *addresses) {
        TCApp *app=owner;
        if (app && app->_volumeOn) [app react];
    });
}
- (void)stop {
    _paused=true;
    _shortcuts.enable(0);
    [self cancelTimer];
    if (_globalMonitor) [NSEvent removeMonitor:_globalMonitor];
    if (_localMonitor) [NSEvent removeMonitor:_localMonitor];
    _globalMonitor=_localMonitor=nil;
    [_chirp stop];
    _volume.stop();
    [_overlay orderOut:nil];
    _motion.reset();
}
- (void)start {
    _paused=false;
    [self updateShortcuts];
    __weak TCApp *owner=self;
    const NSEventMask mask=NSEventMaskMouseMoved|NSEventMaskLeftMouseDragged|
        NSEventMaskRightMouseDragged|NSEventMaskOtherMouseDragged|NSEventMaskLeftMouseDown|
        NSEventMaskLeftMouseUp|NSEventMaskRightMouseDown|NSEventMaskOtherMouseDown|NSEventMaskScrollWheel;
    _globalMonitor=[NSEvent addGlobalMonitorForEventsMatchingMask:mask handler:^(NSEvent *e) {
        [owner mouse:e];
    }];
    _localMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:mask handler:^NSEvent *(NSEvent *e) {
        [owner mouse:e];
        return e;
    }];
    [self bindVolume];
    [self wake];
}
- (BOOL)canPlay:(int)i {
    if (_paused) return NO;
    if (i>=pet::baseActions) {
        switch(i-pet::baseActions) {
            case 0:case 1:case 2:case 4:case 5:return _sprites->has(pet::Idle,pet::Arc2);
            case 3:return _sprites->has(pet::Guard,pet::Guard);
            case 6:return _sprites->has(pet::Hear1,pet::Hear4);
            case 7:case 8:return _sprites->has(pet::Sit1,pet::Lie4);
            case 9:return _sprites->has(pet::Idle,pet::Idle);
        }
        return NO;
    }
    if (i>=5) return pet::hasAction(i)&&_sprites->complete();
    switch (i) {
        case 0:return _sprites->has(pet::Stare,pet::Glance);
        case 1:return _sprites->has(pet::Grin,pet::LaughFold)&&_sprites->has(pet::Slap,pet::Side);
        case 2:return _sprites->has(pet::Hear1,pet::Hear4);
        case 3:return _sprites->has(pet::Idle,pet::Arc2);
        case pet::Motion::stretchAction:return _sprites->has(pet::Stretch1,pet::Stretch13);
    }
    return NO;
}
- (void)play:(int)i {
    if (![self canPlay:i]) return;
    pet::playAction(_motion,i);
    [self wake];
}
- (void)updateShortcuts {
    tc::ActionMask available=0;
    for (int i=0;i<tc::actionCount;++i)
        if ([self canPlay:i]) available|=tc::ActionMask(1)<<i;
    _shortcuts.enable(available);
}
- (NSMenuItem *)add:(NSMenu *)menu title:(NSString *)title command:(int)cmd check:(BOOL)checked {
    NSMenuItem *item=[menu addItemWithTitle:title action:@selector(choose:) keyEquivalent:@""];
    item.target=self;
    item.tag=cmd;
    if (checked) item.state=NSControlStateValueOn;
    return item;
}
- (void)menuNeedsUpdate:(NSMenu *)menu {
    [menu removeAllItems];
    menu.autoenablesItems=NO;
    [self add:menu title:_paused?@"继续跟随":@"暂停并隐藏" command:tc::Pause check:NO];
    NSMenu *packs=[[NSMenu alloc] initWithTitle:@"角色"];
    [self add:menu title:[@"切换角色 · " stringByAppendingString:tc::title(_pack)] command:0 check:NO].submenu=packs;
    NSArray *more=[NSFileManager.defaultManager contentsOfDirectoryAtPath:tc::customFolder() error:nil];
    NSArray *names=[@[@"Nailoong"] arrayByAddingObjectsFromArray:more ?: @[]];
    for (NSString *name in names) {
        if (name!=names.firstObject && [name isEqualToString:@"Nailoong"]) continue;
        NSString *path=tc::packPath(name);
        if (!path || ![NSFileManager.defaultManager fileExistsAtPath:[path stringByAppendingPathComponent:@"idle.png"]])
            continue;
        [self add:packs title:tc::title(name) command:tc::Choose check:[_pack isEqualToString:name]].representedObject=name;
    }
    [packs addItem:NSMenuItem.separatorItem];
    [self add:packs title:@"打开角色文件夹" command:tc::Open check:NO];
    [self add:packs title:@"重新载入" command:tc::Reload check:NO];
    NSMenu *sizes=[[NSMenu alloc] initWithTitle:@"角色大小"];
    [self add:menu title:@"角色大小" command:0 check:NO].submenu=sizes;
    for (int i=0;i<4;++i) {
        NSString *value=[NSString stringWithFormat:@"%@ · %d",@[@"小巧",@"适中",@"大号",@"特大"][i],tc::sizes[i]];
        [self add:sizes title:value command:tc::Size+i check:i==_index];
    }
    [menu addItem:NSMenuItem.separatorItem];
    [self add:menu title:@"省电模式" command:tc::Eco check:_eco];
    [self add:menu title:@"调音量时回应" command:tc::VolumeOn check:_volumeOn];
    [self add:menu title:@"开启叫声" command:tc::Sound check:_sound];
    [self add:menu title:@"打个招呼" command:tc::Call check:NO].enabled=!_paused;
    [menu addItem:NSMenuItem.separatorItem];
    for (int i=0;i<4;++i) {
        NSString *key=_shortcuts.unavailable(i)?@"快捷键冲突":_shortcuts.saved[i].description();
        NSString *title=tc::actionName(i);
        if (key.length) title=[NSString stringWithFormat:@"%@     %@",title,key];
        [self add:menu title:title command:tc::Action+i check:NO].enabled=[self canPlay:i];
    }
    [self add:menu title:@"伸懒腰揉眼睛" command:tc::Action+pet::Motion::stretchAction check:NO]
        .enabled=[self canPlay:pet::Motion::stretchAction];
    NSMenu *actions=[[NSMenu alloc] initWithTitle:@"更多动作"];
    actions.autoenablesItems=NO;
    NSMenuItem *parent=[self add:menu title:actions.title command:0 check:NO];
    parent.submenu=actions;
    parent.enabled=!_paused && _sprites->complete();
    for (int n=1;n<=pet::lastExtra;++n) {
        if (!pet::extraMenu[n]) continue;
        if (pet::extraMenuDivider(n)) [actions addItem:NSMenuItem.separatorItem];
        NSString *title=[NSString stringWithUTF8String:pet::extraMenu[n]];
        [self add:actions title:title command:tc::Extra+n check:NO].enabled=parent.enabled;
    }
    [self add:menu title:@"动画快捷键…" command:tc::Settings check:NO];
    [menu addItem:NSMenuItem.separatorItem];
    [self add:menu title:@"退出" command:tc::Quit check:NO];
}
- (void)menuWillOpen:(NSMenu *)menu {
    _menuOpen=true;
    _motion.cancelHold();
    [self cancelTimer];
}
- (void)menuDidClose:(NSMenu *)menu {
    _menuOpen=false;
    [self wake];
}
- (void)choose:(NSMenuItem *)item {
    int cmd=int(item.tag);
    if (cmd>=tc::Extra) {
        int n=cmd-tc::Extra;
        if (n<=pet::lastExtra && pet::extraMenu[n] && !_paused && _sprites->complete()) {
            _motion.playExtra(n);
            [self wake];
        }
        return;
    }
    if (cmd>=tc::Action) {[self play:cmd-tc::Action];return;}
    switch (cmd) {
        case tc::Quit:[NSApp terminate:nil];return;
        case tc::Settings:[_settings show:&_shortcuts];return;
        case tc::Open: {
            NSString *folder=tc::customFolder();
            [NSFileManager.defaultManager createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
            [NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:folder]];
            return;
        }
        case tc::Pause:if (_paused) [self start]; else [self stop];return;
        case tc::Call:[self react];return;
        case tc::Sound:_sound=!_sound;if (_sound) [self react]; else [_chirp stop];break;
        case tc::VolumeOn:_volumeOn=!_volumeOn;[self bindVolume];break;
        case tc::Eco:_eco=!_eco;break;
        default: {
            if (!cmd) return;
            NSString *name=cmd==tc::Choose ? item.representedObject : _pack;
            if (![self selectPack:name index:cmd>=tc::Size ? cmd-tc::Size : _index]) {
                NSAlert *alert=[NSAlert new];
                alert.messageText=@"角色载入失败";
                alert.informativeText=@"已保留原角色。请检查 idle.png 是否可用。";
                [alert runModal];
                return;
            }
        }
    }
    [self save];
    [self wake];
}
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    if ([NSRunningApplication runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier].count>1) {
        [NSApp terminate:nil];
        return;
    }
    NSUserDefaults *d=NSUserDefaults.standardUserDefaults;
    [d registerDefaults:@{@"Size":@1,@"Volume":@YES,@"Sound":@YES,@"Character":@"Nailoong"}];
    _eco=[d boolForKey:@"Eco"];
    _volumeOn=[d boolForKey:@"Volume"];
    _sound=[d boolForKey:@"Sound"];
    _motion.seed(arc4random());
    _paused=true;
    _overlay=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,80,80)
        styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    _overlay.opaque=NO;
    _overlay.backgroundColor=NSColor.clearColor;
    _overlay.hasShadow=NO;
    _overlay.ignoresMouseEvents=YES;
    _overlay.level=NSStatusWindowLevel;
    _overlay.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|
        NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorIgnoresCycle;
    _image=[[NSImageView alloc] initWithFrame:NSMakeRect(0,0,80,80)];
    _image.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _overlay.contentView=_image;
    int i=std::clamp(int([d integerForKey:@"Size"]),0,3);
    if (![self selectPack:[d stringForKey:@"Character"] index:i] && ![self selectPack:@"Nailoong" index:i]) {
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"未找到可用的角色素材，请重新解压应用。";
        [alert runModal];
        [NSApp terminate:nil];
        return;
    }
    _status=[NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    NSImage *icon=[[NSImage alloc] initWithContentsOfFile:[tc::builtIn() stringByAppendingPathComponent:@"idle.png"]];
    icon.size=NSMakeSize(19,19);
    _status.button.image=icon;
    _status.button.toolTip=@"奶蛙小精灵（鼠标伴侣）";
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"奶蛙小精灵（鼠标伴侣）"];
    menu.delegate=self;
    _status.menu=menu;
    _settings=[TCSettings new];
    _shortcuts.start(hotkey,(__bridge void *)self);
    [self start];
    [self menuNeedsUpdate:menu];
}
- (void)applicationWillTerminate:(NSNotification *)notification {
    [self stop];
    _shortcuts.stop();
    if (_status) [NSStatusBar.systemStatusBar removeStatusItem:_status];
}
@end

// No global hooks, audio device or graphical session are needed for CI.
static int runSmokeCheck() {
    if (!pet::checkStretch()) return 10;
    if (!pet::checkExtras()) return 11;
    tc::Bindings keys=tc::defaults;
    if (tc::conflict(keys)!=-1 || tc::modLabels().count!=tc::modCount) return 1;
    keys[2]=keys[0];
    if (tc::conflict(keys)!=2) return 2;
    keys[2].mod=0;
    if (tc::conflict(keys)!=-1) return 3;
    for (int size:tc::sizes) {
        tc::Sprites sprites;
        if (!sprites.load(tc::builtIn(),size) || !sprites.complete()) return 4;
        pet::Motion m;
        sprites.configure(m);
        const auto exercise=[&](int i,bool extra) {
            m.reset();
            const auto start=m.frame(0,400,400,size,{0,0,1024,768},false);
            if (extra) m.playExtra(i);
            else m.perform(i);
            const bool stretch=!extra && i==pet::Motion::stretchAction;
            bool played=false;
            std::array<bool,pet::Stretch13-pet::Stretch1+1> reached{};
            const int step=extra?32:16;
            for (int t=step;t<(extra?9800:6200);t+=step) {
                auto v=m.frame(t,400,400,size,{0,0,1024,768},false);
                if (v.pose<0 || v.pose>=pet::poseCount || v.prev<0 || v.prev>=pet::poseCount) return 5;
                played|=t<2800 && v.pose!=pet::Idle;
                if (stretch && t<=5000) {
                    if (v.x!=start.x || v.y!=start.y || v.angle!=start.angle || v.mirror!=start.mirror) return 8;
                    if (v.pose>=pet::Stretch1 && v.pose<=pet::Stretch13) reached[v.pose-pet::Stretch1]=true;
                }
                if (!sprites.changed(v)) continue;
                CGImageRef image=sprites.render(v);
                if (!image) return 6;
                CGImageRelease(image);
            }
            if (!played) return 7;
            if (stretch && std::find(reached.begin(),reached.end(),false)!=reached.end())
                return 9;
            return 0;
        };
        for (int i=0;i<=pet::Motion::stretchAction;++i) {
            if (int error=exercise(i,false)) return error;
        }
        for (int n=1;n<=pet::lastExtra;++n) {
            if (!pet::extraMenu[n]) continue;
            if (int error=exercise(n,true)) {
                std::fprintf(stderr,"Action %d failed at %d px (error %d)\n",n,size,error);
                return error;
            }
        }
    }
    int extras=0;
    for (int n=1;n<=pet::lastExtra;++n) if (pet::extraMenu[n]) ++extras;
    std::printf("PASS: %d PNGs, 4 sizes, %d menu actions, grounded stretch, shortcut validation\n",
                pet::poseCount,tc::actionCount+extras);
    return 0;
}

int main(int argc,const char **argv) {
    @autoreleasepool {
        if (argc==2&&!std::strcmp(argv[1],"--assets")) {
            for (auto name:pet::files) std::puts(name);
            return 0;
        }
        if (argc==2&&!std::strcmp(argv[1],"--check")) return runSmokeCheck();
        [NSApplication sharedApplication];
        TCApp * __attribute__((objc_precise_lifetime)) app=[TCApp new];
        NSApp.delegate=app;
        [NSApp run];
        return 0;
    }
}
