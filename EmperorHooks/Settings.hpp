#pragma once
#include <string>
#include <optional>
#include <windows.h>
#include "Error.hpp"


class Settings
{
public:

  bool fullscreen = true;
  bool hostGame = true;
  std::string serverAddress = "host IP or hostname";

  bool pauseOnStartup = false;
  bool forceCursorVisible = false;
  bool disableCursorCapture = false;

  // Custom game resolution. Defaults to the lowest widescreen mode (1280x720) so the game
  // looks right out of the box on a modern display without the fonts getting tiny.
  int screenWidth = 1280;
  int screenHeight = 720;

  // Proper widescreen: correct the 3D projection so the battlefield renders at the real
  // screen aspect instead of stretching the original 4:3 image. On by default now that the
  // in-game HUD and menus line up properly at 16:9.
  bool widescreen = true;

  // The 4:3 front-end screens (campaign star-map, Mentat briefing, videos). true = letterbox them
  // into a centred 4:3 box so they keep their aspect (black bars at the sides); false = stretch them
  // to fill the widescreen. Only matters when widescreen is on. Default keeps the 4:3 bars.
  bool pillarbox = true;

  // Cutscene (Bink FMV) aspect in widescreen. true = pillarbox the movies into a centred 4:3 box (black
  // bars at the sides) so they keep their original aspect; false = stretch them to fill 16:9. Default is
  // 4:3, since the movies are 4:3 and stretching distorts them; players who prefer the wide look turn it off.
  bool cutscene43 = true;

  // Render at ScreenWidth/ScreenHeight but keep the Windows desktop at its native resolution, stretching
  // the rendered frame up to fill the screen on present (the way dgVoodoo does it). Lets a 4K user keep a
  // crisp native desktop while the in-game fonts stay large. When false we instead switch the display mode
  // to ScreenWidth/ScreenHeight and let the monitor do the upscaling (reshuffles the desktop).
  bool upscaleToDesktop = false;

  // Framerate-normalized smooth map scrolling: scale the map scroll/pan by the real frame time so it
  // stays smooth instead of stepping a fixed amount per frame. On by default.
  bool smoothScroll = true;

  // Launcher UI language: "de", "en", or empty (not chosen yet - follow the Windows language).
  std::string language;

  // Emperor Spice graphics pack: dgVoodoo2 (16x texture filtering) + ReShade (SMAA, contrast, sharpening).
  // The launcher copies the bundled files into the game folder when on, and removes them when off.
  bool graphicsPack = true;

  // Look of the graphics pack: 0 = "Modern" (SMAA, contrast, sharpening), 1 = "HD" (2x supersampling in
  // dgVoodoo, ambient occlusion + indirect light (Glamarye), bloom, CAS sharpening). Launcher only.
  int graphicsStyle = 0;

  // Grafik-Werkstatt: use the AI-upscaled HD textures (made by the launcher on request, see
  // EmperorLauncher/TextureWorkshop.hpp). Off until the player has generated them. Launcher only.
  bool hdTextures = false;

  // Show the HD versions of the cutscenes (made by the launcher on request, see EmperorLauncher/MovieWorkshop.hpp).
  bool hdMovies = false;

  // Single-player money cheat (Ctrl+Shift+M = +25,000 credits). Off by default, never active in multiplayer.
  bool moneyCheat = false;

  // The player's group orders use the game's own formation (common speed, arrive together).
  // J switches it on/off in the game. Each player's own choice in multiplayer.
  bool groupMove = true;

  // Blocked units wait less and the path search avoids blocked group members. Changes the simulation:
  // must be the same for all players in multiplayer.
  bool pathTuning = true;

  // Calmer radar: fog at the edge of sight (cliffs) does not flicker. Display only. On by default.
  bool radarCalm = true;

  // Automatic saves in single player battles, every autoSaveMinutes of played time (EmperorHooks/AutoSave.cpp).
  // Off by default while we test.
  bool autoSave = false;
  int autoSaveMinutes = 5;

  // Debug log: data\emperor.txt with everything we record - game messages, system profile, crash report,
  // hang watchdog, memory, stutters (PerfLog), texture loads until the first mission - plus emperor_launcher.txt.
  // Off = nothing is written. On by default for now while we test; decide before the release.
  bool debugLog = true;

  // Launcher look: 0 = like Windows (light or dark app mode), 1 = light, 2 = dark. Launcher only.
  int launcherTheme = 0;

  // Large in-game text: the game's two text fonts at 2x size (Emperor Spice HD fonts). Off by default.
  bool largeFont = false;

  // Pack the loose files from the launcher's "mods" folder into game archives at launch (launcher only).
  bool mods = true;

  // Farthest camera zoom in percent of the original (100 = original, 150, 200).
  int cameraZoom = 100;

public:
  void readSettings()
  {
    HKEY key = nullptr;
    HRESULT result = RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\WestwoodRedirect\\Emperor\\LauncherCustomSettings", 0, KEY_READ, &key);
    if (FAILED(result))
      return;

    std::optional<std::string> fullscreenTemp = regReadString(key, "DoFullscreen");
    if (fullscreenTemp)
      fullscreen = *fullscreenTemp == "1";

    std::optional<std::string> hostGameTemp = regReadString(key, "HostGame");
    if (hostGameTemp)
      hostGame = *hostGameTemp == "1";

    std::optional<std::string> serverAddressTemp = regReadString(key, "ServerAddress");
    if (serverAddressTemp)
      serverAddress = *serverAddressTemp;

    std::optional<std::string> pauseOnStartupTemp = regReadString(key, "PauseOnStartup");
    if (pauseOnStartupTemp)
      pauseOnStartup = *pauseOnStartupTemp == "1";

    std::optional<std::string> forceCursorVisibleTemp = regReadString(key, "ForceCursorVisible");
    if (forceCursorVisibleTemp)
      forceCursorVisible = *forceCursorVisibleTemp == "1";

    std::optional<std::string> disableCursorCaptureTemp = regReadString(key, "DisableCursorCapture");
    if (disableCursorCaptureTemp)
      disableCursorCapture = *disableCursorCaptureTemp == "1";

    std::optional<std::string> screenWidthTemp = regReadString(key, "ScreenWidth");
    if (screenWidthTemp)
    {
      try { screenWidth = std::stoi(*screenWidthTemp); }
      catch (...) {}
    }

    std::optional<std::string> screenHeightTemp = regReadString(key, "ScreenHeight");
    if (screenHeightTemp)
    {
      try { screenHeight = std::stoi(*screenHeightTemp); }
      catch (...) {}
    }

    std::optional<std::string> widescreenTemp = regReadString(key, "Widescreen");
    if (widescreenTemp)
      widescreen = *widescreenTemp == "1";

    std::optional<std::string> pillarboxTemp = regReadString(key, "Pillarbox");
    if (pillarboxTemp)
      pillarbox = *pillarboxTemp == "1";

    std::optional<std::string> cutscene43Temp = regReadString(key, "Cutscene43");
    if (cutscene43Temp)
      cutscene43 = *cutscene43Temp == "1";

    std::optional<std::string> upscaleToDesktopTemp = regReadString(key, "UpscaleToDesktop");
    if (upscaleToDesktopTemp)
      upscaleToDesktop = *upscaleToDesktopTemp == "1";

    std::optional<std::string> smoothScrollTemp = regReadString(key, "SmoothScroll");
    if (smoothScrollTemp)
      smoothScroll = *smoothScrollTemp == "1";

    std::optional<std::string> languageTemp = regReadString(key, "Language");
    if (languageTemp)
      language = *languageTemp;

    std::optional<std::string> graphicsPackTemp = regReadString(key, "GraphicsPack");
    if (graphicsPackTemp)
      graphicsPack = *graphicsPackTemp == "1";

    std::optional<std::string> graphicsStyleTemp = regReadString(key, "GraphicsStyle");
    if (graphicsStyleTemp)
      graphicsStyle = *graphicsStyleTemp == "1" ? 1 : 0;

    std::optional<std::string> cameraZoomTemp = regReadString(key, "CameraZoom");
    if (cameraZoomTemp)
    {
      try { cameraZoom = std::stoi(*cameraZoomTemp); }
      catch (...) {}
    }

    std::optional<std::string> moneyCheatTemp = regReadString(key, "MoneyCheat");
    if (moneyCheatTemp)
      moneyCheat = *moneyCheatTemp == "1";

    std::optional<std::string> groupMoveTemp = regReadString(key, "GroupMove");
    if (groupMoveTemp)
      groupMove = *groupMoveTemp == "1";

    std::optional<std::string> pathTuningTemp = regReadString(key, "PathTuning");
    if (pathTuningTemp)
      pathTuning = *pathTuningTemp == "1";

    std::optional<std::string> radarCalmTemp = regReadString(key, "RadarCalm");
    if (radarCalmTemp)
      radarCalm = *radarCalmTemp == "1";

    std::optional<std::string> autoSaveTemp = regReadString(key, "AutoSave");
    if (autoSaveTemp)
      autoSave = *autoSaveTemp == "1";

    std::optional<std::string> autoSaveMinutesTemp = regReadString(key, "AutoSaveMinutes");
    if (autoSaveMinutesTemp)
    {
      try { autoSaveMinutes = std::stoi(*autoSaveMinutesTemp); }
      catch (...) {}
    }

    std::optional<std::string> themeTemp = regReadString(key, "LauncherTheme");
    if (themeTemp)
      launcherTheme = atoi(themeTemp->c_str());

    std::optional<std::string> debugLogTemp = regReadString(key, "DebugLog");
    if (!debugLogTemp)
      debugLogTemp = regReadString(key, "LogFile"); // earlier test builds: "Log file" box
    if (debugLogTemp)
      debugLog = *debugLogTemp == "1";

    std::optional<std::string> hdTexturesTemp = regReadString(key, "HDTextures");
    if (hdTexturesTemp)
      hdTextures = *hdTexturesTemp == "1";

    std::optional<std::string> hdMoviesTemp = regReadString(key, "HDMovies");
    if (hdMoviesTemp)
      hdMovies = *hdMoviesTemp == "1";

    std::optional<std::string> modsTemp = regReadString(key, "Mods");
    if (modsTemp)
      mods = *modsTemp == "1";

    std::optional<std::string> largeFontTemp = regReadString(key, "LargeFont");
    if (largeFontTemp)
      largeFont = *largeFontTemp == "1";

    RegCloseKey(key);
  }

  void writeSettings()
  {
    HKEY key = nullptr;
    HRESULT result = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\WestwoodRedirect\\Emperor\\LauncherCustomSettings", 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr);
    release_assert(result == S_OK && key);

    regWriteString(key, "DoFullscreen", fullscreen ? "1" : "0");
    regWriteString(key, "HostGame", hostGame ? "1" : "0");
    regWriteString(key, "ServerAddress", serverAddress);
    regWriteString(key, "PauseOnStartup", pauseOnStartup ? "1" : "0");
    regWriteString(key, "ForceCursorVisible", forceCursorVisible ? "1" : "0");
    regWriteString(key, "DisableCursorCapture", disableCursorCapture ? "1" : "0");
    regWriteString(key, "ScreenWidth", std::to_string(screenWidth));
    regWriteString(key, "ScreenHeight", std::to_string(screenHeight));
    regWriteString(key, "Widescreen", widescreen ? "1" : "0");
    regWriteString(key, "Pillarbox", pillarbox ? "1" : "0");
    regWriteString(key, "Cutscene43", cutscene43 ? "1" : "0");
    regWriteString(key, "UpscaleToDesktop", upscaleToDesktop ? "1" : "0");
    regWriteString(key, "SmoothScroll", smoothScroll ? "1" : "0");
    regWriteString(key, "Language", language);
    regWriteString(key, "GraphicsPack", graphicsPack ? "1" : "0");
    regWriteString(key, "GraphicsStyle", std::to_string(graphicsStyle));
    regWriteString(key, "MoneyCheat", moneyCheat ? "1" : "0");
    regWriteString(key, "GroupMove", groupMove ? "1" : "0");
    regWriteString(key, "PathTuning", pathTuning ? "1" : "0");
    regWriteString(key, "RadarCalm", radarCalm ? "1" : "0");
    regWriteString(key, "AutoSave", autoSave ? "1" : "0");
    regWriteString(key, "AutoSaveMinutes", std::to_string(autoSaveMinutes));
    regWriteString(key, "CameraZoom", std::to_string(cameraZoom));
    regWriteString(key, "LargeFont", largeFont ? "1" : "0");
    regWriteString(key, "Mods", mods ? "1" : "0");
    regWriteString(key, "HDTextures", hdTextures ? "1" : "0");
    regWriteString(key, "HDMovies", hdMovies ? "1" : "0");
    regWriteString(key, "DebugLog", debugLog ? "1" : "0");
    regWriteString(key, "LauncherTheme", std::to_string(launcherTheme));

    RegCloseKey(key);
  }

private:
  std::optional<std::string> regReadString(HKEY key, std::string valueName)
  {
    DWORD type = 0;
    DWORD size = 0;
    LSTATUS status = RegGetValueA(key, nullptr, valueName.c_str(), RRF_RT_REG_SZ, &type, nullptr, &size);
    if (status != ERROR_SUCCESS)
      return std::nullopt;

    std::string value(size, '\0');
    status = RegGetValueA(key, nullptr, valueName.c_str(), RRF_RT_REG_SZ, &type, reinterpret_cast<PBYTE>(value.data()), &size);
    if (status != ERROR_SUCCESS)
      return std::nullopt;

    value.resize(strlen(value.c_str()));
    return value;
  }

  void regWriteString(HKEY key, std::string valueName, std::string value)
  {
    RegSetKeyValueA(key, nullptr, valueName.c_str(), REG_SZ, value.c_str(), DWORD(value.size()));
  }
};