// Checks the HD movie path without the game and without game files: writes a synthetic movie with
// EmperorLauncher/MovieEncoder.hpp, reads it back with EmperorHooks/HdMovieDecoder.hpp and compares number, order
// and colours of the pictures. Build (x86): cl /std:c++20 /EHsc /O2 roundtrip.cpp   Exit code 0 = ok.
#define NOMINMAX
#include "../../EmperorLauncher/MovieEncoder.hpp"
#include "../../EmperorHooks/HdMovieDecoder.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

static const int W = 1280, H = 960, N = 180;

// Picture i: colour gradient, plus the frame number as 8 black/white blocks at the top.
static uint32_t pixel(int i, int x, int y)
{
  if (y < 64 && x < 512) return (i >> (x / 64)) & 1 ? 0xFFFFFF : 0;
  if (y >= 480) { static const uint32_t bars[4] = { 0xC02020, 0x20C020, 0x2020C0, 0xB08040 }; return bars[x / 320]; }
  const uint32_t r = uint32_t(x * 255 / W), g = uint32_t(y * 255 / H), b = uint32_t((x + i * 8) % W * 255 / W);
  return r << 16 | g << 8 | b;
}

int wmain(int argc, wchar_t** argv)
{
  setvbuf(stdout, nullptr, _IONBF, 0);
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  const std::wstring path = argc > 1 ? argv[1] : L"roundtrip.mp4";
  const bool slow = argc > 2 && std::wstring(argv[2]) == L"fps1"; // the credits have one picture per second
  if (argc < 3 || slow) // any other second argument means: only read an existing file
  {
    MovieEncoder enc;
    std::string err = enc.open(path, W, H, slow ? 1 : 15, 1, 3000000);
    std::vector<uint8_t> rgb(size_t(W) * H * 3);
    const DWORD t0 = GetTickCount();
    for (int i = 0; err.empty() && i < N; i++)
    {
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
        {
          const uint32_t p = pixel(i, x, y);
          uint8_t* d = &rgb[(size_t(y) * W + x) * 3];
          d[0] = uint8_t(p >> 16); d[1] = uint8_t(p >> 8); d[2] = uint8_t(p);
        }
      err = enc.add(rgb.data());
    }
    if (err.empty()) err = enc.finish();
    if (!err.empty()) { printf("ENCODER: %s\n", err.c_str()); return 1; }
    WIN32_FILE_ATTRIBUTE_DATA a{};
    GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a);
    printf("encoded %d frames in %lu ms, %lu bytes\n", N, GetTickCount() - t0, a.nFileSizeLow);
  }

  HdMovieDecoder dec(path);
  if (!dec.waitReady(10000)) { printf("DECODER: %s\n", dec.error().c_str()); return 2; }
  printf("decoder: %dx%d\n", dec.width(), dec.height());
  if (dec.width() != W || dec.height() != H) return 3;
  int missing = 0, wrong = 0;
  double worst = 0;
  for (int i = 0; i < N; i++)
  {
    HdMovieDecoder::Frame f;
    if (!dec.get(i, f, 5000)) { missing++; continue; }
    int number = 0;
    for (int b = 0; b < 8; b++) number |= int((f.px[size_t(32) * W + b * 64 + 32] >> 8 & 255) > 127) << b;
    if (number != i) wrong++;
    double sum = 0;
    int n = 0;
    for (int y = 80; y < H; y += 7)
      for (int x = 5; x < W; x += 7)
        for (int k = 0; k < 3; k++, n++)
          sum += std::abs(int(f.px[size_t(y) * W + x] >> (8 * k) & 255) - int(pixel(i, x, y) >> (8 * k) & 255));
    worst = std::max(worst, sum / n);
  }
  printf("missing %d, wrong order %d, worst average colour error %.2f of 255, %.1f ms per frame\n", missing, wrong, worst, dec.averageMs());
  return missing || wrong || worst > 6 ? 4 : 0;
}
