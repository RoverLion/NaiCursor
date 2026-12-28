#pragma once
// TailCursor software by RoverLion · https://github.com/RoverLion/TailCursor
// One passive, reproducible project ID in read-only data. No user/build IDs.
// Include only from the program entry point. See tools/check_origin.py.
#if defined(_MSC_VER)
#pragma comment(linker, "/include:TailCursorProjectId")
#endif
extern "C" {
#if defined(__APPLE__)
__attribute__((used))
#endif
extern const unsigned char TailCursorProjectId[16] = {
    0xbb,0x3a,0xfa,0xaf,0x1b,0x3d,0x57,0x6c,
    0xbd,0xe6,0x27,0x2c,0x31,0xd0,0x90,0xee
};
}
