#pragma once
#import "Hotkeys.h"

@interface TCSettings : NSObject <NSTableViewDataSource,NSTableViewDelegate>
- (void)show:(tc::Shortcuts *)keys;
@end

@implementation TCSettings {
    NSPanel *_panel;
    NSTableView *_table;
    NSPopUpButton *_mods,*_keys;
    NSTextField *_footer,*_selectedTitle;
    NSMutableArray<NSNumber *> *_rows;
    tc::Bindings _draft;
    tc::Shortcuts *_shortcuts;
    int _selected;
    BOOL _filling;
}
- (NSTextField *)label:(NSString *)value frame:(NSRect)frame {
    NSTextField *field=[NSTextField labelWithString:value];
    field.frame=frame;[_panel.contentView addSubview:field];return field;
}
- (NSButton *)button:(NSString *)title action:(SEL)selector at:(CGFloat)x width:(CGFloat)width y:(CGFloat)y {
    NSButton *button=[NSButton buttonWithTitle:title target:self action:selector];
    button.frame=NSMakeRect(x,y,width,32);
    [_panel.contentView addSubview:button];return button;
}
- (void)create {
    _panel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,540,408)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable
        backing:NSBackingStoreBuffered defer:NO];
    _panel.title=@"奶蛙小精灵（鼠标伴侣） · 快捷键";
    _panel.releasedWhenClosed=NO;_panel.hidesOnDeactivate=NO;[_panel center];
    NSTextField *title=[self label:@"动作快捷键" frame:NSMakeRect(20,373,300,25)];
    title.font=[NSFont boldSystemFontOfSize:17];
    [self label:@"选择动作后设置组合键，关闭可停用。" frame:NSMakeRect(20,346,390,20)]
        .textColor=NSColor.secondaryLabelColor;
    _rows=[NSMutableArray array];
    for(int i=0;i<tc::actionCount;++i)if(pet::hasAction(i))[_rows addObject:@(i)];
    NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(20,91,302,245)];
    scroll.hasVerticalScroller=YES;scroll.borderType=NSBezelBorder;
    _table=[[NSTableView alloc] initWithFrame:scroll.bounds];
    for(NSString *id in @[@"动作",@"快捷键"]){
        NSTableColumn *col=[[NSTableColumn alloc] initWithIdentifier:id];
        col.title=id;col.width=[id isEqualToString:@"动作"]?165:125;
        col.editable=NO;
        [_table addTableColumn:col];
    }
    _table.allowsMultipleSelection=NO;_table.allowsEmptySelection=NO;
    _table.dataSource=self;_table.delegate=self;
    scroll.documentView=_table;[_panel.contentView addSubview:scroll];
    _selectedTitle=[self label:@"" frame:NSMakeRect(338,303,184,32)];
    _selectedTitle.font=[NSFont boldSystemFontOfSize:13];
    [self label:@"修饰键" frame:NSMakeRect(338,270,100,18)];
    _mods=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(334,239,186,28) pullsDown:NO];
    [_mods addItemsWithTitles:tc::modLabels()];
    [self label:@"按键" frame:NSMakeRect(338,207,100,18)];
    _keys=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(334,176,186,28) pullsDown:NO];
    for(int k=0;k<tc::keyCount;++k)[_keys addItemWithTitle:tc::keyLabel(k)];
    for(NSPopUpButton *p in @[_mods,_keys]){
        p.target=self;p.action=@selector(changed:);[_panel.contentView addSubview:p];
    }
    [self button:@"清除快捷键" action:@selector(clear:) at:335 width:150 y:132];
    _footer=[self label:@"" frame:NSMakeRect(20,59,500,25)];
    _footer.font=[NSFont systemFontOfSize:12];
    [self button:@"恢复默认" action:@selector(reset:) at:14 width:94 y:12];
    [self button:@"取消" action:@selector(cancel:) at:342 width:82 y:12].keyEquivalent=@"\e";
    [self button:@"保存" action:@selector(save:) at:436 width:88 y:12].keyEquivalent=@"\r";
}
- (NSInteger)numberOfRowsInTableView:(NSTableView *)table {return _rows.count;}
- (id)tableView:(NSTableView *)table objectValueForTableColumn:(NSTableColumn *)col row:(NSInteger)row {
    int i=_rows[row].intValue;
    if([col.identifier isEqualToString:@"动作"])return tc::actionName(i);
    NSString *s=_draft[i].description();return s.length?s:@"未设置";
}
- (void)tableViewSelectionDidChange:(NSNotification *)note {
    NSInteger row=_table.selectedRow;if(row<0||row>=NSInteger(_rows.count))return;
    _selected=_rows[row].intValue;_filling=YES;
    _selectedTitle.stringValue=tc::actionName(_selected);
    [_mods selectItemAtIndex:_draft[_selected].mod];
    [_keys selectItemAtIndex:_draft[_selected].key];
    _keys.enabled=_draft[_selected].mod!=0;_filling=NO;
}
- (void)changed:(id)sender {
    if(_filling)return;
    _draft[_selected]={int(_mods.indexOfSelectedItem),int(_keys.indexOfSelectedItem)};
    _keys.enabled=_draft[_selected].mod!=0;
    NSInteger row=_table.selectedRow;
    if(row>=0)[_table reloadDataForRowIndexes:[NSIndexSet indexSetWithIndex:row]
        columnIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0,2)]];
    _footer.textColor=NSColor.secondaryLabelColor;
    _footer.stringValue=@"快捷键在其他应用中也可使用。";
}
- (void)show:(tc::Shortcuts *)keys {
    _shortcuts=keys;if(!_panel)[self create];
    if(!_panel.visible){
        _draft=keys->saved;[_table reloadData];
        [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
        [self tableViewSelectionDidChange:nil];[self changed:nil];
        for(int i=0;i<tc::actionCount;++i)if(keys->unavailable(i)){
            _footer.textColor=NSColor.systemRedColor;
            _footer.stringValue=[NSString stringWithFormat:@"「%@」快捷键不可用，请更换。",tc::actionName(i)];break;
        }
    }
    [NSApp activateIgnoringOtherApps:YES];[_panel makeKeyAndOrderFront:nil];
}
- (void)reset:(id)sender {
    _draft=tc::defaults;[_table reloadData];[self tableViewSelectionDidChange:nil];[self changed:nil];
}
- (void)clear:(id)sender {[_mods selectItemAtIndex:0];[self changed:sender];}
- (void)cancel:(id)sender {[_panel close];}
- (void)save:(id)sender {
    NSString *error=_shortcuts->apply(_draft);
    if(error){_footer.textColor=NSColor.systemRedColor;_footer.stringValue=error;NSBeep();}
    else [_panel close];
}
@end
