#pragma once
#import <CoreAudio/CoreAudio.h>
#include <vector>

// Keep all listener registration, device changes, and UI work on the same queue.
namespace tc {
class Volume {
    AudioDeviceID output=kAudioObjectUnknown;
    const AudioObjectPropertyAddress systemDefault{
        kAudioHardwarePropertyDefaultOutputDevice,kAudioObjectPropertyScopeGlobal,0};
    AudioObjectPropertyListenerBlock switched=nil,changed=nil;
    std::vector<AudioObjectPropertyAddress> addresses;
    void detach() {
        for (auto &address:addresses)
            AudioObjectRemovePropertyListenerBlock(output,&address,dispatch_get_main_queue(),changed);
        addresses.clear();
        output=kAudioObjectUnknown;
    }
public:
    void refresh() {
        detach();
        if (!changed) return;
        UInt32 n=sizeof(output);
        if (AudioObjectGetPropertyData(kAudioObjectSystemObject,&systemDefault,0,nullptr,&n,&output)!=noErr ||
            output==kAudioObjectUnknown) return;
        // A device may expose a single output scalar or independent L/R channels.
        for (UInt32 channel=0;channel<=2;++channel) {
            AudioObjectPropertyAddress address{
                kAudioDevicePropertyVolumeScalar,kAudioDevicePropertyScopeOutput,channel};
            if (AudioObjectHasProperty(output,&address) &&
                AudioObjectAddPropertyListenerBlock(output,&address,dispatch_get_main_queue(),changed)==noErr) {
                addresses.push_back(address);
                if (!channel) break;
            }
        }
        AudioObjectPropertyAddress mute{kAudioDevicePropertyMute,kAudioDevicePropertyScopeOutput,0};
        if (AudioObjectHasProperty(output,&mute) &&
            AudioObjectAddPropertyListenerBlock(output,&mute,dispatch_get_main_queue(),changed)==noErr)
            addresses.push_back(mute);
    }
    void stop() {
        if (!switched) return;
        detach();
        AudioObjectRemovePropertyListenerBlock(kAudioObjectSystemObject,&systemDefault,dispatch_get_main_queue(),switched);
        switched=nil;
        changed=nil;
    }
    void start(AudioObjectPropertyListenerBlock first, AudioObjectPropertyListenerBlock second) {
        stop();
        switched=[first copy];
        changed=[second copy];
        AudioObjectAddPropertyListenerBlock(kAudioObjectSystemObject,&systemDefault,dispatch_get_main_queue(),switched);
        refresh();
    }
};
}
