#pragma once
// Writes an H.264 .mp4 with Media Foundation (part of Windows). Used for the HD cutscenes; no launcher
// dependencies, so tools/hdmovie-test can test it together with EmperorHooks/HdMovieDecoder.hpp.
#include "../EmperorHooks/MfApi.hpp"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

class MovieEncoder
{
public:
  // Width and height must be multiples of 16. Returns "" or an error text. The calling thread needs COM.
  std::string open(const std::wstring& path, int width, int height, uint32_t fpsNum, uint32_t fpsDen, uint32_t averageBitrate)
  {
    w_ = width; h_ = height; num_ = fpsNum; den_ = fpsDen;
    if (!api_.load()) return "Media Foundation is missing (Windows N needs the Media Feature Pack)";
    HRESULT hr = api_.startup(MF_VERSION, MFSTARTUP_LITE);
    if (FAILED(hr)) return error("MFStartup", hr);
    started_ = true;
    mf::Ptr<IMFMediaType> out, in;
    if (FAILED(hr = api_.createSinkWriter(path.c_str(), nullptr, nullptr, writer_.out()))) return error("creating the file", hr);
    if (FAILED(hr = api_.createMediaType(out.out())) || FAILED(hr = api_.createMediaType(in.out()))) return error("MFCreateMediaType", hr);
    for (IMFMediaType* t : { out.p, in.p })
    {
      t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
      t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
      mf::setPair(t, MF_MT_FRAME_SIZE, UINT32(w_), UINT32(h_));
      mf::setPair(t, MF_MT_FRAME_RATE, num_, den_);
      mf::setPair(t, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
      t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
      t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
    }
    out->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    out->SetUINT32(MF_MT_AVG_BITRATE, averageBitrate);
    out->SetUINT32(MF_MT_MPEG2_PROFILE, 100); // eAVEncH264VProfile_High
    in->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
    if (FAILED(hr = writer_->AddStream(out.p, &stream_))) return error("H.264 output", hr);

    // Constant quality: dark, calm scenes get small, busy ones get what they need.
    mf::Ptr<IMFAttributes> params;
    if (SUCCEEDED(api_.createAttributes(params.out(), 2)))
    {
      params->SetUINT32(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_Quality);
      params->SetUINT32(CODECAPI_AVEncCommonQuality, kQuality);
    }
    hr = params ? writer_->SetInputMediaType(stream_, in.p, params.p) : E_FAIL;
    if (FAILED(hr)) hr = writer_->SetInputMediaType(stream_, in.p, nullptr); // then the average bitrate counts
    if (FAILED(hr)) return error("H.264 encoder", hr);
    if (FAILED(hr = writer_->BeginWriting())) return error("BeginWriting", hr);
    return "";
  }

  // rgb: 3 bytes per pixel, top-down
  std::string add(const uint8_t* rgb)
  {
    const DWORD bytes = DWORD(w_) * h_ * 3 / 2;
    mf::Ptr<IMFMediaBuffer> buffer;
    mf::Ptr<IMFSample> sample;
    HRESULT hr;
    BYTE* data = nullptr;
    if (FAILED(hr = api_.createMemoryBuffer(bytes, buffer.out())) || FAILED(hr = buffer->Lock(&data, nullptr, nullptr))) return error("buffer", hr);
    toNv12(rgb, data);
    buffer->Unlock();
    buffer->SetCurrentLength(bytes);
    if (FAILED(hr = api_.createSample(sample.out())) || FAILED(hr = sample->AddBuffer(buffer.p))) return error("sample", hr);
    const LONGLONG t0 = time(frame_), t1 = time(frame_ + 1);
    frame_++;
    sample->SetSampleTime(t0);
    sample->SetSampleDuration(t1 - t0);
    if (FAILED(hr = writer_->WriteSample(stream_, sample.p))) return error("WriteSample", hr);
    return "";
  }

  std::string finish()
  {
    const HRESULT hr = writer_->Finalize();
    writer_.reset();
    return FAILED(hr) ? error("finishing the file", hr) : "";
  }

  int frames() const { return frame_; }
  ~MovieEncoder()
  {
    writer_.reset();
    if (started_) api_.shutdown();
  }

private:
  static constexpr UINT32 kQuality = 75; // 1..100

  static std::string error(const char* what, HRESULT hr)
  {
    char text[128];
    snprintf(text, sizeof(text), "%s failed (0x%08lx)", what, static_cast<unsigned long>(hr));
    return text;
  }
  LONGLONG time(int frame) const { return LONGLONG(10000000.0 * frame * den_ / num_ + 0.5); }

  // BT.709, limited range (HdMovieDecoder::convert is the way back)
  void toNv12(const uint8_t* rgb, uint8_t* out) const
  {
    uint8_t* uv = out + size_t(w_) * h_;
    for (int y = 0; y < h_; y++)
      for (int x = 0; x < w_; x++)
      {
        const uint8_t* p = rgb + (size_t(y) * w_ + x) * 3;
        out[size_t(y) * w_ + x] = uint8_t(16.5f + 0.18259f * p[0] + 0.61423f * p[1] + 0.06201f * p[2]);
      }
    for (int y = 0; y < h_; y += 2)
      for (int x = 0; x < w_; x += 2)
      {
        float r = 0, g = 0, b = 0;
        for (int k = 0; k < 4; k++)
        {
          const uint8_t* p = rgb + (size_t(y + (k >> 1)) * w_ + x + (k & 1)) * 3;
          r += p[0]; g += p[1]; b += p[2];
        }
        uint8_t* c = uv + size_t(y / 2) * w_ + x;
        c[0] = uint8_t(128.5f + (-0.10064f * r - 0.33857f * g + 0.43922f * b) / 4);
        c[1] = uint8_t(128.5f + (0.43922f * r - 0.39894f * g - 0.04027f * b) / 4);
      }
  }

  mf::Api api_;
  mf::Ptr<IMFSinkWriter> writer_;
  bool started_ = false;
  DWORD stream_ = 0;
  int w_ = 0, h_ = 0, frame_ = 0;
  uint32_t num_ = 15, den_ = 1;
};
