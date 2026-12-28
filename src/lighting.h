#pragma once
// TailCursor sprite lighting · Copyright (c) RoverLion
#include "motion.h"
#include <cstddef>

namespace pet {
namespace lighting {
struct RGB { float r,g,b; };
struct Light { RGB mid, sun, cream; };

// Rounded samples of the warm skin (midtones and highlights) and lit belly in
// each render sequence. Share anchors across adjacent keys so shadows from
// a moving arm or a folded torso cannot cause auto-exposure flicker.
inline constexpr Light standing{{219,168,74},{232,194,94},{234,208,170}};
// Idle through Jump and the stretch sequence already use the target palette.
inline constexpr bool needsCorrection(int pose){return pose>Jump && pose<=Doze4;}
inline constexpr Light source(int pose){
    if(!needsCorrection(pose))return standing;
    if(pose==Crouch)return {{205,160,78},{226,191,109},{213,186,152}};
    if(pose<=Land)return {{210,162,80},{228,189,106},{229,203,175}};
    if(pose<=Push4)return {{212,165,82},{229,192,108},{216,189,154}};
    if(pose<=LaughOpen)return {{205,155,74},{226,184,97},{225,199,166}};
    if(pose<=LaughFold)return {{196,148,72},{223,180,92},{225,199,166}};
    // The glance and Hold4 differ only inside the two irises.
    if(pose<=Glance || (pose>=Cheer1&&pose<=Hold4))
        return {{210,161,78},{229,186,102},{227,201,170}};
    if(pose==Guard || (pose>=Guard1&&pose<=Guard3))
        return {{207,160,76},{228,188,108},{225,198,166}};
    if(pose<=Lie4)return {{213,165,79},{229,187,102},{224,196,162}};
    if(pose<=Side)return {{208,160,78},{230,190,107},{230,204,174}};
    if(pose<=Finger8)return {{202,156,76},{227,187,109},{223,195,162}};
    if(pose<=Sway6)return {{197,152,80},{220,179,106},{221,195,168}};
    if(pose==Roar3||pose==Roar4)return {{194,149,78},{219,178,106},{222,196,171}};
    if(pose<=Roll4)return {{202,158,85},{223,182,109},{222,197,172}};
    if(pose<=Stride4)return {{208,163,81},{227,187,109},{223,198,171}};
    if(pose<=Drive4)return {{205,161,84},{227,188,112},{216,189,154}};
    if(pose<=Arc2)return {{204,160,81},{226,187,109},{222,196,171}};
    if(pose<=Return4)return {{199,157,81},{216,177,103},{217,191,163}};
    if(pose<=SitUp4)return {{203,161,85},{218,180,106},{217,192,166}};
    if(pose<=Bob6)return {{192,150,78},{212,173,99},{213,186,158}};
    if(pose<=Lower4)return {{211,166,95},{231,190,117},{222,195,166}};
    return {{216,171,97},{231,190,119},{222,195,166}};
}
inline float ramp(float v){
    v=std::clamp(v,0.f,1.f);
    return v*v*(3.f-2.f*v);
}
}

// Only at texture load, before blending, mirroring or rotating. The first
// atlas already has the lighting of Idle. Keep its decoded pixels untouched.
inline void lightPose(int pose,unsigned char* bgra,std::size_t pixelCount){
    if(!lighting::needsCorrection(pose))return;
    using namespace lighting;
    const Light src=source(pose);
    const float range=1.f/(src.sun.g-src.mid.g);
    for(auto p=bgra;pixelCount;--pixelCount,p+=4){
        const int a=p[3];
        if(!a || p[1]<=p[0])continue;
        const float scale=255.f/a;
        const float r=p[2]*scale, g=p[1]*scale, b=p[0]*scale;
        if(g>=r){
            // Restore the green ring, leaving the dark pupil and glint alone.
            const float iris=ramp((g-55.f)/75.f)*ramp((g-b-15.f)/28.f)/scale;
            p[2]=static_cast<unsigned char>(std::max(0,int(p[2]-13.f*iris+.5f)));
            p[1]=static_cast<unsigned char>(std::min(a,int(p[1]+12.f*iris+.5f)));
            continue;
        }
        // Feather the mask away from brown feet, eyelids, mouth and teeth.
        const float warm=ramp((r-130.f)/57.f)*ramp((r-g-3.f)/12.f)
                        *ramp((g-b-.29f*(r-b))/20.f);
        if(!warm)continue;
        const float skin=ramp((.68f*r-b)/(.2f*r));
        const float sun=std::clamp((g-src.mid.g)*range,0.f,1.25f);
        // Keep the shadow under the chin and arms as the lit side brightens.
        const float gain=warm*(.55f+.45f*ramp((g-108.f)/(src.mid.g-108.f)))/scale;
        auto shade=[&](int base,float mid,float high,float belly){
            const float yellow=mid+sun*(high-mid);
            const float lit=base+gain*(belly+skin*(yellow-belly));
            return static_cast<unsigned char>(std::clamp(int(lit+.5f),0,a));
        };
        p[2]=shade(p[2],standing.mid.r-src.mid.r,standing.sun.r-src.sun.r,standing.cream.r-src.cream.r);
        p[1]=shade(p[1],standing.mid.g-src.mid.g,standing.sun.g-src.sun.g,standing.cream.g-src.cream.g);
        p[0]=shade(p[0],standing.mid.b-src.mid.b,standing.sun.b-src.sun.b,standing.cream.b-src.cream.b);
    }
}
}
