#pragma once
// Reads an HD movie (H.264 .mp4 made by the launcher) with Media Foundation in its own thread and keeps a few
// finished frames ready. No game dependencies, so tools/hdmovie-test can test it alone.
#include "MfApi.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class HdMovieDecoder
{
public:
  struct Frame
  {
    int index = 0;              // 0-based
    std::vector<uint32_t> px;   // XRGB, top-down, width * height
  };

  explicit HdMovieDecoder(std::wstring path) : path_(std::move(path))
  {
    thread_ = std::thread([this] { run(); });
  }
  ~HdMovieDecoder()
  {
    { std::lock_guard<std::mutex> g(m_); stop_ = true; }
    cv_.notify_all();
    thread_.join();
  }

  int width() const { return width_; }
  int height() const { return height_; }

  bool waitReady(DWORD ms) // first frame decoded
  {
    std::unique_lock<std::mutex> l(m_);
    cv_.wait_for(l, std::chrono::milliseconds(ms), [&] { return !queue_.empty() || ended_; });
    return !queue_.empty();
  }

  // Moves frame `index` to `out`. Waits at most `ms`. Returns false if it is not there (late, or the movie ended).
  bool get(int index, Frame& out, DWORD ms)
  {
    std::unique_lock<std::mutex> l(m_);
    wanted_ = index;
    dropOld();
    if (queue_.empty())
    {
      cv_.notify_all();
      cv_.wait_for(l, std::chrono::milliseconds(ms), [&] { dropOld(); return !queue_.empty() || ended_; });
    }
    if (queue_.empty() || queue_.front().index != index) return false;
    out = std::move(queue_.front());
    queue_.pop_front();
    l.unlock();
    cv_.notify_all();
    return true;
  }

  std::string error() { std::lock_guard<std::mutex> g(m_); return error_; }
  int decoded() const { return decoded_; }
  double averageMs() const { return decoded_ ? busyMs_ / decoded_ : 0.0; }

private:
  static constexpr size_t kQueue = 4; // about 5 MB per frame; the game is a 32-bit process

  void dropOld() { while (!queue_.empty() && queue_.front().index < wanted_) queue_.pop_front(); }

  void fail(const char* what, HRESULT hr)
  {
    char text[128];
    snprintf(text, sizeof(text), "%s failed (0x%08lx)", what, static_cast<unsigned long>(hr));
    std::lock_guard<std::mutex> g(m_);
    error_ = text;
  }

  void run()
  {
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    mf::Api api;
    if (!api.load()) fail("loading Media Foundation", HRESULT_FROM_WIN32(GetLastError()));
    else
    {
      const HRESULT hr = api.startup(MF_VERSION, MFSTARTUP_LITE);
      if (FAILED(hr)) fail("MFStartup", hr);
      else
      {
        decode(api);
        api.shutdown();
      }
    }
    { std::lock_guard<std::mutex> g(m_); ended_ = true; }
    cv_.notify_all();
    if (SUCCEEDED(co)) CoUninitialize();
  }

  void decode(mf::Api& api)
  {
    HRESULT hr;
    const DWORD video = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    mf::Ptr<IMFSourceReader> reader;
    if (FAILED(hr = api.createSourceReader(path_.c_str(), nullptr, reader.out()))) return fail("opening the file", hr);
    mf::Ptr<IMFMediaType> type;
    if (FAILED(hr = api.createMediaType(type.out()))) return fail("MFCreateMediaType", hr);
    type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
    if (FAILED(hr = reader->SetCurrentMediaType(video, nullptr, type.p))) return fail("H.264 decoder", hr);

    int codedW = 0, codedH = 0;
    auto readFormat = [&]() -> bool {
      mf::Ptr<IMFMediaType> now;
      UINT64 size = 0;
      if (FAILED(hr = reader->GetCurrentMediaType(video, now.out())) || FAILED(hr = now->GetUINT64(MF_MT_FRAME_SIZE, &size)))
      {
        fail("reading the picture size", hr);
        return false;
      }
      codedW = int(size >> 32);
      codedH = int(size & 0xFFFFFFFF);
      return codedW > 0 && codedH > 0 && codedW <= 4096 && codedH <= 4096;
    };
    if (!readFormat()) return;
    width_ = codedW;
    height_ = codedH;

    for (int index = 0;;)
    {
      const auto t0 = std::chrono::steady_clock::now();
      DWORD flags = 0;
      LONGLONG time = 0;
      mf::Ptr<IMFSample> sample;
      if (FAILED(hr = reader->ReadSample(video, 0, nullptr, &flags, &time, sample.out()))) return fail("ReadSample", hr);
      if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)
      {
        if (!readFormat()) return;
        if (codedW < width_ || codedH < height_) return fail("picture size change", E_UNEXPECTED);
      }
      if (sample)
      {
        Frame f;
        // Counted, not taken from the time stamps: those can be shifted by a frame or two (B frames, edit lists).
        f.index = index++;
        bool wanted;
        { std::lock_guard<std::mutex> g(m_); wanted = f.index >= wanted_; } // late: skip the conversion
        if (wanted)
        {
          mf::Ptr<IMFMediaBuffer> buffer;
          if (FAILED(hr = sample->ConvertToContiguousBuffer(buffer.out()))) return fail("ConvertToContiguousBuffer", hr);
          BYTE* data = nullptr;
          DWORD len = 0;
          if (FAILED(hr = buffer->Lock(&data, nullptr, &len))) return fail("Lock", hr);
          const bool ok = len >= DWORD(codedW) * codedH * 3 / 2;
          if (ok) convert(data, codedW, codedH, f.px);
          buffer->Unlock();
          if (!ok) return fail("picture data", E_UNEXPECTED);
          decoded_ = decoded_ + 1;
          busyMs_ = busyMs_ + std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
          std::unique_lock<std::mutex> l(m_);
          cv_.wait(l, [&] { dropOld(); return stop_ || queue_.size() < kQueue; });
          if (stop_) return;
          queue_.push_back(std::move(f));
          l.unlock();
          cv_.notify_all();
        }
      }
      if (flags & MF_SOURCE_READERF_ENDOFSTREAM) return;
      std::lock_guard<std::mutex> g(m_);
      if (stop_) return;
    }
  }

  // NV12 (BT.709, limited range, as written by the launcher) -> XRGB
  void convert(const uint8_t* src, int stride, int rows, std::vector<uint32_t>& out) const
  {
    const int w = width_, h = height_;
    out.resize(size_t(w) * h);
    const uint8_t* uv = src + size_t(stride) * rows;
    auto clamp = [](int v) { return uint32_t(v < 0 ? 0 : v > 255 ? 255 : v); };
    for (int y = 0; y < h; y++)
    {
      const uint8_t* yp = src + size_t(stride) * y;
      const uint8_t* cp = uv + size_t(stride) * (y / 2);
      uint32_t* d = out.data() + size_t(w) * y;
      for (int x = 0; x < w; x++)
      {
        const int l = (yp[x] - 16) * 19077 + 8192, u = cp[x & ~1] - 128, v = cp[x | 1] - 128;
        d[x] = clamp((l + 29372 * v) >> 14) << 16 | clamp((l - 3494 * u - 8731 * v) >> 14) << 8 | clamp((l + 34610 * u) >> 14);
      }
    }
  }

  std::wstring path_;
  std::mutex m_;
  std::condition_variable cv_;
  std::deque<Frame> queue_;
  std::string error_;
  int wanted_ = 0;
  bool stop_ = false, ended_ = false;
  std::atomic<int> width_{ 0 }, height_{ 0 }, decoded_{ 0 };
  std::atomic<double> busyMs_{ 0.0 };
  std::thread thread_; // last: starts when everything above exists
};
