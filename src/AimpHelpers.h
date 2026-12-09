#pragma once

#include <windows.h>
#include <atomic>
#include <string>

#include "apiCore.h"
#include "apiObjects.h"

// Minimal COM IUnknown base for AIMP SDK interfaces
template <typename Interface>
class AimpUnknown : public Interface {
public:
    AimpUnknown() : refCount_(1) {}
    virtual ~AimpUnknown() = default;

    HRESULT WINAPI QueryInterface(REFIID riid, LPVOID* ppvObj) override {
        if (!ppvObj) return E_POINTER;
        if (riid == IID_IUnknown) {
            *ppvObj = static_cast<Interface*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObj = nullptr;
        return E_NOINTERFACE;
    }

    ULONG WINAPI AddRef() override {
        return static_cast<ULONG>(++refCount_);
    }

    ULONG WINAPI Release() override {
        ULONG count = static_cast<ULONG>(--refCount_);
        if (count == 0) {
            delete this;
        }
        return count;
    }

private:
    std::atomic<LONG> refCount_;
};

// RAII wrapper for IAIMPString creation and conversion
class AimpStringHelper {
public:
    static IAIMPString* Create(IAIMPCore* core, const std::wstring& text) {
        if (!core) return nullptr;
        IAIMPString* str = nullptr;
        if (SUCCEEDED(core->CreateObject(IID_IAIMPString, reinterpret_cast<void**>(&str))) && str) {
            if (FAILED(str->SetData(const_cast<PWCHAR>(text.c_str()), static_cast<int>(text.size())))) {
                str->Release();
                return nullptr;
            }
        }
        return str;
    }

    static std::wstring ToWString(IAIMPString* str) {
        if (!str) return L"";
        PWCHAR data = str->GetData();
        int len = str->GetLength();
        if (!data || len <= 0) return L"";
        return std::wstring(data, static_cast<size_t>(len));
    }
};

// Simple RAII COM pointer
template <typename T>
class ComPtr {
public:
    ComPtr() : ptr_(nullptr) {}
    explicit ComPtr(T* p) : ptr_(p) {}
    ~ComPtr() { Reset(); }

    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) { other.ptr_ = nullptr; }
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            Reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    T* Get() const { return ptr_; }
    T* operator->() const { return ptr_; }
    T** Put() { Reset(); return &ptr_; }
    void** PutVoid() { Reset(); return reinterpret_cast<void**>(&ptr_); }
    explicit operator bool() const { return ptr_ != nullptr; }

    void Reset(T* p = nullptr) {
        if (ptr_ == p) return;
        T* old = ptr_;
        ptr_ = p;
        if (old) old->Release();
    }

    T* Detach() {
        T* p = ptr_;
        ptr_ = nullptr;
        return p;
    }

private:
    T* ptr_;
};
