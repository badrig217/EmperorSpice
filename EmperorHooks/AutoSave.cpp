#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <detours.h>
#include "AutoSave.hpp"
#include "AutoSaveName.hpp"
#include "GameMessage.hpp"
#include "GameState.hpp"
#include "Log.hpp"

// Game.exe 1.09 (see docs/reverse-engineering.md, "Saving a running battle"):
//   0x47e940  BattleManager::Tick(char, char* ticked) (thiscall on [0x817c0c], ret 8): one logic step, false = battle over.
//             Right after it returned nothing of the simulation is running - the safe moment to save.
//   0x480bc0  BattleManager::Save(file) (thiscall, ret 4): writes the complete save, what the save menu calls.
//   0x405aa0  ResourceManager::OpenFile(dirKey, name, mode, 0) (thiscall on [0x7d75b8], ret 0x10), 0 = failed
//   0x404030  ResourceManager::CloseFile(file**) (thiscall, ret 4)
//   0x405a50  ResourceManager::GetPath(dirKey) (thiscall, ret 4), "SAVED_GAMES" -> data\saves
//   0x574ca0  MapDisplayName(folderName) (cdecl): wide text, 0 without a #tag, "ERR: ..." if unknown
//   0x5344e0 / 0x5356a0 / 0x535450  setup [0x7d75d4]: game type (3 = multiplayer) / player side / map folder name
//   0x597bb0  sides [0x817c00]: side object by index, +4 = house (0 Atreides, 1 Ordos, 2 Harkonnen)
namespace
{
  struct CodeCheck { uintptr_t va; uint8_t bytes[7]; };
  const CodeCheck kChecks[] = {
    { 0x0047e940, { 0x56, 0x8B, 0xF1, 0x8A, 0x86, 0x80, 0x00 } },
    { 0x00480bc0, { 0x6A, 0xFF, 0x68, 0xA2, 0x59, 0x5C, 0x00 } },
    { 0x00405aa0, { 0x8B, 0x44, 0x24, 0x04, 0x56, 0x33, 0xF6 } },
    { 0x00404030, { 0x56, 0x8B, 0x74, 0x24, 0x08, 0x8B, 0x0E } },
    { 0x00405a50, { 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x85 } },
    { 0x00574ca0, { 0x83, 0xEC, 0x08, 0x56, 0x8B, 0x74, 0x24 } },
    { 0x00535450, { 0x8B, 0x41, 0x18, 0xC3, 0x90, 0x90, 0x90 } },
  };

  const size_t kKeepPerBattle = 3; // newest automatic saves kept of the same map and house
  const size_t kKeepTotal = 12;    // and of all together
  const char kListName[] = "EmperorSpice_autosaves.txt"; // which files are ours, in the saves folder

  typedef char(__fastcall* Tick_t)(void* self, void* edx, char arg, char* ticked);
  Tick_t realTick = reinterpret_cast<Tick_t>(0x0047e940);

  bool gGerman = false;
  DWORD gIntervalMs = 0;

  // The battle being timed
  uintptr_t gHud = 0, gNet = 0;
  int gLastFrame = -1;
  DWORD gLastTime = 0, gPlayedMs = 0;

  template <class T> T global(uintptr_t va) { return *reinterpret_cast<T volatile*>(va); }

  bool singlePlayer()
  {
    uintptr_t net = gameState::netManager();
    void* setup = global<void*>(0x007d75d4);
    return net && setup && *reinterpret_cast<volatile uint8_t*>(net + 0x24) == 0 && global<uint8_t>(0x00b7da25) == 0 &&
           reinterpret_cast<int(__thiscall*)(void*)>(0x005344e0)(setup) != 3;
  }

  // --- our own files --------------------------------------------------------------------------------
  // The list remembers size and write time. A file that no longer matches was written by the player
  // (saved over one of our names) and is never deleted.
  struct Entry { std::string battle, file; unsigned long long size = 0, time = 0; };

  bool stat(const std::string& path, Entry& e)
  {
    WIN32_FILE_ATTRIBUTE_DATA d = {};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
      return false;
    e.size = (static_cast<unsigned long long>(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
    e.time = (static_cast<unsigned long long>(d.ftLastWriteTime.dwHighDateTime) << 32) | d.ftLastWriteTime.dwLowDateTime;
    return true;
  }

  std::vector<Entry> readList(const std::string& dir)
  {
    std::vector<Entry> list;
    FILE* f = fopen((dir + kListName).c_str(), "r");
    if (!f)
      return list;
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
      Entry e;
      char battle[128] = {}, file[256] = {};
      if (sscanf(line, "%llu|%llu|%127[^|]|%255[^|\r\n]", &e.size, &e.time, battle, file) != 4)
        continue;
      e.battle = strncmp(battle, "Auto ", 5) == 0 ? battle + 5 : battle; // first test build wrote "Auto ..."
      e.file = file;
      if (e.file.find_first_of("\\/:") == std::string::npos) // only ever files in the saves folder
        list.push_back(e);
    }
    fclose(f);
    return list;
  }

  void writeList(const std::string& dir, const std::vector<Entry>& list)
  {
    FILE* f = fopen((dir + kListName).c_str(), "w");
    if (!f)
    {
      Log("AutoSave: cannot write %s\n", kListName);
      return;
    }
    for (const Entry& e : list)
      fprintf(f, "%llu|%llu|%s|%s\n", e.size, e.time, e.battle.c_str(), e.file.c_str());
    fclose(f);
  }

  // Adds the new save and removes the oldest automatic ones.
  void rotate(const std::string& dir, const Entry& added)
  {
    std::vector<Entry> list;
    for (const Entry& e : readList(dir))
    {
      Entry now;
      if (e.file != added.file && stat(dir + e.file, now) && now.size == e.size && now.time == e.time)
        list.push_back(e);
    }
    list.push_back(added); // oldest first

    std::vector<Entry> keep; // newest first
    size_t sameBattle = 0;
    for (size_t i = list.size(); i-- > 0;)
    {
      const Entry& e = list[i];
      bool same = e.battle == added.battle;
      if ((!same || sameBattle < kKeepPerBattle) && keep.size() < kKeepTotal)
      {
        sameBattle += same;
        keep.push_back(e);
      }
      else if (DeleteFileA((dir + e.file).c_str()))
        Log("AutoSave: removed old automatic save \"%s\"\n", e.file.c_str());
      else
        keep.push_back(e); // in use: try again next time
    }
    writeList(dir, std::vector<Entry>(keep.rbegin(), keep.rend()));
  }

  // --- saving ---------------------------------------------------------------------------------------
  struct Battle { int house; std::string map; };

  Battle currentBattle()
  {
    void* setup = global<void*>(0x007d75d4);
    void* sides = global<void*>(0x00817c00);
    int side = reinterpret_cast<int(__thiscall*)(void*)>(0x005356a0)(setup);
    const char* map = reinterpret_cast<const char*(__thiscall*)(void*)>(0x00535450)(setup);
    char* sideObj = sides && side >= 0 && side < 16 ? static_cast<char*>(reinterpret_cast<void*(__thiscall*)(void*, int)>(0x00597bb0)(sides, side)) : nullptr;
    int house = sideObj ? *reinterpret_cast<int*>(sideObj + 4) : -1;
    const wchar_t* display = map ? reinterpret_cast<const wchar_t*(__cdecl*)(const char*)>(0x00574ca0)(map) : nullptr;
    return { house, autoSaveName::mapLabel(map ? map : "", display, gGerman) };
  }

  void save(void* battle)
  {
    void* resources = global<void*>(0x007d75b8);
    const char* path = resources ? reinterpret_cast<const char*(__thiscall*)(void*, const char*)>(0x00405a50)(resources, "SAVED_GAMES") : nullptr;
    if (!path || !*path)
    {
      Log("AutoSave: no saves folder\n");
      return;
    }
    std::string dir = path;
    if (dir.back() != '\\')
      dir += '\\';
    CreateDirectoryA(dir.c_str(), nullptr);

    Entry added;
    const Battle current = currentBattle();
    added.battle = autoSaveName::battleName(current.house, current.map);
    SYSTEMTIME t;
    GetLocalTime(&t);
    const std::string name = autoSaveName::fileName(current.house, current.map, autoSaveName::timeText(t.wDay, t.wMonth, t.wHour, t.wMinute));
    added.file = name + ".igs";
    for (int n = 2; GetFileAttributesA((dir + added.file).c_str()) != INVALID_FILE_ATTRIBUTES; n++) // never overwrite
      added.file = name + " " + std::to_string(n) + ".igs";

    LARGE_INTEGER freq, start, end;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    bool ok = false;
    void* file = reinterpret_cast<void*(__thiscall*)(void*, const char*, const char*, const char*, int)>(0x00405aa0)(
      resources, "SAVED_GAMES", added.file.c_str(), "wb", 0);
    if (file)
    {
      ok = reinterpret_cast<char(__thiscall*)(void*, void*)>(0x00480bc0)(battle, file) != 0;
      reinterpret_cast<void(__thiscall*)(void*, void**)>(0x00404030)(resources, &file);
    }
    QueryPerformanceCounter(&end);

    if (!ok || !stat(dir + added.file, added) || !added.size)
    {
      Log("AutoSave: saving \"%s\" FAILED\n", added.file.c_str());
      DeleteFileA((dir + added.file).c_str()); // our own new, incomplete file (the name was free before)
      showGameMessage(gGerman ? "Automatisches Speichern fehlgeschlagen" : "Automatic save failed");
      return;
    }
    Log("AutoSave: saved \"%s\" (%llu KB, %.0f ms, tick %d)\n", added.file.c_str(), added.size / 1024,
        double(end.QuadPart - start.QuadPart) * 1000.0 / double(freq.QuadPart), gameState::gameFrame());
    rotate(dir, added);
    showGameMessage(gGerman ? "Automatisch gespeichert" : "Game saved automatically");
  }

  char __fastcall myTick(void* self, void* edx, char arg, char* ticked)
  {
    char alive = realTick(self, edx, arg, ticked);
    if (!alive || !ticked || !*ticked)
      return alive; // battle over, or no logic step this time

    uintptr_t hud = global<uintptr_t>(0x00817c0c), net = gameState::netManager();
    if (hud != reinterpret_cast<uintptr_t>(self) || !singlePlayer())
      return alive;

    const int frame = gameState::gameFrame();
    const DWORD now = GetTickCount();
    if (hud != gHud || net != gNet || frame != gLastFrame + 1) // new battle or save loaded: count from zero
    {
      gHud = hud, gNet = net;
      gPlayedMs = 0;
      gLastTime = now;
    }
    gLastFrame = frame;
    // Played time only: while a menu is open there are no logic steps, so a long gap is a pause.
    const DWORD gap = now - gLastTime;
    gLastTime = now;
    gPlayedMs += gap < 1000 ? gap : 0;

    // [battle+0x54]: the battle is ending (won, lost or left) - the game would load right into the end.
    if (gPlayedMs >= gIntervalMs && *(static_cast<volatile uint8_t*>(self) + 0x54) == 0)
    {
      gPlayedMs = 0; // also after a failure: try again after the next interval, not every tick
      save(self);
      gLastTime = GetTickCount();
    }
    return alive;
  }
}

void initAutoSave(bool enabled, int minutes, bool german)
{
  if (!enabled)
  {
    Log("AutoSave: off\n");
    return;
  }
  for (const CodeCheck& c : kChecks)
    if (memcmp(reinterpret_cast<const void*>(c.va), c.bytes, sizeof(c.bytes)) != 0)
    {
      Log("AutoSave: unexpected code at %08lX, not hooking\n", (unsigned long)c.va);
      return;
    }
  if (minutes < 1 || minutes > 120)
    minutes = 5;
  gGerman = german;
  gIntervalMs = DWORD(minutes) * 60 * 1000;

  DetourTransactionBegin();
  DetourUpdateThread(GetCurrentThread());
  DetourAttach(&(PVOID&)realTick, reinterpret_cast<PVOID>(myTick));
  LONG e = DetourTransactionCommit();
  Log("AutoSave: %s (every %d min of played time, single player only)\n", e == NO_ERROR ? "on" : "hook FAILED", minutes);
}
