#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <thread>
#include <vector>
#include "MovieWorkshop.hpp"
#include "HdWorkshopCore.hpp" // PNG
#include "MovieBlend.hpp"
#include "MovieEncoder.hpp"
#include "../EmperorHooks/HdMovieFile.hpp"

namespace hdMovies
{
  // One movie of the game: a loose .BIK or a part of a MOVIES archive.
  struct Movie
  {
    fs::path file;
    uint32_t offset = 0;
    hdMovieFile::Info info;
    std::string name; // for the log
    bool intro = false;
    fs::path target(const fs::path& gameDir) const { return gameDir / L"hdmovies" / hdMovieFile::name(info); }
  };

  static void addMovie(std::vector<Movie>& list, std::ifstream& f, const fs::path& file, uint32_t offset, std::string name)
  {
    Movie m{ file, offset, {}, std::move(name) };
    char head[hdMovieFile::kHeaderBytes];
    f.clear();
    f.seekg(offset);
    if (!f.read(head, sizeof(head)) || !hdMovieFile::parse(reinterpret_cast<const uint8_t*>(head), m.info)) return;
    if (int(m.info.width) * 2 != hdMovieFile::kWidth || int(m.info.height) * 2 != hdMovieFile::kHeight) return;
    for (const Movie& o : list) // the same movie can be on several discs
      if (o.info.size == m.info.size && o.info.frames == m.info.frames) return;
    const size_t slash = m.name.find_last_of("\\/");
    m.intro = _strnicmp(m.name.c_str() + (slash == std::string::npos ? 0 : slash + 1), "I00_F00", 7) == 0; // the last letter is the language
    list.push_back(std::move(m));
  }

  // All movies, the one shown at the first start first. Loose files: DATA\MOVIES and disks\EMPEROR2..4\MOVIES,
  // archives: disks\EMPEROR2..4\MOVIES0001.RFD (stored uncompressed).
  static std::vector<Movie> findMovies(const fs::path& gameDir)
  {
    std::vector<Movie> list;
    std::error_code ec;
    std::vector<fs::path> folders = { gameDir / L"DATA" }, discs;
    for (const auto& e : fs::directory_iterator(gameDir.parent_path() / L"disks", ec)) discs.push_back(e.path());
    std::sort(discs.begin(), discs.end());
    folders.insert(folders.end(), discs.begin(), discs.end());
    for (const fs::path& folder : folders)
    {
      std::vector<fs::path> loose;
      for (const auto& e : fs::directory_iterator(folder / L"MOVIES", ec))
        if (_wcsicmp(e.path().extension().c_str(), L".bik") == 0) loose.push_back(e.path());
      std::sort(loose.begin(), loose.end());
      for (const fs::path& p : loose)
      {
        std::ifstream f(p, std::ios::binary);
        addMovie(list, f, p, 0, hdTextures::narrow(p.filename().wstring()));
      }
      for (int n : hdCore::archiveNumbers(folder, "MOVIES"))
      {
        const fs::path rfd = hdCore::archivePath(folder, "MOVIES", n, ".RFD");
        std::ifstream f(rfd, std::ios::binary);
        for (const hdCore::Entry& e : hdCore::readIndex(hdCore::archivePath(folder, "MOVIES", n, ".RFH"), rfd))
          if (!(e.flags & 2)) addMovie(list, f, rfd, e.off, e.name);
      }
    }
    std::stable_partition(list.begin(), list.end(), [](const Movie& m) { return m.intro; });
    return list;
  }

  static Status statusOf(const std::vector<Movie>& movies, const fs::path& gameDir)
  {
    Status s;
    for (const Movie& m : movies)
    {
      s.movies++;
      s.frames += int(m.info.frames);
      std::error_code ec;
      const auto size = fs::file_size(m.target(gameDir), ec);
      if (ec) continue;
      s.moviesDone++;
      s.framesDone += int(m.info.frames);
      s.bytes += size;
    }
    return s;
  }

  Status status(const fs::path& gameDir) { return statusOf(findMovies(gameDir), gameDir); }

  // Second model, true to the picture (made by tools/hdmovie-model/convert_model.py)
  static const wchar_t kCareful[] = L"emperorspice-general-x2";

  // The game's own binkw32.dll decodes the movie, without sound.
  class BinkReader
  {
  public:
    std::string open(const fs::path& gameDir, const Movie& movie)
    {
      dll_ = LoadLibraryW((gameDir / L"binkw32.dll").c_str());
      if (!dll_) return "binkw32.dll not loaded (error " + std::to_string(GetLastError()) + ")";
      auto get = [&](const char* n, auto& f) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(dll_, n))); return f != nullptr; };
      if (!get("_BinkOpen@8", open_) || !get("_BinkClose@4", close_) || !get("_BinkDoFrame@4", doFrame_) ||
          !get("_BinkNextFrame@4", next_) || !get("_BinkCopyToBuffer@28", copy_))
        return "unknown binkw32.dll";
      // Like the game: a file handle instead of a name, at the start of the movie. Works for archives and any path.
      file_ = CreateFileW(movie.file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
      if (file_ == INVALID_HANDLE_VALUE || SetFilePointer(file_, LONG(movie.offset), nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
        return "cannot read " + movie.name;
      bink_ = open_(file_, 0x800000 /* BINKFILEHANDLE */);
      return bink_ ? "" : "Bink cannot open " + movie.name;
    }
    // Next frame as XRGB
    void read(std::vector<uint32_t>& px, int w, int h)
    {
      if (count_++ > 0) next_(bink_);
      doFrame_(bink_);
      px.assign(size_t(w) * h, 0);
      copy_(bink_, px.data(), w * 4, uint32_t(h), 0, 0, 3 /* BINKSURFACE32 */ | 0x80000000u /* BINKCOPYALL */);
    }
    ~BinkReader()
    {
      if (bink_) close_(bink_);
      if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
      if (dll_) FreeLibrary(dll_);
    }

  private:
    HMODULE dll_ = nullptr;
    HANDLE file_ = INVALID_HANDLE_VALUE;
    void* bink_ = nullptr;
    int count_ = 0;
    void*(__stdcall* open_)(void*, uint32_t) = nullptr;
    void(__stdcall* close_)(void*) = nullptr;
    int(__stdcall* doFrame_)(void*) = nullptr;
    void(__stdcall* next_)(void*) = nullptr;
    int(__stdcall* copy_)(void*, void*, int, uint32_t, uint32_t, uint32_t, uint32_t) = nullptr;
  };

  static hdImage::Img toImg(const std::vector<uint32_t>& px, int w, int h)
  {
    hdImage::Img im(w, h, 3);
    for (size_t i = 0; i < px.size(); i++)
      for (int k = 0; k < 3; k++) im.d[i * 3 + size_t(k)] = float((px[i] >> (16 - 8 * k)) & 255);
    return im;
  }

  // Half size with a Lanczos-3 filter (12 taps for exactly 2:1)
  static hdImage::Img halve(const std::vector<uint32_t>& px, int w, int h)
  {
    static const std::vector<float> taps = [] {
      std::vector<float> t(12);
      float sum = 0;
      for (int i = 0; i < 12; i++)
      {
        const double x = (i - 5.5) / 2, a = 3.14159265358979 * x;
        t[size_t(i)] = float(3 * std::sin(a) * std::sin(a / 3) / (a * a));
        sum += t[size_t(i)];
      }
      for (float& v : t) v /= sum;
      return t;
    }();
    const int w2 = w / 2, h2 = h / 2;
    hdImage::Img mid(w2, h, 3), out(w2, h2, 3);
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w2; x++)
        for (int i = 0; i < 12; i++)
        {
          const uint32_t p = px[size_t(y) * w + std::clamp(2 * x - 5 + i, 0, w - 1)];
          for (int k = 0; k < 3; k++) mid.at(x, y, k) += taps[size_t(i)] * float((p >> (16 - 8 * k)) & 255);
        }
    for (int y = 0; y < h2; y++)
      for (int i = 0; i < 12; i++)
      {
        const int sy = std::clamp(2 * y - 5 + i, 0, h - 1);
        for (int x = 0; x < w2 * 3; x++) out.d[size_t(y) * w2 * 3 + x] += taps[size_t(i)] * mid.d[size_t(sy) * w2 * 3 + x];
      }
    return out;
  }

  // Slight sharpening (3x3), in 8 bit
  static std::vector<uint8_t> sharpen(const hdImage::Img& im, float amount)
  {
    std::vector<uint8_t> out(im.d.size());
    const int row = im.w * 3;
    for (int y = 0; y < im.h; y++)
    {
      const float* c = &im.d[size_t(y) * row];
      const float* a = &im.d[size_t(std::max(0, y - 1)) * row];
      const float* b = &im.d[size_t(std::min(im.h - 1, y + 1)) * row];
      for (int x = 0; x < row; x++)
      {
        const int l = x >= 3 ? x - 3 : x, r = x < row - 3 ? x + 3 : x;
        const float blur = (4 * c[x] + 2 * (c[l] + c[r] + a[x] + b[x]) + a[l] + a[r] + b[l] + b[r]) / 16;
        out[size_t(y) * row + x] = uint8_t(std::clamp(c[x] + amount * (c[x] - blur) + 0.5f, 0.0f, 255.0f));
      }
    }
    return out;
  }

  // work(0) ... work(count - 1) at the same time, one thread each; returns the first error
  static std::string together(int count, const std::function<std::string(int)>& work)
  {
    std::vector<std::string> errors(static_cast<size_t>(count));
    std::vector<std::thread> threads;
    for (int i = 0; i < count; i++)
      threads.emplace_back([&, i] {
        try { errors[size_t(i)] = work(i); }
        catch (const std::exception& e) { errors[size_t(i)] = std::string("unexpected error: ") + e.what(); }
      });
    for (std::thread& t : threads) t.join();
    for (const std::string& e : errors)
      if (!e.empty()) return e;
    return "";
  }

  // Makes one movie. `before` = pictures of the movies already finished, for the progress bar.
  static std::string make(const fs::path& toolDir, const fs::path& gameDir, const Movie& movie, int before, hdTextures::Progress& progress)
  {
    const hdMovieFile::Info& info = movie.info;
    const int w = int(info.width), h = int(info.height);
    BinkReader bink;
    std::string err = bink.open(gameDir, movie);
    if (!err.empty()) return err;

    const fs::path dir = gameDir / L"hdmovies", work = dir / L"work", in = work / L"in", out = work / L"out", in2 = work / L"in2", out2 = work / L"out2";
    const fs::path tmp = dir / L"unfinished.mp4", target = movie.target(gameDir);
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::remove(dir / L"realesrgan.log", ec); // so it holds the movie that failed last, not 10 hours of output
    const int total = int(info.frames), kBatch = 60;
    {
      MovieEncoder encoder; // closed before the file is renamed
      err = encoder.open(tmp.wstring(), hdMovieFile::kWidth, hdMovieFile::kHeight, info.fpsNum, info.fpsDen, 3000000);
      if (!err.empty()) return err;
      const int cores = std::clamp(int(std::thread::hardware_concurrency()), 1, 4); // 32-bit launcher: keep memory low
      std::vector<std::vector<uint32_t>> px(static_cast<size_t>(cores));
      std::vector<std::vector<uint8_t>> frames(static_cast<size_t>(cores));
      auto name = [](int i) { char t[16]; snprintf(t, sizeof(t), "%06d.png", i); return std::string(t); };
      for (int first = 0; first < total; first += kBatch)
      {
        if (progress.cancel) return "cancelled";
        fs::remove_all(work, ec);
        for (const fs::path& d : { in, out, in2, out2 }) fs::create_directories(d, ec);
        const int last = std::min(total, first + kBatch);
        for (int i = first; i < last; i += cores)
        {
          const int n = std::min(cores, last - i);
          for (int k = 0; k < n; k++) bink.read(px[size_t(k)], w, h);
          err = together(n, [&](int k) -> std::string {
            const std::vector<uint32_t>& p = px[size_t(k)];
            const bool ok = hdCore::writePng(in / name(i + k), halve(p, w, h)) && hdCore::writePng(in2 / name(i + k), toImg(p, w, h));
            return ok ? "" : "cannot write to " + work.string();
          });
          if (!err.empty()) return err;
        }
        auto poll = [&] {
          int strong = 0, careful = 0;
          for (const auto& e : fs::directory_iterator(out, ec)) { (void)e; strong++; }
          for (const auto& e : fs::directory_iterator(out2, ec)) { (void)e; careful++; }
          progress.done = before + std::min(total - 1, first + (3 * strong + careful) / 4); // about 3/4 of the time is the strong model
          return !progress.cancel.load();
        };
        err = hdTextures::runTool(toolDir, dir / L"realesrgan.log", in, out, poll);
        // In one piece (tile = width): this model is small, and pieces could leave seams.
        if (err.empty() && !progress.cancel) err = hdTextures::runTool(toolDir, dir / L"realesrgan.log", in2, out2, poll, kCareful, 2, w);
        if (progress.cancel) return "cancelled";
        if (!err.empty()) return err;
        for (int i = first; i < last; i += cores)
        {
          if (progress.cancel) return "cancelled";
          const int n = std::min(cores, last - i);
          err = together(n, [&](int k) -> std::string {
            std::vector<uint8_t> careful;
            for (const bool second : { false, true })
            {
              hdCore::Img big;
              if (!hdCore::readPng((second ? out2 : out) / name(i + k), big) || big.w != hdMovieFile::kWidth || big.h != hdMovieFile::kHeight)
                return "Real-ESRGAN produced no result for frame " + std::to_string(i + k);
              (second ? careful : frames[size_t(k)]) = sharpen(big, 0.35f);
            }
            movieBlend::join(frames[size_t(k)], careful, hdMovieFile::kWidth, hdMovieFile::kHeight);
            return "";
          });
          for (int k = 0; k < n && err.empty(); k++) err = encoder.add(frames[size_t(k)].data());
          if (!err.empty()) return err;
        }
        progress.done = before + last;
      }
      err = encoder.finish();
      if (!err.empty()) return err;
    }
    if (!MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) return "cannot rename the finished movie";
    return "";
  }

  static std::string makeAll(const fs::path& toolDir, const fs::path& gameDir, hdTextures::Progress& progress, Result& result)
  {
    const std::vector<Movie> movies = findMovies(gameDir);
    if (movies.empty()) return "no movies found in DATA\\MOVIES and disks";
    const Status start = statusOf(movies, gameDir);
    progress.items = start.movies;
    progress.item = start.moviesDone;
    progress.total = start.frames;
    progress.done = start.framesDone;
    progress.stage = hdTextures::StageUpscaling;
    int before = start.framesDone, failedInARow = 0;
    for (const Movie& m : movies)
    {
      std::error_code ec;
      if (fs::exists(m.target(gameDir), ec)) continue; // finished earlier: this is how it continues
      progress.item++;
      std::string err;
      for (int attempt = 0; attempt < 2; attempt++) // once more: a graphics driver can restart in 10 hours
      {
        progress.done = before;
        try { err = make(toolDir, gameDir, m, before, progress); }
        catch (const std::exception& e) { err = std::string("unexpected error: ") + e.what(); }
        if (err.empty() || progress.cancel) break;
      }
      if (progress.cancel && !err.empty()) return "cancelled";
      before += int(m.info.frames);
      progress.done = before;
      if (err.empty())
      {
        failedInARow = 0;
        result.movies++;
        result.introMade |= m.intro;
        continue;
      }
      result.failed++;
      result.errors += m.name + ": " + err + "\n";
      if (++failedInARow == 3 || movies.size() == 1) return err; // not the fault of one movie
    }
    return result.movies == 0 && result.failed > 0 ? result.errors : "";
  }

  void removeAll(const fs::path& gameDir)
  {
    std::error_code ec;
    for (const Movie& m : findMovies(gameDir)) fs::remove(m.target(gameDir), ec);
  }

  std::wstring generate(const fs::path& toolDir, const fs::path& gameDir, hdTextures::Progress& progress, Result& result)
  {
    std::error_code ec;
    const fs::path careful = toolDir / L"models" / kCareful;
    if (!hdTextures::toolAvailable(toolDir) || !fs::exists(careful.wstring() + L".param", ec) || !fs::exists(careful.wstring() + L".bin", ec))
      return L"Real-ESRGAN not found in " + toolDir.wstring();
    const ULONGLONG t0 = GetTickCount64();
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::string err;
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED); // takes hours: the PC must not fall asleep
    try { err = makeAll(toolDir, gameDir, progress, result); }
    catch (const std::exception& e) { err = std::string("unexpected error: ") + e.what(); }
    SetThreadExecutionState(ES_CONTINUOUS);
    if (SUCCEEDED(co)) CoUninitialize();
    fs::remove_all(gameDir / L"hdmovies" / L"work", ec);
    fs::remove(gameDir / L"hdmovies" / L"unfinished.mp4", ec);
    result.seconds = double(GetTickCount64() - t0) / 1000;
    progress.stage = hdTextures::StageDone;
    return hdTextures::widen(err);
  }
}
