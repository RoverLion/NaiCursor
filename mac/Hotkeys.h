#pragma once
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include <array>
#include <cstdint>
#include "../src/animation_actions.h"

// Register only explicit accelerators. No system-wide keyboard event monitor.
namespace tc {
inline constexpr int actionCount = pet::actionCount;
static_assert(actionCount<=64);
using ActionMask=std::uint64_t;
inline constexpr UInt32 signature = 0x5441494C; // TAIL
inline NSString *actionName(int id) {
    return [NSString stringWithUTF8String:pet::actionName(id)];
}
inline NSArray<NSString *> *modLabels() {
    return @[@"关闭", @"⌃ ⇧", @"⌥ ⇧", @"⌘ ⇧", @"⌃ ⌥", @"⌘ ⌥", @"⌘ ⌃", @"⌃ ⌥ ⇧", @"⌘ ⌥ ⇧"];
}
inline constexpr UInt32 modifiers[] = {0, controlKey|shiftKey, optionKey|shiftKey,
    cmdKey|shiftKey, controlKey|optionKey, cmdKey|optionKey, cmdKey|controlKey,
    controlKey|optionKey|shiftKey, cmdKey|optionKey|shiftKey};
inline constexpr UInt32 codes[] = {
    kVK_ANSI_0, kVK_ANSI_1, kVK_ANSI_2, kVK_ANSI_3, kVK_ANSI_4, kVK_ANSI_5,
    kVK_ANSI_6, kVK_ANSI_7, kVK_ANSI_8, kVK_ANSI_9,
    kVK_ANSI_A, kVK_ANSI_B, kVK_ANSI_C, kVK_ANSI_D, kVK_ANSI_E, kVK_ANSI_F,
    kVK_ANSI_G, kVK_ANSI_H, kVK_ANSI_I, kVK_ANSI_J, kVK_ANSI_K, kVK_ANSI_L,
    kVK_ANSI_M, kVK_ANSI_N, kVK_ANSI_O, kVK_ANSI_P, kVK_ANSI_Q, kVK_ANSI_R,
    kVK_ANSI_S, kVK_ANSI_T, kVK_ANSI_U, kVK_ANSI_V, kVK_ANSI_W, kVK_ANSI_X,
    kVK_ANSI_Y, kVK_ANSI_Z
};
inline constexpr int keyCount = int(sizeof(codes)/sizeof(*codes));
inline constexpr int modCount = int(sizeof(modifiers)/sizeof(*modifiers));
inline NSString *keyLabel(int i) {
    return [@"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ" substringWithRange:NSMakeRange(i,1)];
}
struct Combo {
    int mod, key;
    bool valid() const { return mod>=0 && mod<modCount && key>=0 && key<keyCount; }
    NSString *description() const {
        return mod ? [NSString stringWithFormat:@"%@ %@", modLabels()[mod], keyLabel(key)] : @"";
    }
};
using Bindings = std::array<Combo, actionCount>;
inline constexpr Bindings defaults = []{
    Bindings b{};
    for(int i=0;i<4;++i)b[i]={1,i+1};
    return b;
}();
inline int conflict(const Bindings &map) {
    for (int i=0;i<actionCount;++i) {
        const auto &b=map[i];
        if (!b.valid()) return i;
        if (!b.mod) continue;
        for (int j=0;j<i;++j)
            if (map[j].mod==b.mod && map[j].key==b.key) return i;
    }
    return -1;
}
class Shortcuts {
    EventHotKeyRef refs[actionCount]{};
    EventHandlerRef handler=nullptr;
    ActionMask enabled=0;
    void releaseAll() {
        for (auto &ref:refs) {
            if (ref) UnregisterEventHotKey(ref);
            ref=nullptr;
        }
    }
    int bind(const Bindings &bindings) {
        int failed=-1;
        for (int i=0;i<actionCount;++i) {
            auto combo=bindings[i];
            if (!combo.mod || !(enabled&(ActionMask(1)<<i))) continue;
            EventHotKeyID hk{signature, UInt32(i+1)};
            if (!handler || RegisterEventHotKey(codes[combo.key],modifiers[combo.mod],hk,
                    GetApplicationEventTarget(),0,&refs[i])!=noErr) {
                refs[i]=nullptr;
                if (failed<0) failed=i;
            }
        }
        return failed;
    }
public:
    Bindings saved=defaults;
    void start(EventHandlerUPP callback, void *owner) {
        NSArray *stored=[NSUserDefaults.standardUserDefaults arrayForKey:@"Bindings"];
        if (stored.count==actionCount || stored.count==4) {
            Bindings candidate=defaults;
            for (int i=0;i<int(stored.count);++i) {
                if (![stored[i] isKindOfClass:NSNumber.class]) {candidate=defaults;break;}
                int v=[stored[i] intValue];
                candidate[i]={v/keyCount,v%keyCount};
            }
            if (conflict(candidate)<0) saved=candidate;
        }
        EventTypeSpec pressed{kEventClassKeyboard,kEventHotKeyPressed};
        InstallApplicationEventHandler(callback,1,&pressed,owner,&handler);
    }
    void enable(ActionMask mask) {
        if (mask==enabled) return;
        releaseAll();
        enabled=mask;
        bind(saved);
    }
    bool unavailable(int i) const { return (enabled&(ActionMask(1)<<i)) && saved[i].mod && !refs[i]; }
    NSString *apply(const Bindings &next) {
        int i=conflict(next);
        if (i>=0) return [NSString stringWithFormat:@"「%@」的组合重复，请重新选择。",actionName(i)];
        releaseAll();
        i=bind(next);
        if (i>=0) {
            releaseAll();
            bind(saved);
            return [NSString stringWithFormat:@"%@ 已被占用或不可用，请更换。",next[i].description()];
        }
        saved=next;
        NSMutableArray *values=[NSMutableArray array];
        for (auto combo:saved) [values addObject:@(combo.mod*keyCount+combo.key)];
        [NSUserDefaults.standardUserDefaults setObject:values forKey:@"Bindings"];
        return nil;
    }
    void stop() {
        releaseAll();
        if (handler) RemoveEventHandler(handler);
        handler=nullptr;
    }
};
}
