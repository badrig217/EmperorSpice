#pragma once
// Media Foundation (part of Windows, H.264 in both directions), loaded at run time: Windows "N" editions and some
// Wine setups do not have it, and neither the game nor the launcher may fail to start because of that.
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>
#include <type_traits>

#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace mf
{
  template <class T> struct Ptr // minimal COM pointer
  {
    T* p = nullptr;
    Ptr() = default;
    Ptr(const Ptr&) = delete;
    Ptr& operator=(const Ptr&) = delete;
    ~Ptr() { reset(); }
    void reset() { if (p) { p->Release(); p = nullptr; } }
    T** out() { reset(); return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
  };

  struct Api
  {
    decltype(&::MFStartup) startup = nullptr;
    decltype(&::MFShutdown) shutdown = nullptr;
    decltype(&::MFCreateMediaType) createMediaType = nullptr;
    decltype(&::MFCreateAttributes) createAttributes = nullptr;
    decltype(&::MFCreateSample) createSample = nullptr;
    decltype(&::MFCreateMemoryBuffer) createMemoryBuffer = nullptr;
    decltype(&::MFCreateSourceReaderFromURL) createSourceReader = nullptr;
    decltype(&::MFCreateSinkWriterFromURL) createSinkWriter = nullptr;

    bool load()
    {
      HMODULE plat = LoadLibraryW(L"mfplat.dll"), rw = LoadLibraryW(L"mfreadwrite.dll");
      if (!plat || !rw) return false;
      auto get = [](HMODULE m, const char* n, auto& f) {
        f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(m, n)));
        return f != nullptr;
      };
      return get(plat, "MFStartup", startup) && get(plat, "MFShutdown", shutdown) &&
             get(plat, "MFCreateMediaType", createMediaType) && get(plat, "MFCreateAttributes", createAttributes) &&
             get(plat, "MFCreateSample", createSample) && get(plat, "MFCreateMemoryBuffer", createMemoryBuffer) &&
             get(rw, "MFCreateSourceReaderFromURL", createSourceReader) &&
             get(rw, "MFCreateSinkWriterFromURL", createSinkWriter);
    }
  };

  // MFSetAttributeSize / MFSetAttributeRatio without mfplat import
  inline HRESULT setPair(IMFAttributes* a, REFGUID key, UINT32 hi, UINT32 lo) { return a->SetUINT64(key, (UINT64(hi) << 32) | lo); }
}
