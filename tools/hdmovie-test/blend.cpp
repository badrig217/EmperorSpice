// Checks MovieBlend.hpp without a movie: where the two pictures agree, the strong one must stay; where a shape
// differs, the careful one must win. Builds anywhere: g++ -std=c++20 -O2 blend.cpp && ./a.out
#include <cstdio>
#include <cstdlib>
#include "../../EmperorLauncher/MovieBlend.hpp"

int main()
{
  const int w = 1280, h = 960;
  std::vector<uint8_t> strong(size_t(w) * h * 3), careful(strong.size());
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      for (int c = 0; c < 3; c++)
      {
        const size_t i = (size_t(y) * w + x) * 3 + c;
        careful[i] = 100;
        strong[i] = uint8_t(100 + ((x + y) & 1 ? 12 : -12)); // sharp fine texture, same average
        if (x >= 600 && x < 640 && y >= 400 && y < 420) strong[i] = 160; // an invented shape
      }
  const std::vector<uint8_t> before = strong;
  movieBlend::join(strong, careful, w, h);
  int textureLost = 0, shapeLeft = 0;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
    {
      const size_t i = (size_t(y) * w + x) * 3;
      const bool shape = x >= 600 && x < 640 && y >= 400 && y < 420, near = x > 560 && x < 680 && y > 360 && y < 460;
      if (shape && std::abs(strong[i] - 100) > 1) shapeLeft++;
      if (!near && strong[i] != before[i]) textureLost++;
    }
  std::printf("invented pixels left: %d, texture pixels lost: %d\n", shapeLeft, textureLost);
  return shapeLeft || textureLost ? 1 : 0;
}
