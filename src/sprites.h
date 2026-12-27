#pragma once

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

// Call on the UI thread, after initializing COM. The window must use WS_EX_LAYERED.
class Sprites {
    using Pixel = std::uint32_t;
    using Frame = std::vector<Pixel>;
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;

    struct Set {
        std::array<Frame, 61> frames;
        Frame scratch, interrupted, turnSource;
        bool continuing=false;
        int side = 0, extent = 0;
        HDC dc = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ original = nullptr;
        Pixel* surface = nullptr;
        HWND painted = nullptr;
        int lastPose = 0, lastPrev = 0, lastAngle = 0;
        bool lastMirror = false;
        BYTE lastOpacity = 0, lastMix = 255, lastTurn = 255;

        int resolve(int pose) const {
            if (pose < 0 || static_cast<size_t>(pose) >= frames.size()) return 0;
            if (!frames[pose].empty()) return pose;
            // Reuse the closest available pose from older character packs.
            if (pose == 12 || pose == 14) pose = 8;
            else if (pose == 13 || pose == 32) pose = 11;
            else if (pose >= 16 && pose <= 19) pose = 6;
            else if (pose >= 33 && pose <= 36) pose = 8;
            else if (pose >= 37 && pose <= 40) pose = 9;
            else if (pose >= 45 && pose <= 52) pose = pose < 49 ? 23 : 8;
            else if (pose >= 53 && pose <= 56) pose = 7;
            else if (pose >= 57 && pose <= 60) pose = 28;
            else return 0;
            return frames[pose].empty() ? 0 : pose;
        }

        ~Set() {
            if (original) SelectObject(dc, original);
            if (bitmap) DeleteObject(bitmap);
            if (dc) DeleteDC(dc);
        }

        bool allocate(int px) {
            side = px;
            // Leave room for rotation. Matching parity keeps unrotated pixels aligned.
            extent = static_cast<int>(std::ceil(std::sqrt(2.0) * px)) + 2;
            extent += (extent - px) & 1;
            dc = CreateCompatibleDC(nullptr);
            if (!dc) return false;
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = extent;
            info.bmiHeader.biHeight = -extent;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            void* bits = nullptr;
            bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!bitmap || !bits) return false;
            surface = static_cast<Pixel*>(bits);
            original = SelectObject(dc, bitmap);
            return original != nullptr;
        }
    };

    std::unique_ptr<Set> current;

    static bool decode(IWICImagingFactory* factory, const std::wstring& path,
                       int px, Frame& target) {
        Ptr<IWICBitmapDecoder> decoder;
        Ptr<IWICBitmapFrameDecode> image;
        GUID format{};
        UINT w = 0, h = 0;
        if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                WICDecodeMetadataCacheOnDemand, &decoder)) ||
            FAILED(decoder->GetContainerFormat(&format)) || format != GUID_ContainerFormatPng ||
            FAILED(decoder->GetFrame(0, &image)) || FAILED(image->GetSize(&w, &h)) ||
            !w || !h || w > 4096 || h > 4096) return false;

        const double ratio = static_cast<double>(px) / (std::max)(w, h);
        const int width = (std::max)(1, static_cast<int>(w * ratio + 0.5));
        const int height = (std::max)(1, static_cast<int>(h * ratio + 0.5));
        Ptr<IWICFormatConverter> converter;
        Ptr<IWICBitmapScaler> scaler;
        // Premultiply before filtering to avoid colour fringes at translucent edges.
        if (FAILED(factory->CreateFormatConverter(&converter)) ||
            FAILED(converter->Initialize(image.Get(), GUID_WICPixelFormat32bppPBGRA,
                WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) ||
            FAILED(factory->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(converter.Get(), width, height,
                ratio < 1.0 ? WICBitmapInterpolationModeFant : WICBitmapInterpolationModeLinear)))
            return false;

        // One transparent pixel around the square makes edge samples safe during rotation.
        const int stride = px + 2;
        Frame decoded(stride * stride, 0);
        const int start = (1 + (px - height) / 2) * stride + 1 + (px - width) / 2;
        const UINT available = static_cast<UINT>((decoded.size() - start) * sizeof(Pixel));
        if (FAILED(scaler->CopyPixels(nullptr, stride * 4, available,
                                      reinterpret_cast<BYTE*>(decoded.data() + start)))) return false;
        target.swap(decoded);
        return true;
    }

    // Allows out == to for the final facing-direction pass over the DIB.
    static void interpolate(Pixel* out, const Frame& from, const Pixel* to, BYTE mix) {
        const unsigned a = 255u - mix, b = mix;
        // Pair B/R and G/A into independent 16-bit lanes. The rounded divide by
        // 255 below never carries between lanes (each weighted sum <= 65025).
        constexpr Pixel lanes = 0x00ff00ffu;
        for (size_t i = 0; i < from.size(); ++i) {
            const Pixel p = from[i], q = to[i];
            Pixel br = (p & lanes) * a + (q & lanes) * b + 0x00800080u;
            Pixel ga = ((p >> 8) & lanes) * a + ((q >> 8) & lanes) * b + 0x00800080u;
            br += (br >> 8) & lanes;
            ga += (ga >> 8) & lanes;
            out[i] = ((br >> 8) & lanes) | (ga & ~lanes);
        }
    }

    static Pixel bilinear(const Pixel* p, int stride, unsigned fx, unsigned fy) {
        Pixel value = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            const unsigned top = ((p[0] >> shift) & 255) * (256 - fx)
                               + ((p[1] >> shift) & 255) * fx;
            const unsigned bottom = ((p[stride] >> shift) & 255) * (256 - fx)
                                  + ((p[stride + 1] >> shift) & 255) * fx;
            value |= ((top * (256 - fy) + bottom * fy + 32768) >> 16) << shift;
        }
        return value;
    }

    static void draw(Set& s, const Frame& frame, bool mirror, int angle) {
        const int n = s.extent, stride = s.side + 2;
        GdiFlush();
        std::fill_n(s.surface, n * n, 0u);
        if (!angle) {
            const int pad = (n - s.side) / 2;
            for (int y = 0; y < s.side; ++y) {
                const Pixel* row = frame.data() + (y + 1) * stride + 1;
                Pixel* out = s.surface + (y + pad) * n + pad;
                if (mirror) std::reverse_copy(row, row + s.side, out);
                else std::copy_n(row, s.side, out);
            }
            return;
        }
        // Inverse map from the DIB to an unrotated source. Screen Y grows downwards.
        const double rad = angle * (3.14159265358979323846 / 180.0);
        const double c = std::cos(rad), sn = std::sin(rad);
        const double center = (n - 1) * 0.5, origin = (stride - 1) * 0.5;
        const double sign = mirror ? -1.0 : 1.0;
        for (int y = 0; y < n; ++y) {
            double u = origin + sign * ((y - center) * sn - center * c);
            double v = origin + (y - center) * c + center * sn;
            for (int x = 0; x < n; ++x, u += sign * c, v -= sn) {
                if (u < 0 || v < 0 || u >= stride - 1 || v >= stride - 1) continue;
                const int ix = static_cast<int>(u), iy = static_cast<int>(v);
                s.surface[y * n + x] = bilinear(frame.data() + iy * stride + ix, stride,
                    static_cast<unsigned>((u - ix) * 256 + 0.5),
                    static_cast<unsigned>((v - iy) * 256 + 0.5));
            }
        }
    }

public:
    bool load(const std::wstring& folder, int px) {
        if (px < 1 || px > 1024) return false;
        static constexpr const wchar_t* names[] = {
            L"idle.png", L"walk1.png", L"walk2.png", L"walk3.png", L"walk4.png",
            L"tap.png", L"grab.png", L"call.png", L"sit.png", L"sleep.png",
            L"dizzy.png", L"jump.png", L"crouch.png", L"launch.png",
            L"slide.png", L"land.png", L"push1.png", L"push2.png", L"push3.png", L"push4.png",
            L"laugh1.png",L"laugh2.png",L"laugh3.png",L"laugh4.png",
            L"laugh5.png",L"laugh6.png",L"laugh7.png",L"laugh8.png",
            L"look1.png",L"look2.png",L"look3.png",L"look4.png",L"right.png",
            L"sit1.png", L"sit2.png", L"sit3.png", L"sit4.png",
            L"lie1.png", L"lie2.png", L"lie3.png", L"lie4.png",
            L"hear1.png", L"hear2.png", L"hear3.png", L"hear4.png",
            L"comic1.png", L"comic2.png", L"comic3.png", L"comic4.png",
            L"comic5.png", L"comic6.png", L"comic7.png", L"comic8.png",
            L"cheer1.png", L"cheer2.png", L"cheer3.png", L"cheer4.png",
            L"hold1.png", L"hold2.png", L"hold3.png", L"hold4.png"
        };
        static_assert(sizeof(names) / sizeof(*names) == std::tuple_size<decltype(Set::frames)>::value);
        try {
            Ptr<IWICImagingFactory> factory;
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(factory.GetAddressOf())))) return false;
            auto candidate = std::make_unique<Set>();
            for (size_t i = 0; i < candidate->frames.size(); ++i) {
                if (!decode(factory.Get(), folder + L"\\" + names[i], px, candidate->frames[i])
                    && i == 0) return false;
            }
            if (!candidate->allocate(px)) return false;
            current.swap(candidate);
            return true;
        } catch (const std::bad_alloc&) {
            return false;
        }
    }

    bool paint(HWND window, int x, int y, int pose, bool mirror, int angle = 0,
               BYTE opacity = 255, int prev = 0, BYTE mix = 255, BYTE turn = 255) {
        if (!current || !window) return false;
        Set& s = *current;
        pose = s.resolve(pose);
        if (mix != 255) {
            prev = s.resolve(prev);
            if (!mix) pose = prev;
            if (prev == pose) mix = 255;
        }
        if (mix == 255) prev = 0;
        if (s.painted != window || (s.lastMirror == mirror && s.lastTurn == 255))
            turn = 255;
        angle = (angle % 360 + 360) % 360;
        const bool unchanged = s.painted == window && s.lastPose == pose &&
                               s.lastPrev == prev && s.lastMix == mix &&
                               s.lastMirror == mirror && s.lastAngle == angle && s.lastTurn == turn;
        if (unchanged && s.lastOpacity == opacity) {
            return SetWindowPos(window, nullptr, x, y, 0, 0,
                SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER) != FALSE;
        }
        if (!unchanged) {
            if (turn != 255 && s.lastMirror != mirror) {
                // Snapshot the actual displayed orientation, even if the previous
                // turn was interrupted. This buffer is allocated on the first turn.
                if (s.turnSource.empty()) {
                    try { s.turnSource.resize(size_t(s.extent) * s.extent); }
                    catch (const std::bad_alloc&) { return false; }
                }
                GdiFlush();
                std::copy_n(s.surface, s.turnSource.size(), s.turnSource.data());
            }
            if (mix != 255) {
                try {
                    // If input interrupted an unfinished transition, start from the
                    // actual last composite, not the pose we had been approaching.
                    if (!s.painted || pose!=s.lastPose || prev!=s.lastPrev || mix<s.lastMix) {
                        s.continuing=s.painted && s.lastMix!=255 && prev==s.lastPose;
                        if (s.continuing) s.interrupted=s.scratch;
                    }
                    if (s.scratch.empty()) s.scratch.resize(s.frames[pose].size());
                }
                catch (const std::bad_alloc&) { return false; }
                interpolate(s.scratch.data(), s.continuing?s.interrupted:s.frames[prev],
                            s.frames[pose].data(), mix);
                draw(s, s.scratch, mirror, angle);
            } else {
                draw(s, s.frames[pose], mirror, angle);
            }
            if (turn != 255) interpolate(s.surface, s.turnSource, s.surface, turn);
        }
        POINT dest{x, y}, src{};
        SIZE size{s.extent, s.extent};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, opacity, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(window, nullptr, &dest, &size, s.dc, &src, 0,
                                 &blend, ULW_ALPHA)) {
            s.painted = nullptr;
            return false;
        }
        s.painted = window;
        s.lastPose = pose;
        s.lastPrev = prev;
        s.lastMix = mix;
        s.lastTurn = turn;
        s.lastMirror = mirror;
        s.lastAngle = angle;
        s.lastOpacity = opacity;
        return true;
    }

    bool has(int first,int last) const {
        if(!current||first<0||last>=int(current->frames.size()))return false;
        for(int i=first;i<=last;++i)if(current->frames[i].empty())return false;
        return true;
    }
    int extent() const { return current ? current->extent : 0; }
    void clear() { current.reset(); }
    ~Sprites() = default;
};
