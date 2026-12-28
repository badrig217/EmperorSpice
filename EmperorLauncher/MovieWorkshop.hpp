#pragma once
// Grafik-Werkstatt for the cutscenes. Made on the player's PC from the player's own files: Bink 640x480 -> two
// Real-ESRGAN models, a strong one on the halved picture and a careful one on the full picture (MovieBlend.hpp)
// -> 1280x960, slightly sharpened -> H.264 in data\hdmovies, one file per movie. EmperorHooks/HdMovie.cpp shows
// them in the game; a movie without HD version is shown as the original. So it can stop and go on at any time.
#include <filesystem>
#include <string>
#include "TextureWorkshop.hpp"

namespace hdMovies
{
  namespace fs = std::filesystem;

  struct Status
  {
    int movies = 0, moviesDone = 0, frames = 0, framesDone = 0;
    unsigned long long bytes = 0; // size of the finished HD movies
  };
  Status status(const fs::path& gameDir);

  struct Result
  {
    double seconds = 0;           // time needed
    int movies = 0, failed = 0;   // made and failed in this run
    bool introMade = false;       // the movie of the first start is new
    std::string errors;           // one line per failed movie
  };
  // Makes all missing HD movies. Runs for hours: call from a worker thread. Finished movies stay when it is
  // cancelled or fails. L"" on success (also with single failed movies), L"cancelled" or an error text.
  std::wstring generate(const fs::path& toolDir, const fs::path& gameDir, hdTextures::Progress& progress, Result& result);
  // Deletes the HD movies, to make them again.
  void removeAll(const fs::path& gameDir);
}
