#pragma once
#include "../src/motion.h"
#include "../src/pose_names.h"
#include "../src/lighting.h"
#import <AppKit/AppKit.h>
#import <ImageIO/ImageIO.h>
#include <array>
#include <vector>

namespace tc {
inline NSString *builtIn() {
    return [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"Characters/Nailoong"];
}
inline NSString *customFolder() {
    NSString *base=NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,NSUserDomainMask,YES).firstObject;
    return [base stringByAppendingPathComponent:@"TailCursor/Characters"];
}
inline NSString *packPath(NSString *name) {
    if ([name isEqualToString:@"Nailoong"]) return builtIn();
    if (!name.length || [name hasPrefix:@"."] || ![name isEqualToString:name.lastPathComponent]) return nil;
    return [customFolder() stringByAppendingPathComponent:name];
}

// The source images are downsampled once. The shared animation clock works in
// points, while these small offscreen bitmaps keep 2x detail on Retina screens.
class Sprites {
    using Buffer=std::vector<unsigned char>;
    std::array<CGImageRef,pet::poseCount> frames{};
    CGContextRef context=nullptr;
    Buffer pixels,source,turnSource;
    pet::View last{};
    bool ready=false;
    int span=0,side=0;
    // Decode once into the renderer's premultiplied BGRA format. Drawing
    // at native dimensions with an identity transform preserves orientation.
    bool lightFrame(int pose) {
        auto &frame=frames[pose];
        const size_t w=CGImageGetWidth(frame),h=CGImageGetHeight(frame);
        auto bitmap=CGBitmapContextCreate(nullptr,w,h,8,w*4,CGBitmapContextGetColorSpace(context),
                                          CGBitmapContextGetBitmapInfo(context));
        if (!bitmap) return false;
        CGContextSetBlendMode(bitmap,kCGBlendModeCopy);
        CGContextDrawImage(bitmap,CGRectMake(0,0,w,h),frame);
        CGContextFlush(bitmap);
        auto bgra=static_cast<unsigned char *>(CGBitmapContextGetData(bitmap));
        pet::lightPose(pose,bgra,w*h);
        auto lit=CGBitmapContextCreateImage(bitmap);
        CGContextRelease(bitmap);
        if (!lit) return false;
        CGImageRelease(frame);
        frame=lit;
        return true;
    }
    int resolve(int pose) const {
        if (pose<0 || pose>=int(frames.size())) return 0;
        if (frames[pose]) return pose;
        if (pose>=pet::Push1 && pose<=pet::Push4) pose=pet::Grab;
        else if (pose==pet::Crouch || pose==pet::Slide) pose=pet::Sit;
        else if (pose==pet::Launch) pose=pet::Jump;
        else return 0;
        return frames[pose] ? pose : 0;
    }
    void blend(const Buffer &from,unsigned amount) {
        if (amount==255 || from.empty()) return;
        for (size_t i=0;i<pixels.size();++i)
            pixels[i]=static_cast<unsigned char>((from[i]*(255-amount)+pixels[i]*amount+127)/255);
    }
public:
    Sprites()=default;
    Sprites(const Sprites &)=delete;
    Sprites &operator=(const Sprites &)=delete;
    ~Sprites() {
        if (context) CGContextRelease(context);
        for (auto frame:frames) if (frame) CGImageRelease(frame);
    }
    bool has(int first,int end) const {
        for (int i=first;i<=end;++i) if (!frames[i]) return false;
        return true;
    }
    bool complete() const {return has(0,int(frames.size())-1);}
    void configure(pet::Motion &motion) const {
        motion.setIdlePacks(has(pet::Grin,pet::LaughFold)&&has(pet::Slap,pet::Side),has(pet::Stare,pet::Glance));
        motion.setExtras(has(pet::Guard,pet::Guard),has(pet::Sit1,pet::Lie4),has(pet::Hear1,pet::Hear4));
        motion.setArms(has(pet::Cheer1,pet::Hold4));
        motion.setExpanded(has(pet::Idle,pet::Arc2),has(pet::Return1,pet::Bob6),
                           has(pet::Lower1,pet::Doze4));
        motion.enableStretch(has(pet::Stretch1,pet::Stretch13));
        motion.enableExtras(complete());
    }
    bool load(NSString *folder,int size) {
        if (!folder.length) return false;
        side=size*2;
        span=side*3/2;
        pixels.resize(span*span*4);
        auto rgb=CGColorSpaceCreateDeviceRGB();
        if (!rgb) return false;
        context=CGBitmapContextCreate(pixels.data(),span,span,8,span*4,rgb,
            CGBitmapInfo(kCGImageAlphaPremultipliedFirst)|kCGBitmapByteOrder32Little);
        CGColorSpaceRelease(rgb);
        if (!context) return false;
        const bool calibrate=[folder isEqualToString:builtIn()];
        auto options=@{(__bridge NSString *)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
                       (__bridge NSString *)kCGImageSourceThumbnailMaxPixelSize:@(side),
                       (__bridge NSString *)kCGImageSourceShouldCacheImmediately:@YES};
        for (size_t i=0;i<frames.size();++i) {
            @autoreleasepool {
                auto path=[folder stringByAppendingPathComponent:[NSString stringWithUTF8String:pet::files[i]]];
                auto url=[NSURL fileURLWithPath:path];
                auto image=CGImageSourceCreateWithURL((__bridge CFURLRef)url,nullptr);
                if (image) {
                    if (CGImageSourceGetCount(image)>0)
                        frames[i]=CGImageSourceCreateThumbnailAtIndex(image,0,(__bridge CFDictionaryRef)options);
                    CFRelease(image);
                }
                if (!i&&!frames[0]) return false;
                if (calibrate && pet::lighting::needsCorrection(int(i)) && frames[i] && !lightFrame(int(i))) return false;
            }
        }
        return true;
    }
    int extent() const {return span/2;}
    bool changed(const pet::View &v) const {
        return !ready||v.pose!=last.pose||v.mix!=last.mix||v.turn!=last.turn||
            v.mirror!=last.mirror||v.angle!=last.angle||(v.mix<255&&v.prev!=last.prev);
    }
    // Draw in premultiplied space. A new pose or a reversed turn starts
    // from the actual last composite even when the previous one is unfinished.
    CGImageRef render(const pet::View &v) {
        if (ready && v.mix<255 && (v.pose!=last.pose || v.prev!=last.prev || v.mix<last.mix))
            source=pixels;
        if (ready && v.turn<255 && v.mirror!=last.mirror) turnSource=pixels;
        CGImageRef sprite=frames[resolve(v.pose)];
        const CGFloat w=CGImageGetWidth(sprite),h=CGImageGetHeight(sprite);
        const CGFloat scale=side/std::max(w,h);
        CGContextClearRect(context,CGRectMake(0,0,span,span));
        CGContextSaveGState(context);
        CGContextTranslateCTM(context,span*.5,span*.5);
        CGContextRotateCTM(context,-v.angle*M_PI/180.);
        CGContextScaleCTM(context,v.mirror?-scale:scale,scale);
        CGContextDrawImage(context,CGRectMake(-w*.5,-h*.5,w,h),sprite);
        CGContextRestoreGState(context);
        CGContextFlush(context);
        blend(source,v.mix);
        blend(turnSource,v.turn);
        ready=true;
        last=v;
        // The bitmap context wraps reusable pixels. Copy the small result to
        // keep AppKit's deferred redraw independent of the next animation tick.
        CFDataRef data=CFDataCreate(nullptr,pixels.data(),pixels.size());
        CGDataProviderRef provider=CGDataProviderCreateWithCFData(data);
        CGImageRef result=CGImageCreate(span,span,8,32,span*4,CGBitmapContextGetColorSpace(context),
            CGBitmapContextGetBitmapInfo(context),provider,nullptr,true,kCGRenderingIntentDefault);
        CGDataProviderRelease(provider);
        CFRelease(data);
        return result;
    }
};
}
