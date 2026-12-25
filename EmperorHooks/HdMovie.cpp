#include "HdMovie.hpp"
#include "HdMovieDecoder.hpp"
#include "HdMovieFile.hpp"
#include "Log.hpp"
#include <memory>

// Full-screen movie player of Game.exe 1.09, per frame (0x4af150): BinkCopyToBuffer into the 640x480 movie surface,
// Blt of that surface to the back buffer, subtitles on top, present. So the first blit after BinkCopyToBuffer whose
// source has the size of the movie is the one to redirect. Everything here runs in the game's main thread.
namespace
{
  // First fields of the HBINK, checked against the game's use of them (+0 width, +4 height, +8 frames).
  struct BinkHead { uint32_t width, height, frames, frameNum; }; // frameNum: current frame, from 1

  using BinkOpen_t = BinkHead*(__stdcall*)(void* nameOrHandle, uint32_t flags);
  using BinkClose_t = void(__stdcall*)(BinkHead*);
  using BinkCopy_t = int(__stdcall*)(BinkHead*, void* dest, int pitch, uint32_t height, uint32_t x, uint32_t y, uint32_t flags);
  BinkOpen_t realOpen = nullptr;
  BinkClose_t realClose = nullptr;
  BinkCopy_t realCopy = nullptr;

  constexpr uint32_t kBinkFileHandle = 0x800000; // the full-screen player passes a file handle (0x4aee5b)

  std::unique_ptr<HdMovieDecoder> decoder;
  BinkHead* movie = nullptr;              // the movie the decoder belongs to
  IDirectDrawSurface7* surface = nullptr; // HD picture
  int pendingFrame = -1;                  // set by BinkCopyToBuffer, taken by the next blit of the movie
  bool havePicture = false;
  int shown = 0, late = 0;

  void stop()
  {
    if (decoder)
    {
      const std::string err = decoder->error();
      Log("HdMovie: closed, %d HD frames shown, %d late, decoding %.1f ms per frame%s%s\n", shown, late, decoder->averageMs(),
          err.empty() ? "" : ", error: ", err.c_str());
    }
    decoder.reset();
    if (surface) surface->Release();
    surface = nullptr;
    movie = nullptr;
    pendingFrame = -1;
    havePicture = false;
    shown = late = 0;
  }

  bool readHeader(HANDLE file, hdMovieFile::Info& info)
  {
    const DWORD pos = SetFilePointer(file, 0, nullptr, FILE_CURRENT);
    if (pos == INVALID_SET_FILE_POINTER) return false;
    uint8_t head[hdMovieFile::kHeaderBytes];
    DWORD got = 0;
    const BOOL ok = ReadFile(file, head, sizeof(head), &got, nullptr);
    SetFilePointer(file, pos, nullptr, FILE_BEGIN);
    return ok && got == sizeof(head) && hdMovieFile::parse(head, info);
  }

  BinkHead* __stdcall myOpen(void* nameOrHandle, uint32_t flags)
  {
    std::unique_ptr<HdMovieDecoder> next;
    if (flags & kBinkFileHandle)
    {
      hdMovieFile::Info info;
      if (!readHeader(nameOrHandle, info))
        Log("HdMovie: movie header not readable, original picture\n");
      else
      {
        const std::wstring path = L"hdmovies\\" + hdMovieFile::name(info);
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
          // Wait for the first frame before the movie (and its sound) starts.
          const DWORD t0 = GetTickCount();
          next = std::make_unique<HdMovieDecoder>(path);
          if (next->waitReady(3000))
            Log("HdMovie: %S, %dx%d, ready after %lu ms\n", path.c_str(), next->width(), next->height(), GetTickCount() - t0);
          else
          {
            Log("HdMovie: %S not usable (%s), original picture\n", path.c_str(), next->error().c_str());
            next.reset();
          }
        }
        else
          Log("HdMovie: no %S, original picture\n", path.c_str());
      }
    }
    BinkHead* bink = realOpen(nameOrHandle, flags);
    if (bink && next)
    {
      stop();
      movie = bink;
      decoder = std::move(next);
    }
    return bink;
  }

  void __stdcall myClose(BinkHead* bink)
  {
    if (bink && bink == movie) stop();
    realClose(bink);
  }

  int __stdcall myCopy(BinkHead* bink, void* dest, int pitch, uint32_t height, uint32_t x, uint32_t y, uint32_t flags)
  {
    if (bink && bink == movie) pendingFrame = int(bink->frameNum) - 1;
    return realCopy(bink, dest, pitch, height, x, y, flags);
  }

  bool createSurface(IDirectDrawSurface7* like)
  {
    DDSURFACEDESC2 sd = {}; sd.dwSize = sizeof(sd);
    if (FAILED(like->GetSurfaceDesc(&sd)) || sd.ddpfPixelFormat.dwRGBBitCount != 32 || sd.ddpfPixelFormat.dwRBitMask != 0xFF0000)
    {
      Log("HdMovie: the screen is not 32 bit (%lu bit)\n", sd.ddpfPixelFormat.dwRGBBitCount);
      return false;
    }
    IUnknown* unknown = nullptr;
    IDirectDraw7* dd = nullptr;
    HRESULT hr = like->GetDDInterface(reinterpret_cast<void**>(&unknown));
    if (SUCCEEDED(hr) && unknown) hr = unknown->QueryInterface(IID_IDirectDraw7, reinterpret_cast<void**>(&dd));
    if (unknown) unknown->Release();
    if (SUCCEEDED(hr) && dd)
    {
      DDSURFACEDESC2 want = {}; want.dwSize = sizeof(want);
      want.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
      want.dwWidth = DWORD(decoder->width());
      want.dwHeight = DWORD(decoder->height());
      want.ddpfPixelFormat = sd.ddpfPixelFormat;
      for (DWORD memory : { DDSCAPS_VIDEOMEMORY, DDSCAPS_SYSTEMMEMORY }) // same order as the game (0x4aef42)
      {
        want.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | memory;
        hr = dd->CreateSurface(&want, &surface, nullptr);
        if (SUCCEEDED(hr)) break;
        surface = nullptr;
      }
      dd->Release();
    }
    if (!surface) Log("HdMovie: CreateSurface failed (0x%08lx)\n", static_cast<unsigned long>(hr));
    return surface != nullptr;
  }

  bool upload(const HdMovieDecoder::Frame& f)
  {
    DDSURFACEDESC2 sd = {}; sd.dwSize = sizeof(sd);
    HRESULT hr = surface->Lock(nullptr, &sd, DDLOCK_WAIT | DDLOCK_WRITEONLY, nullptr);
    if (hr == DDERR_SURFACELOST && SUCCEEDED(surface->Restore()))
      hr = surface->Lock(nullptr, &sd, DDLOCK_WAIT | DDLOCK_WRITEONLY, nullptr);
    if (FAILED(hr))
    {
      Log("HdMovie: Lock failed (0x%08lx)\n", static_cast<unsigned long>(hr));
      return false;
    }
    const size_t w = size_t(decoder->width());
    for (int y = 0; y < decoder->height(); y++)
      memcpy(static_cast<uint8_t*>(sd.lpSurface) + ptrdiff_t(sd.lPitch) * y, f.px.data() + w * y, w * 4);
    surface->Unlock(nullptr);
    return true;
  }

  // Replaces one import of Game.exe. The slot must still hold the function of binkw32.dll it is named after.
  template <class F> bool hookImport(uintptr_t slotAddress, const char* name, F replacement, F& original)
  {
    void** slot = reinterpret_cast<void**>(slotAddress);
    HMODULE bink = GetModuleHandleA("binkw32.dll");
    void* expected = bink ? reinterpret_cast<void*>(GetProcAddress(bink, name)) : nullptr;
    DWORD old = 0;
    if (!expected || IsBadReadPtr(slot, sizeof(void*)) || *slot != expected ||
        !VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old))
    {
      Log("HdMovie: import %s at %p is not as expected\n", name, static_cast<void*>(slot));
      return false;
    }
    original = reinterpret_cast<F>(expected);
    *slot = reinterpret_cast<void*>(replacement);
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
  }
}

IDirectDrawSurface7* hdMovieSource(IDirectDrawSurface7* source)
{
  if (pendingFrame < 0 || !source || !decoder) return source;
  DDSURFACEDESC2 sd = {}; sd.dwSize = sizeof(sd);
  if (FAILED(source->GetSurfaceDesc(&sd)) || sd.dwWidth != movie->width || sd.dwHeight != movie->height) return source;

  const int index = pendingFrame;
  pendingFrame = -1;
  HdMovieDecoder::Frame frame;
  if (decoder->get(index, frame, 40)) // a movie frame lasts 67 ms
  {
    if ((!surface && !createSurface(source)) || !upload(frame))
    {
      stop();
      return source;
    }
    havePicture = true;
    shown++;
  }
  else
    late++; // keep the previous HD picture instead of jumping between HD and original
  return havePicture ? surface : source;
}

void hdMovieBlitFailed(HRESULT hr)
{
  Log("HdMovie: blit failed (0x%08lx), original picture\n", static_cast<unsigned long>(hr));
  stop();
}

void initHdMovie(bool enabled)
{
  Log("HdMovie: %s\n", enabled ? "on" : "off");
  if (!enabled) return;
  // Close and copy first: without them an opened movie must not be tracked.
  if (hookImport(0x005d0384, "_BinkClose@4", &myClose, realClose) &&
      hookImport(0x005d0394, "_BinkCopyToBuffer@28", &myCopy, realCopy))
    hookImport(0x005d03a0, "_BinkOpen@8", &myOpen, realOpen);
}
