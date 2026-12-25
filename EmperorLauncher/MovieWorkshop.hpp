#pragma once
// Grafik-Werkstatt for the cutscenes (prototype: one movie). Made on the player's PC from the player's own files:
// Bink 640x480 -> halved (the originals hold little detail, the model invents less and sharper) -> Real-ESRGAN
// x4plus -> 1280x960, slightly sharpened -> H.264 in data\hdmovies. EmperorHooks/HdMovie.cpp shows it in the game.
#include <filesystem>
#include <string>
#include "TextureWorkshop.hpp"

namespace hdMovies
{
  namespace fs = std::filesystem;

  struct Result
  {
    double seconds = 0;           // time needed
    int frames = 0;
    unsigned long long bytes = 0; // size of the HD movie
  };

  // The test movie of the prototype exists as HD version.
  bool generated(const fs::path& gameDir);
  // Runs for minutes: call from a worker thread. L"" on success, L"cancelled" or an error text.
  std::wstring generate(const fs::path& toolDir, const fs::path& gameDir, hdTextures::Progress& progress, Result& result);
}
