// QTTabBar Native COM CLSIDs, Undocumented Shell IIDs & Lightweight ComPtr

#pragma once

#include <windows.h>
#include <unknwn.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <exdisp.h>

namespace qt {

// Minimal zero-dependency ATL-free COM smart pointer.
template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    explicit ComPtr(T* p, bool add_ref = false) : ptr_(p) {
        if (ptr_ && add_ref) ptr_->AddRef();
    }
    ComPtr(const ComPtr& other) : ptr_(other.ptr_) {
        if (ptr_) ptr_->AddRef();
    }
    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) {
        other.ptr_ = nullptr;
    }
    ~ComPtr() { Reset(); }

    ComPtr& operator=(const ComPtr& other) {
        if (this != &other) {
            Reset();
            ptr_ = other.ptr_;
            if (ptr_) ptr_->AddRef();
        }
        return *this;
    }
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            Reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    void Reset(T* p = nullptr) {
        if (ptr_) ptr_->Release();
        ptr_ = p;
    }

    T*  Get() const { return ptr_; }
    T** Put() { Reset(); return &ptr_; }
    T*  operator->() const { return ptr_; }
    explicit operator bool() const { return ptr_ != nullptr; }

    template <typename U>
    bool QueryFrom(U* src, REFIID iid) {
        Reset();
        if (!src) return false;
        return SUCCEEDED(src->QueryInterface(iid, reinterpret_cast<void**>(&ptr_))) && ptr_ != nullptr;
    }

    bool CoCreate(REFCLSID clsid, REFIID iid, DWORD ctx = CLSCTX_INPROC_SERVER) {
        Reset();
        return SUCCEEDED(CoCreateInstance(clsid, nullptr, ctx, iid, reinterpret_cast<void**>(&ptr_))) && ptr_ != nullptr;
    }

private:
    T* ptr_ = nullptr;
};

// Classic QTTabBar COM CLSIDs (exact compatibility with Windows Explorer band/BHO registration)
// {D2BF470E-ED1C-487F-A333-2BD8835EB6CE}
inline constexpr CLSID CLSID_QTTabBar = {
    0xD2BF470E, 0xED1C, 0x487F, {0xA3, 0x33, 0x2B, 0xD8, 0x83, 0x5E, 0xB6, 0xCE}
};
// {D2BF470E-ED1C-487F-A666-2BD8835EB6CE}
inline constexpr CLSID CLSID_QTButtonBar = {
    0xD2BF470E, 0xED1C, 0x487F, {0xA6, 0x66, 0x2B, 0xD8, 0x83, 0x5E, 0xB6, 0xCE}
};
// {D2BF470E-ED1C-487F-A555-2BD8835EB6CE}
inline constexpr CLSID CLSID_QTDesktopTool = {
    0xD2BF470E, 0xED1C, 0x487F, {0xA5, 0x55, 0x2B, 0xD8, 0x83, 0x5E, 0xB6, 0xCE}
};
// {D2BF470E-ED1C-487F-A777-2BD8835EB6CE}
inline constexpr CLSID CLSID_QTAutoLoader = {
    0xD2BF470E, 0xED1C, 0x487F, {0xA7, 0x77, 0x2B, 0xD8, 0x83, 0x5E, 0xB6, 0xCE}
};
// {B3FFB6A3-3BC5-4D2F-8C49-6432D7174A3E}
inline constexpr CLSID CLSID_QTContextMenu = {
    0xB3FFB6A3, 0x3BC5, 0x4D2F, {0x8C, 0x49, 0x64, 0x32, 0xD7, 0x17, 0x4A, 0x3E}
};

// Undocumented Windows Shell IIDs used by HookEngine
inline constexpr IID IID_QT_IListControlHost = {
    0x0B907F92, 0x1B63, 0x40C6, {0xAA, 0x54, 0x0D, 0x31, 0x17, 0xF0, 0x35, 0x78}
};
inline constexpr IID IID_QT_ITravelLog = {
    0x66A9CB08, 0x4802, 0x11D2, {0xA5, 0x61, 0x00, 0xA0, 0xC9, 0x2D, 0xBF, 0xE8}
};
inline constexpr IID IID_QT_ITravelLogEx = {
    0x3050F679, 0x98B5, 0x11CF, {0xBB, 0x82, 0x00, 0xAA, 0x00, 0xBD, 0xCE, 0x0B}
};
inline constexpr IID IID_QT_IShellBrowserService7 = {
    0xDFBC7E30, 0xF9E5, 0x455F, {0x88, 0xF8, 0xFA, 0x98, 0xC1, 0xE4, 0x94, 0xCA}
};
inline constexpr IID IID_QT_IShellBrowserServiceVista = {
    0x42DAD0E2, 0x9B43, 0x4E7A, {0xB9, 0xD4, 0xE6, 0xD1, 0xFF, 0x85, 0xD1, 0x73}
};
inline constexpr IID IID_QT_CDefView = {
    0xCDE725B0, 0xCCC9, 0x4519, {0x91, 0x7E, 0x32, 0x5D, 0x72, 0xFA, 0xB4, 0xCE}
};

struct IQTListControlHost : public IUnknown {};
struct IQTTravelLog : public IUnknown {};
struct IQTTravelLogEx : public IUnknown {};
struct IQTTravelLogEntry : public IUnknown {};

struct IQTShellBrowserService7 : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Unused0() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTravelLog(IQTTravelLog** ppTravelLog) = 0;
};

struct IQTShellBrowserServiceVista : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Unused0() = 0;
    virtual HRESULT STDMETHODCALLTYPE Unused1() = 0;
    virtual HRESULT STDMETHODCALLTYPE Unused2() = 0;
    virtual HRESULT STDMETHODCALLTYPE Unused3() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTravelLog(IQTTravelLog** ppTravelLog) = 0;
};

// DLL-global COM module ref count
void DllAddRef();
void DllRelease();
LONG DllRefCount();
HMODULE GetDllModule();

} // namespace qt
