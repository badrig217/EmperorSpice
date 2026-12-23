#pragma once
// emperor_launcher.txt in the game folder (next to emperor.txt): what the launcher did - start, applying the
// graphics pack / fonts / mods / HD textures, the graphics workshop, starting the game. Only with the
// debug log on (Troubleshooting > "Debug log"); otherwise nothing is written and an old file is removed.
// Not "launcher.txt": the v1.09 patch installs its own LAUNCHER.TXT in the same folder, and we hold our
// file open while the patch runs.
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>

namespace launcherLog
{
  inline std::mutex& lock() { static std::mutex m; return m; }
  inline FILE*& file() { static FILE* f = nullptr; return f; }
  inline bool& enabled() { static bool e = false; return e; }

  inline std::filesystem::path& filePath() { static std::filesystem::path p; return p; }
  inline std::string& pending() { static std::string s; return s; } // lines from before the game folder existed

  // Writes a finished line. Before the first installation there is no game folder yet: the lines are kept
  // until the installer has created it. Call with the lock held.
  inline void put(const std::string& line)
  {
    if (!file())
    {
      pending() += line;
      std::error_code ec;
      if (!std::filesystem::is_directory(filePath().parent_path(), ec)) return;
      file() = _wfopen(filePath().c_str(), L"wb");
      if (!file()) return;
      fputs(pending().c_str(), file());
      pending().clear();
    }
    else
      fputs(line.c_str(), file());
    fflush(file());
  }

  // Call once the game folder and the setting are known. Starts a new file each launcher start.
  inline void open(const std::filesystem::path& gameDir, bool on)
  {
    std::lock_guard<std::mutex> g(lock());
    if (file()) { fclose(file()); file() = nullptr; }
    enabled() = on;
    pending().clear();
    filePath() = gameDir / L"emperor_launcher.txt";
    if (!on) { std::error_code ec; std::filesystem::remove(filePath(), ec); return; }
    file() = _wfopen(filePath().c_str(), L"wb");
  }

  inline void write(const char* format, ...)
  {
    std::lock_guard<std::mutex> g(lock());
    if (!enabled()) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[32];
    snprintf(stamp, sizeof(stamp), "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a, a2;
    va_start(a, format);
    va_copy(a2, a);
    const int n = vsnprintf(nullptr, 0, format, a);
    va_end(a);
    std::string text(size_t(n > 0 ? n : 0) + 1, '\0');
    vsnprintf(text.data(), text.size(), format, a2);
    va_end(a2);
    text.back() = '\n'; // was the terminating zero
    put(stamp + text);
  }

  // UTF-8 for paths and messages
  inline std::string utf8(const std::wstring& w)
  {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
  }
}
