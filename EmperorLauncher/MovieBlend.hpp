#pragma once
// HD movies: joins the results of the two AI models (see MovieWorkshop.cpp).
// The strong model sees the picture at half size. It is sharp, but where the movie has too little detail it
// invents some: small faces turn into lumps, closed eyes open. The careful model sees the full picture and stays
// true to it, but is softer. So the strong one is used, except where the two really disagree.
// No Windows code here: tools/hdmovie-test/blend.cpp checks it anywhere.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace movieBlend
{
  struct Mask // one value per 2x2 pixels
  {
    int w = 0, h = 0;
    std::vector<float> d;
  };

  inline void blur(std::vector<float>& d, int w, int h, int channels, float sigma)
  {
    const int r = int(std::ceil(sigma * 3));
    std::vector<float> k(size_t(2 * r + 1));
    float sum = 0;
    for (int i = -r; i <= r; i++) sum += k[size_t(i + r)] = std::exp(-float(i * i) / (2 * sigma * sigma));
    for (float& v : k) v /= sum;
    std::vector<float> t(d.size(), 0.0f);
    const int row = w * channels;
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++)
        for (int i = -r; i <= r; i++)
        {
          const float* s = &d[size_t(y) * row + std::clamp(x + i, 0, w - 1) * channels];
          float* o = &t[size_t(y) * row + x * channels];
          for (int c = 0; c < channels; c++) o[c] += k[size_t(i + r)] * s[c];
        }
    std::fill(d.begin(), d.end(), 0.0f);
    for (int y = 0; y < h; y++)
      for (int i = -r; i <= r; i++)
      {
        const float* s = &t[size_t(std::clamp(y + i, 0, h - 1)) * row];
        float* o = &d[size_t(y) * row];
        for (int x = 0; x < row; x++) o[x] += k[size_t(i + r)] * s[x];
      }
  }

  inline std::vector<float> halfSize(const std::vector<uint8_t>& p, int w, int h)
  {
    const int w2 = w / 2, h2 = h / 2, row = w * 3;
    std::vector<float> o(size_t(w2) * h2 * 3);
    for (int y = 0; y < h2; y++)
      for (int x = 0; x < w2; x++)
        for (int c = 0; c < 3; c++)
        {
          const uint8_t* s = &p[size_t(2 * y) * row + 6 * x + c];
          o[(size_t(y) * w2 + x) * 3 + c] = float(s[0] + s[3] + s[row] + s[row + 3]) / 4;
        }
    return o;
  }

  // 0 = the models agree, 1 = they do not. RGB, 8 bit, even size.
  inline Mask disagreement(const std::vector<uint8_t>& strong, const std::vector<uint8_t>& careful, int w, int h)
  {
    Mask m{ w / 2, h / 2, {} };
    const size_t n = size_t(m.w) * m.h;
    std::vector<float> a = halfSize(strong, w, h), b = halfSize(careful, w, h), d(n), light(n);
    blur(a, m.w, m.h, 3, 0.7f); // fine texture may differ, shapes may not
    blur(b, m.w, m.h, 3, 0.7f);
    for (size_t i = 0; i < n; i++)
    {
      d[i] = std::max({ std::abs(a[3 * i] - b[3 * i]), std::abs(a[3 * i + 1] - b[3 * i + 1]), std::abs(a[3 * i + 2] - b[3 * i + 2]) });
      light[i] = std::max({ b[3 * i], b[3 * i + 1], b[3 * i + 2] });
    }
    blur(light, m.w, m.h, 1, 3);
    for (size_t i = 0; i < n; i++) d[i] *= 90 / (light[i] + 40); // dark scenes: smaller differences count
    m.d.resize(n);
    for (int y = 0; y < m.h; y++)
      for (int x = 0; x < m.w; x++)
      {
        float v = 0;
        for (int j = std::max(0, y - 1); j <= std::min(m.h - 1, y + 1); j++)
          for (int i = std::max(0, x - 1); i <= std::min(m.w - 1, x + 1); i++) v = std::max(v, d[size_t(j) * m.w + i]);
        m.d[size_t(y) * m.w + x] = v;
      }
    blur(m.d, m.w, m.h, 1, 2);
    for (float& v : m.d) v = std::clamp((v - 2.5f) / 5.5f, 0.0f, 1.0f);
    return m;
  }

  // strong becomes the joined picture
  inline void join(std::vector<uint8_t>& strong, const std::vector<uint8_t>& careful, int w, int h)
  {
    const Mask m = disagreement(strong, careful, w, h);
    for (int y = 0; y < h; y++)
    {
      const float fy = std::clamp((float(y) - 0.5f) / 2, 0.0f, float(m.h - 1));
      const int y0 = int(fy), y1 = std::min(m.h - 1, y0 + 1);
      for (int x = 0; x < w; x++)
      {
        const float fx = std::clamp((float(x) - 0.5f) / 2, 0.0f, float(m.w - 1));
        const int x0 = int(fx), x1 = std::min(m.w - 1, x0 + 1);
        const float tx = fx - float(x0), ty = fy - float(y0);
        const float top = m.d[size_t(y0) * m.w + x0] * (1 - tx) + m.d[size_t(y0) * m.w + x1] * tx;
        const float low = m.d[size_t(y1) * m.w + x0] * (1 - tx) + m.d[size_t(y1) * m.w + x1] * tx;
        const float t = top * (1 - ty) + low * ty;
        for (int c = 0; c < 3; c++)
        {
          uint8_t& s = strong[(size_t(y) * w + x) * 3 + c];
          s = uint8_t(float(s) + t * (float(careful[(size_t(y) * w + x) * 3 + c]) - float(s)) + 0.5f);
        }
      }
    }
  }
}
