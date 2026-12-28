#pragma once
#include "pose_names.h"
#include "extra_poses.h"

namespace pet {
enum Pose { Idle, Step1, Step2, Step3, Step4, Tap, Grab, Call, Sit, Sleep, Dizzy, Jump,
            Crouch, Launch, Slide, Land, Push1, Push2, Push3, Push4, Grin, Chuckle,
            LaughUp, LaughPeak, LaughBack, LaughOpen, LaughForward, LaughFold,
            Stare, Peek, SideEye, Glance, Guard, Sit1,Sit2,Sit3,Sit4,Lie1,Lie2,Lie3,Lie4,
            Hear1,Hear2,Hear3,Hear4,Slap,Temples,Crown,Fold,Stagger,Topple,Back,Side,
            Cheer1,Cheer2,Cheer3,Cheer4,Hold1,Hold2,Hold3,Hold4,
            Guard1,Guard2,Guard3,
            Finger1,Finger2,Finger3,Finger4,Finger5,Finger6,Finger7,Finger8,
            Sway1,Sway2,Sway3,Sway4,Sway5,Sway6,
            Roar1,Roar2,Roar3,Roar4,
            Roll1,Roll2,Roll3,Roll4,
            Stride1,Stride2,Stride3,Stride4,
            Drive1,Drive2,Drive3,Drive4,
            Strike1,Strike2,
            Arc1,Arc2,Return1,Return2,Return3,Return4,
            SitUp1,SitUp2,SitUp3,SitUp4,Bob1,Bob2,Bob3,Bob4,Bob5,Bob6,
            Lower1,Lower2,Lower3,Lower4,Reach1,Reach2,Reach3,Reach4,Doze1,Doze2,Doze3,Doze4,
            Stretch1,Stretch2,Stretch3,Stretch4,Stretch5,Stretch6,Stretch7,
            Stretch8,Stretch9,Stretch10,Stretch11,Stretch12,Stretch13 };
static_assert(Stretch13+1==137 && ExtraPoseEnd==poseCount);
}
