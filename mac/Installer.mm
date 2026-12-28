#import <AppKit/AppKit.h>
#import <Security/Security.h>
#include <sys/stat.h>
#include <stdio.h>
#include <cerrno>
#include <cstring>

namespace {
NSString *const identifier=@"com.roverlion.tailcursor";
NSString *const bundle=@"TailCursor.app";

NSURL *appAt(NSURL *folder) {
    return [folder URLByAppendingPathComponent:bundle isDirectory:YES];
}

bool isPet(NSURL *app) {
    NSString *contents=[app.path stringByAppendingPathComponent:@"Contents"];
    NSDictionary *info=[NSDictionary dictionaryWithContentsOfFile:
        [contents stringByAppendingPathComponent:@"Info.plist"]];
    return [info[@"CFBundleIdentifier"] isEqual:identifier] &&
        [info[@"CFBundleExecutable"] isEqual:@"TailCursor"] &&
        [info[@"CFBundlePackageType"] isEqual:@"APPL"] &&
        [NSFileManager.defaultManager isExecutableFileAtPath:
            [contents stringByAppendingPathComponent:@"MacOS/TailCursor"]];
}

// Check the staged copy, including its sealed resources, before touching the
// previous installation. This is an integrity check, not a Gatekeeper override.
bool intact(NSURL *app) {
    if (!isPet(app)) return false;
    SecStaticCodeRef code=nullptr;
    if (SecStaticCodeCreateWithPath((__bridge CFURLRef)app,kSecCSDefaultFlags,&code)!=errSecSuccess)
        return false;
    OSStatus result=SecStaticCodeCheckValidity(code,kSecCSStrictValidate|kSecCSCheckAllArchitectures,nullptr);
    CFRelease(code);
    return result==errSecSuccess;
}

// Keep the scratch folder on the destination volume so installation is a
// single filesystem operation. An unsuccessful swap leaves the original intact.
NSString *install(NSURL *payload, NSURL *folder, bool update) {
    NSFileManager *fm=NSFileManager.defaultManager;
    NSError *error=nil;
    if (![fm createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:&error])
        return error.localizedDescription;
    // lstat must see the final component without a trailing slash, including
    // when it is a symbolic link to a valid installation.
    NSString *target=[folder.path stringByAppendingPathComponent:bundle];
    struct stat old{};
    if (lstat(target.fileSystemRepresentation,&old)==0) {
        if (!update || !S_ISDIR(old.st_mode) || !isPet(appAt(folder)))
            return @"所选文件夹已有同名项目。请选择其他文件夹，原文件将保留。";
    } else if (errno!=ENOENT || update) {
        return @"安装位置已更改或无法访问，请重新选择。";
    }
    NSString *name=[@".TailCursor-" stringByAppendingString:NSUUID.UUID.UUIDString];
    NSURL *scratch=[folder URLByAppendingPathComponent:name isDirectory:YES];
    if (![fm createDirectoryAtURL:scratch withIntermediateDirectories:NO
                      attributes:@{NSFilePosixPermissions:@(0700)} error:&error])
        return error.localizedDescription;
    NSURL *staged=appAt(scratch);
    NSString *failure=nil;
    struct stat current{};
    if (![fm copyItemAtURL:payload toURL:staged error:&error]) {
        failure=error.localizedDescription;
    } else if (!intact(staged)) {
        failure=@"应用文件不完整，请重新下载安装包。";
    } else if (update && (lstat(target.fileSystemRepresentation,&current)!=0 ||
                          current.st_dev!=old.st_dev || current.st_ino!=old.st_ino)) {
        failure=@"安装期间目标文件发生了变化，请重试。";
    } else if (renamex_np(staged.path.fileSystemRepresentation,target.fileSystemRepresentation,
                          update?RENAME_SWAP:RENAME_EXCL)!=0) {
        failure=@"无法写入所选位置，请选择有写入权限的本地文件夹。";
    }
    // Only our private staging folder is removed, never the selected folder.
    [fm removeItemAtURL:scratch error:nullptr];
    return failure;
}

void notice(NSString *title, NSString *detail) {
    NSAlert *alert=[NSAlert new];
    alert.messageText=title;
    alert.informativeText=detail;
    [alert addButtonWithTitle:@"好"];
    [alert runModal];
}

void setup(NSURL *payload) {
    NSURL *folder=[NSFileManager.defaultManager.homeDirectoryForCurrentUser
        URLByAppendingPathComponent:@"Applications" isDirectory:YES];
    NSString *version=[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    NSButton *launch=[NSButton checkboxWithTitle:@"安装后打开奶蛙小精灵" target:nil action:nullptr];
    launch.state=NSControlStateValueOn;
    [launch sizeToFit];
    for (;;) {
        NSURL *target=appAt(folder);
        bool update=isPet(target);
        NSAlert *prompt=[NSAlert new];
        prompt.messageText=update?@"更新奶蛙小精灵":@"安装奶蛙小精灵";
        prompt.informativeText=[NSString stringWithFormat:@"版本 %@\n%@\n%@",
            version,update?@"将替换以下应用，保留个人设置和自定义角色。":@"将安装到以下位置",
            target.path.stringByAbbreviatingWithTildeInPath];
        prompt.accessoryView=launch;
        [prompt addButtonWithTitle:update?@"更新":@"安装"];
        [prompt addButtonWithTitle:@"更改位置…"];
        [prompt addButtonWithTitle:@"取消"].keyEquivalent=@"\e";
        NSModalResponse action=[prompt runModal];
        if (action==NSAlertSecondButtonReturn) {
            NSOpenPanel *panel=[NSOpenPanel openPanel];
            panel.canChooseDirectories=YES;
            panel.canChooseFiles=NO;
            panel.canCreateDirectories=YES;
            panel.allowsMultipleSelection=NO;
            panel.directoryURL=folder;
            panel.prompt=@"选择文件夹";
            if ([panel runModal]==NSModalResponseOK) folder=panel.URL;
            continue;
        }
        if (action!=NSAlertFirstButtonReturn) return;
        if ([NSRunningApplication runningApplicationsWithBundleIdentifier:identifier].count) {
            notice(@"请先退出奶蛙小精灵",@"点按菜单栏中的奶蛙头像，选择「退出」，再回来继续安装。");
            continue;
        }
        NSString *failure=install(payload,folder,update);
        if (failure) {
            notice(@"未能完成安装",failure);
            continue;
        }
        if (launch.state==NSControlStateValueOn && [NSWorkspace.sharedWorkspace openURL:target]) return;
        notice(@"已安装奶蛙小精灵",target.path);
        [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[target]];
        return;
    }
}

// Run entirely inside a private temporary directory. No graphical session,
// application launch or write to the user's Applications folder is needed.
int check(NSURL *payload, NSURL *root) {
    NSFileManager *fm=NSFileManager.defaultManager;
    NSURL *folder=[root URLByAppendingPathComponent:@"Applications" isDirectory:YES];
    NSURL *custom=[root URLByAppendingPathComponent:@"自选目录 01" isDirectory:YES];
    NSURL *missing=[root URLByAppendingPathComponent:@"missing.app"];
    if (install(payload,folder,false) || !intact(appAt(folder))) return 2;
    if (install(payload,custom,false) || !intact(appAt(custom))) return 3;
    if (install(payload,custom,true) || !intact(appAt(custom))) return 4;
    if (!install(missing,custom,true) || !intact(appAt(custom))) return 5;
    NSURL *taken=[root URLByAppendingPathComponent:bundle isDirectory:NO];
    NSData *sentinel=[@"keep" dataUsingEncoding:NSUTF8StringEncoding];
    if (![sentinel writeToURL:taken atomically:YES] || !install(payload,root,true) ||
        ![sentinel isEqual:[NSData dataWithContentsOfURL:taken]]) return 6;
    if (![fm removeItemAtURL:taken error:nullptr] ||
        ![fm createSymbolicLinkAtURL:taken withDestinationURL:appAt(folder) error:nullptr] ||
        !install(payload,root,true) || !intact(appAt(folder))) return 7;
    puts("PASS: install, custom path, upgrade, failed upgrade, name and link collision");
    return 0;
}
}

int main(int argc, const char **argv) {
    @autoreleasepool {
        NSURL *payload=appAt([NSBundle.mainBundle.bundleURL
            URLByAppendingPathComponent:@"Contents/Helpers" isDirectory:YES]);
        if (argc==2 && !std::strcmp(argv[1],"--check")) {
            NSFileManager *fm=NSFileManager.defaultManager;
            NSURL *root=[[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES]
                URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
            if (![fm createDirectoryAtURL:root withIntermediateDirectories:NO
                              attributes:@{NSFilePosixPermissions:@(0700)} error:nullptr]) return 1;
            int result=check(payload,root);
            [fm removeItemAtURL:root error:nullptr];
            return result;
        }
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp finishLaunching];
        [NSApp activateIgnoringOtherApps:YES];
        setup(payload);
        return 0;
    }
}
