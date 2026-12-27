#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <atomic>
#include <new>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

// Owner-thread API. Stop before destroying the window or uninitializing COM.
// Callback threads only post messages, never touch the UI or rebind devices.
class VolumeMonitor final {
    class Sink final : public IMMNotificationClient, public IAudioEndpointVolumeCallback {
        std::atomic<ULONG> refs_{1};
        std::atomic<HWND> window_;
        const UINT message_;

        void post(WPARAM event) const {
            if (HWND window = window_.load()) PostMessageW(window, message_, event, 0);
        }
    public:
        Sink(HWND window, UINT message) : window_(window), message_(message) {}
        void disconnect() { window_.store(nullptr); }
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
            if (!result) return E_POINTER;
            *result = nullptr;
            if (iid == __uuidof(IUnknown) || iid == __uuidof(IMMNotificationClient))
                *result = static_cast<IMMNotificationClient*>(this);
            else if (iid == __uuidof(IAudioEndpointVolumeCallback))
                *result = static_cast<IAudioEndpointVolumeCallback*>(this);
            else return E_NOINTERFACE;
            AddRef();
            return S_OK;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
        ULONG STDMETHODCALLTYPE Release() override {
            const ULONG count = --refs_;
            if (!count) delete this;
            return count;
        }
        HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override {
            post(0);
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
            if (flow == eRender && role == eConsole) post(1);
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
    };

    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> devices_;
    Microsoft::WRL::ComPtr<IAudioEndpointVolume> volume_;
    Microsoft::WRL::ComPtr<Sink> sink_;

    void unbind() {
        if (volume_) {
            volume_->UnregisterControlChangeNotify(sink_.Get());
            volume_.Reset();
        }
    }
public:
    VolumeMonitor() = default;
    VolumeMonitor(const VolumeMonitor&) = delete;
    VolumeMonitor& operator=(const VolumeMonitor&) = delete;
    ~VolumeMonitor() { stop(); }

    // Remain subscribed even if no speakers are connected at startup.
    bool start(HWND window, UINT message) {
        stop();
        if (!window || FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(devices_.GetAddressOf())))) return false;
        sink_.Attach(new (std::nothrow) Sink(window, message));
        if (!sink_ || FAILED(devices_->RegisterEndpointNotificationCallback(sink_.Get()))) {
            devices_.Reset();
            sink_.Reset();
            return false;
        }
        refresh();
        return true;
    }
    void refresh() {
        unbind();
        Microsoft::WRL::ComPtr<IMMDevice> device;
        if (devices_ && SUCCEEDED(devices_->GetDefaultAudioEndpoint(eRender, eConsole,
                device.GetAddressOf())) && SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume),
                CLSCTX_ALL, nullptr, reinterpret_cast<void**>(volume_.GetAddressOf())))) {
            if (FAILED(volume_->RegisterControlChangeNotify(sink_.Get()))) volume_.Reset();
        }
    }
    void stop() {
        if (!sink_) return;
        sink_->disconnect();
        devices_->UnregisterEndpointNotificationCallback(sink_.Get());
        unbind();
        devices_.Reset();
        sink_.Reset();
    }
};
