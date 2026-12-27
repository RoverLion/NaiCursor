#pragma once
#import "Hotkeys.h"

@interface TCSettings : NSObject
- (void)show:(tc::Shortcuts *)keys;
@end

@implementation TCSettings {
    NSPanel *_panel;
    NSPopUpButton *_mods[tc::actionCount], *_keys[tc::actionCount];
    NSTextField *_footer;
    tc::Shortcuts *_shortcuts;
}
- (NSTextField *)label:(NSString *)value frame:(NSRect)frame {
    NSTextField *field=[NSTextField labelWithString:value];
    field.frame=frame;
    [_panel.contentView addSubview:field];
    return field;
}
- (NSButton *)button:(NSString *)title action:(SEL)selector at:(CGFloat)x width:(CGFloat)width {
    NSButton *button=[NSButton buttonWithTitle:title target:self action:selector];
    button.frame=NSMakeRect(x,12,width,32);
    [_panel.contentView addSubview:button];
    return button;
}
- (void)create {
    NSWindowStyleMask style=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable;
    _panel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,400,318) styleMask:style
        backing:NSBackingStoreBuffered defer:NO];
    _panel.title=@"奶蛙小精灵（鼠标伴侣） · 快捷键";
    _panel.releasedWhenClosed=NO;
    _panel.hidesOnDeactivate=NO;
    _panel.acceptsMouseMovedEvents=YES;
    [_panel center];
    NSTextField *title=[self label:@"动作快捷键" frame:NSMakeRect(22,274,350,24)];
    title.font=[NSFont boldSystemFontOfSize:17];
    NSTextField *hint=[self label:@"在其他应用中也可使用。选「关闭」可停用单项。" frame:NSMakeRect(22,248,360,22)];
    hint.textColor=NSColor.secondaryLabelColor;
    for (int i=0;i<tc::actionCount;++i) {
        const int y=208-38*i;
        NSString *name=tc::actionName(i);
        [self label:name frame:NSMakeRect(22,y+3,148,20)];
        NSPopUpButton *mods=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(182,y,116,26) pullsDown:NO];
        [mods addItemsWithTitles:tc::modLabels()];
        mods.accessibilityLabel=[name stringByAppendingString:@"的修饰键"];
        mods.tag=i; mods.target=self; mods.action=@selector(changed:);
        [_panel.contentView addSubview:mods];
        _mods[i]=mods;
        NSPopUpButton *keys=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(307,y,72,26) pullsDown:NO];
        for (int k=0;k<tc::keyCount;++k) [keys addItemWithTitle:tc::keyLabel(k)];
        keys.accessibilityLabel=[name stringByAppendingString:@"的按键"];
        keys.tag=i; keys.target=self; keys.action=@selector(changed:);
        [_panel.contentView addSubview:keys];
        _keys[i]=keys;
    }
    _footer=[self label:@"" frame:NSMakeRect(22,62,360,24)];
    _footer.font=[NSFont systemFontOfSize:12];
    [self button:@"恢复默认" action:@selector(reset:) at:14 width:94];
    [self button:@"取消" action:@selector(cancel:) at:213 width:82].keyEquivalent=@"\e";
    [self button:@"保存" action:@selector(save:) at:298 width:88].keyEquivalent=@"\r";
}
- (void)changed:(NSPopUpButton *)sender {
    if (sender) _keys[sender.tag].enabled=_mods[sender.tag].indexOfSelectedItem!=0;
    _footer.textColor=NSColor.secondaryLabelColor;
    _footer.stringValue=@"⌃ Control      ⇧ Shift      ⌥ Option      ⌘ Command";
}
- (void)fill:(const tc::Bindings &)values {
    for (int i=0;i<tc::actionCount;++i) {
        [_mods[i] selectItemAtIndex:values[i].mod];
        [_keys[i] selectItemAtIndex:values[i].key];
        _keys[i].enabled=values[i].mod!=0;
    }
    [self changed:nil];
}
- (void)show:(tc::Shortcuts *)keys {
    _shortcuts=keys;
    if (!_panel) [self create];
    if (!_panel.visible) {
        [self fill:keys->saved];
        for (int i=0;i<tc::actionCount;++i) if (keys->unavailable(i)) {
            _footer.textColor=NSColor.systemRedColor;
            _footer.stringValue=[NSString stringWithFormat:@"「%@」快捷键不可用，请更换。",tc::actionName(i)];
            break;
        }
    }
    [NSApp activateIgnoringOtherApps:YES];
    [_panel makeKeyAndOrderFront:nil];
}
- (void)reset:(id)sender {[self fill:tc::defaults];}
- (void)cancel:(id)sender {[_panel close];}
- (void)save:(id)sender {
    tc::Bindings next{};
    for (int i=0;i<tc::actionCount;++i)
        next[i]={int(_mods[i].indexOfSelectedItem),int(_keys[i].indexOfSelectedItem)};
    NSString *error=_shortcuts->apply(next);
    if (error) {
        _footer.textColor=NSColor.systemRedColor;
        _footer.stringValue=error;
        NSBeep();
    } else [_panel close];
}
@end
