#pragma once
// HD movies: shared by the launcher (makes them, MovieWorkshop.cpp) and EmperorHooks (shows them, HdMovie.cpp).
// The HD version of a Bink movie is data\hdmovies\<bink size>_<frames>.mp4: found by the header of the
// original, so it works for every language and also for movies inside the MOVIES0001.RFD archives.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace hdMovieFile
{
  inline constexpr int kHeaderBytes = 44;
  inline constexpr int kWidth = 1280, kHeight = 960; // all originals are 640x480

  struct Info
  {
    uint32_t size = 0, frames = 0, width = 0, height = 0, fpsNum = 0, fpsDen = 0;
  };

  inline bool parse(const uint8_t* h, Info& i)
  {
    if (memcmp(h, "BIK", 3) != 0) return false;
    auto u32 = [&](int o) { uint32_t v; memcpy(&v, h + o, 4); return v; };
    i.size = u32(4) + 8;
    i.frames = u32(8);
    i.width = u32(20);
    i.height = u32(24);
    i.fpsNum = u32(28);
    i.fpsDen = u32(32);
    return i.frames > 0 && i.fpsNum > 0 && i.fpsDen > 0;
  }

  inline std::wstring name(const Info& i)
  {
    wchar_t text[64];
    swprintf(text, 64, L"%u_%u.mp4", i.size, i.frames);
    return text;
  }
}
