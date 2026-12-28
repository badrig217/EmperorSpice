#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <map>
#include <unordered_map>
#include <vector>
#include <detours.h>
#ifdef _MSC_VER
#include <intrin.h>
#define CALLER_ADDRESS() reinterpret_cast<uintptr_t>(_ReturnAddress())
#else
#define CALLER_ADDRESS() reinterpret_cast<uintptr_t>(__builtin_return_address(0))
#endif
#include "GroupMove.hpp"
#include "GameMessage.hpp"
#include "Log.hpp"
#include "GameState.hpp"

// Game.exe 1.09 (see docs/reverse-engineering.md, "Built-in formation move and group layout"):
//   0x4ba2a0  battle screen, building the local player's move order (ebp = screen): order type 2 when the
//             formation key (J) is held, 6 with Shift/Ctrl, else 0. Replaced by a call to chooseType.
//   0x4bd254  key handler of the battle screen, action 37 "Formation" (J, or what the player set in the
//             game's options): stores bl = pressed/released in [screen+0x198]. Replaced: a press switches
//             the formation on or off. The game calls it only when the key is meant for the battle.
//             screen: +0x34 64 selected unit ids, +0x184 player side, +0x1b0 target (vec3).
//   order types: 0 = move, 1 = move at common speed, 2 = common speed + every unit keeps its place.
//   0x4c3900  command executor (cdecl, packet): +8 type, +0xc side, +0x14/+0x1c target x/z, +0x30 unit
//             count, +0x34 unit ids. Only watched, for the measurement in the debug log. In single player
//             the order is executed at once, in multiplayer through the command queue 0x50a280.
//   0x562f00  unit move step (thiscall, 1 arg, ret 4; 0 = arrived). Only watched, for the measurement.
//   0x59b350  world->FindObject(int* id) (thiscall on [0x817c00]).
//   unit: +4 object id, +0x0c side, +0x14/+0x1c position x/z (32 world units per tile), +0x70 type.
//         type: +0 category (1 = unit), +0x3bd CanFly.
// The choice is made only on the machine of the player who gives the order and is part of the order, so
// it needs no matching settings in multiplayer.
namespace
{
  const uintptr_t kChooseVa = 0x004ba2a0;
  const uint8_t kChooseOrig[] = { 0x84, 0xC0, 0x74, 0x0A, 0xC7, 0x44, 0x24, 0x24, 0x02, 0x00, 0x00, 0x00, 0xEB, 0x12, 0xA0, 0x04,
                                  0x1D, 0x82, 0x00, 0x24, 0x03, 0xF6, 0xD8, 0x1B, 0xC0, 0x83, 0xE0, 0x06, 0x89, 0x44, 0x24, 0x24 };
  const uintptr_t kKeyVa = 0x004bd254;
  const uint8_t kKeyOrig[] = { 0x88, 0x9E, 0x98, 0x01, 0x00, 0x00 }; // mov [esi+198h],bl
  const uintptr_t kExecVa = 0x004c3900;
  const uint8_t kExecOrig[] = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68, 0xB0, 0x83, 0x5C, 0x00 };
  const uintptr_t kMoveStepVa = 0x00562f00;
  const uint8_t kMoveStepOrig[] = { 0x6A, 0xFF, 0x68, 0x76, 0xC6, 0x5C, 0x00 };

  // Return address of "call 0x4c3900" in the command queue 0x50a280: orders of all human players in a
  // multiplayer game. Logged, so that the logs of two machines can be compared.
  const uintptr_t kQueueCallReturn = 0x0050a285;

  enum { kMove = 0, kMoveCommonSpeed = 1, kMoveFormation = 2, kMoveModifier = 6 };

  const float kTile = 32.0f;
  // in game frames (logic ticks, about 24 per second)
  const int kGoneFrames = 150;      // no move step for this long -> left the group (gave up, destroyed)
  const int kGroupMaxFrames = 7000; // a group order is followed for at most about five minutes
  const int kUpdateEvery = 8;

  typedef void(__cdecl* Exec_t)(uint8_t* packet);
  typedef int(__fastcall* MoveStep_t)(void* self, void* edx, int arg);
  Exec_t realExec = reinterpret_cast<Exec_t>(kExecVa);
  MoveStep_t realMoveStep = reinterpret_cast<MoveStep_t>(kMoveStepVa);

  bool gInstalled = false;
  bool gMeasure = false;
  bool gOn = false; // launcher setting, then the formation key
  bool gKeyIsDown = false;
  bool gShowState = false; // the key was pressed: show the new state with the next frame
  bool gWasInMission = false;

  using gameState::gameFrame;
  using gameState::inMission;

  template <class T> T at(uintptr_t p, uintptr_t off) { return *reinterpret_cast<T*>(p + off); }

  uintptr_t findObject(int* id)
  {
    void* w = *reinterpret_cast<void* volatile*>(0x00817c00);
    return w ? reinterpret_cast<uintptr_t>(reinterpret_cast<void*(__thiscall*)(void*, int*)>(0x0059b350)(w, id)) : 0;
  }

  // The player's own ground units among the ids.
  std::vector<uintptr_t> groundUnits(int* ids, int count, int side)
  {
    std::vector<uintptr_t> units;
    for (int i = 0; i < count; i++)
    {
      uintptr_t u = findObject(&ids[i]);
      uintptr_t t = u ? at<uintptr_t>(u, 0x70) : 0;
      if (t && at<int>(t, 0) == 1 && !at<uint8_t>(t, 0x3bd) && at<int>(u, 0xc) == side)
        units.push_back(u);
    }
    return units;
  }

  int groupType(uintptr_t screen)
  {
    std::vector<uintptr_t> units = groundUnits(reinterpret_cast<int*>(screen + 0x34), 64, at<int>(screen, 0x184));
    if (units.size() < 2)
      return kMove;
    float tx = at<float>(screen, 0x1b0), tz = at<float>(screen, 0x1b8);
    float cx = 0, cz = 0, minX = 1e30f, minZ = 1e30f, maxX = -1e30f, maxZ = -1e30f;
    for (uintptr_t u : units)
    {
      float x = at<float>(u, 0x14), z = at<float>(u, 0x1c);
      cx += x, cz += z;
      minX = std::min(minX, x), maxX = std::max(maxX, x), minZ = std::min(minZ, z), maxZ = std::max(maxZ, z);
    }
    if (tx >= minX - kTile && tx <= maxX + kTile && tz >= minZ - kTile && tz <= maxZ + kTile)
      return kMove; // click inside the group: gather there
    cx /= units.size(), cz /= units.size();
    float r = 0;
    for (uintptr_t u : units)
      r = std::max(r, std::hypot(at<float>(u, 0x14) - cx, at<float>(u, 0x1c) - cz));
    // very scattered: do not carry the gaps to the target, gather there
    return r > kTile * std::max(6.0f, 2.5f * std::sqrt(float(units.size()))) ? kMoveCommonSpeed : kMoveFormation;
  }

  // Our own order that is on its way to the executor (only for the measurement).
  bool gPending = false;
  int gPendingType = 0;

  int __cdecl chooseType(uint8_t* screen)
  {
    bool modifier = (*reinterpret_cast<volatile uint8_t*>(0x00821d04) & 3) != 0;
    int type = modifier ? kMoveModifier : gOn ? groupType(reinterpret_cast<uintptr_t>(screen)) : kMove;
    gPending = true;
    gPendingType = type;
    return type;
  }

  void __fastcall onFormationKey(int pressed)
  {
    if (pressed && !gKeyIsDown) // not again for the key repeat while it is held
    {
      gOn = !gOn;
      gShowState = true;
    }
    gKeyIsDown = pressed != 0;
  }

  // --- Measurement (debug log only) ------------------------------------------------------------------
  struct Member
  {
    uintptr_t unit = 0;
    uint32_t id = 0; // object id: the address can be reused after the unit was destroyed
    int lastStep = 0;
    DWORD arriveWall = 0;
    bool arrived = false, dropped = false;
  };
  struct Group
  {
    int id = 0, type = 0, startFrame = 0;
    DWORD startWall = 0;
    std::vector<Member> members;
  };
  struct MemberRef { int group; size_t index; uint32_t id; };
  std::map<int, Group> gGroups;
  std::unordered_map<uintptr_t, MemberRef> gMemberOf;
  int gNextId = 1;
  int gLastUpdateFrame = -1;

  const char* typeText(int type)
  {
    return type == kMoveFormation ? "Formation" : type == kMoveCommonSpeed ? "gleiches Tempo, sammeln" : "jede Einheit einzeln";
  }

  void dropMember(Member& m)
  {
    if (m.arrived || m.dropped)
      return;
    m.dropped = true;
    auto r = gMemberOf.find(m.unit);
    if (r != gMemberOf.end() && r->second.id == m.id) gMemberOf.erase(r);
  }

  void finishGroup(Group& g, const char* why)
  {
    DWORD now = GetTickCount();
    std::vector<DWORD> times;
    for (Member& m : g.members)
    {
      if (m.arrived)
        times.push_back(m.arriveWall - g.startWall);
      else
        dropMember(m);
    }
    std::sort(times.begin(), times.end());
    int dropped = int(g.members.size() - times.size());
    if (times.empty())
    {
      Log("Gruppe #%d fertig (%s): keine Einheit angekommen, %d ausgeschieden, nach %.1fs [%s]\n", g.id, why, dropped,
          (now - g.startWall) / 1000.0, typeText(g.type));
      return;
    }
    size_t i90 = (times.size() * 9 + 9) / 10 - 1; // 90 % of the arrived units
    Log("Gruppe #%d fertig (%s): %d/%d angekommen, %d ausgeschieden | erste %.1fs, 90%% %.1fs, letzte %.1fs, "
        "Streuung %.1fs [%s]\n",
        g.id, why, (int)times.size(), (int)g.members.size(), dropped, times.front() / 1000.0, times[i90] / 1000.0,
        times.back() / 1000.0, (times[i90] - times.front()) / 1000.0, typeText(g.type));
  }

  void finishAll(const char* why)
  {
    for (auto& kv : gGroups)
      finishGroup(kv.second, why);
    gGroups.clear();
    gMemberOf.clear();
    gLastUpdateFrame = -1;
    gPending = false;
  }

  void update(int now)
  {
    if (now < gLastUpdateFrame) // the frame counter restarts with a new game
      finishAll("neues Spiel");
    if (now == gLastUpdateFrame || now % kUpdateEvery != 0)
      return;
    gLastUpdateFrame = now;
    for (auto it = gGroups.begin(); it != gGroups.end();)
    {
      Group& g = it->second;
      int active = 0;
      for (Member& m : g.members)
      {
        if (m.arrived || m.dropped)
          continue;
        if (now - m.lastStep > kGoneFrames)
          dropMember(m);
        else
          active++;
      }
      if (active && now - g.startFrame <= kGroupMaxFrames)
      {
        ++it;
        continue;
      }
      finishGroup(g, active ? "Zeitlimit" : "alle angekommen oder ausgeschieden");
      it = gGroups.erase(it);
    }
  }

  void __cdecl myExec(uint8_t* p)
  {
    bool fromQueue = CALLER_ADDRESS() == kQueueCallReturn;
    if (!p || !inMission())
    {
      realExec(p);
      return;
    }
    uintptr_t packet = reinterpret_cast<uintptr_t>(p);
    int now = gameFrame();
    update(now);
    // read before the call: the executor turns types 1 and 2 into 0
    int type = at<int>(packet, 8), side = at<int>(packet, 0xc), n = std::clamp(at<int>(packet, 0x30), 0, 64);
    int* ids = reinterpret_cast<int*>(p + 0x34);
    float tx = at<float>(packet, 0x14), tz = at<float>(packet, 0x1c);

    // a new order ends the old group order for these units
    if (!gMemberOf.empty())
      for (int i = 0; i < n; i++)
      {
        uintptr_t u = findObject(&ids[i]);
        auto it = u ? gMemberOf.find(u) : gMemberOf.end();
        if (it == gMemberOf.end())
          continue;
        auto g = gGroups.find(it->second.group);
        if (g != gGroups.end())
          dropMember(g->second.members[it->second.index]);
        else
          gMemberOf.erase(it);
      }

    void* setup = *reinterpret_cast<void* volatile*>(0x007d75d4);
    bool own = gPending && type == gPendingType && setup && side == reinterpret_cast<int(__thiscall*)(void*)>(0x005356a0)(setup);
    if (own || fromQueue)
      Log("Befehl Tick %d: Typ %d, Seite %d, %d Einheiten, Ziel %d,%d\n", now, type, side, n, int(tx / kTile), int(tz / kTile));
    if (!own)
    {
      realExec(p);
      return;
    }
    gPending = false;
    std::vector<uintptr_t> units = type <= kMoveFormation ? groundUnits(ids, n, side) : std::vector<uintptr_t>();
    realExec(p);
    if (units.size() < 2)
      return;

    Group& g = gGroups[gNextId];
    g.id = gNextId++;
    g.type = type;
    g.startFrame = now;
    g.startWall = GetTickCount();
    for (uintptr_t u : units)
    {
      Member m;
      m.unit = u;
      m.id = at<uint32_t>(u, 4);
      m.lastStep = now;
      gMemberOf[u] = { g.id, g.members.size(), m.id };
      g.members.push_back(m);
    }
    Log("Gruppe #%d: %d Einheiten, Ziel %d,%d, Spieltick %d, %s\n", g.id, (int)units.size(), int(tx / kTile), int(tz / kTile), now,
        typeText(type));
  }

  int __fastcall myMoveStep(void* self, void* edx, int arg)
  {
    if (gGroups.empty())
      return realMoveStep(self, edx, arg);
    uintptr_t unit = reinterpret_cast<uintptr_t>(self);
    int now = gameFrame();
    update(now); // may finish groups: look the unit up afterwards
    auto it = gMemberOf.find(unit);
    if (it != gMemberOf.end() && it->second.id != at<uint32_t>(unit, 4))
    {
      gMemberOf.erase(it); // address reused by another object
      it = gMemberOf.end();
    }
    if (it == gMemberOf.end())
      return realMoveStep(self, edx, arg);
    MemberRef ref = it->second;
    int ret = realMoveStep(self, edx, arg);
    auto g = gGroups.find(ref.group);
    if (g == gGroups.end())
      return ret;
    Member& m = g->second.members[ref.index];
    m.lastStep = now;
    if (ret == 0 && !m.dropped)
    {
      m.arrived = true;
      m.arriveWall = GetTickCount();
      gMemberOf.erase(unit);
    }
    return ret;
  }

  bool write(uintptr_t va, const uint8_t* bytes, size_t n)
  {
    void* p = reinterpret_cast<void*>(va);
    DWORD old = 0;
    if (!VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old))
      return false;
    memcpy(p, bytes, n);
    VirtualProtect(p, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, n);
    return true;
  }

  // ebp = screen, order type goes to [esp+24h]; continues at 0x4ba2c0
  bool patchChooser()
  {
    uint8_t code[sizeof(kChooseOrig)];
    memset(code, 0x90, sizeof(code));
    const uint8_t head[] = { 0x55,                     // push ebp
                             0xE8, 0, 0, 0, 0,         // call chooseType
                             0x83, 0xC4, 0x04,         // add esp,4
                             0x89, 0x44, 0x24, 0x24,   // mov [esp+24h],eax
                             0xEB, 0x11 };             // jmp 4BA2C0h
    memcpy(code, head, sizeof(head));
    int32_t rel = int32_t(reinterpret_cast<uintptr_t>(&chooseType) - (kChooseVa + 6));
    memcpy(code + 2, &rel, 4);
    return write(kChooseVa, code, sizeof(code));
  }

  // bl = pressed
  bool patchKey()
  {
    uint8_t* stub = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!stub)
      return false;
    const uint8_t code[] = { 0x0F, 0xB6, 0xCB,   // movzx ecx,bl
                             0xE9, 0, 0, 0, 0 }; // jmp onFormationKey
    memcpy(stub, code, sizeof(code));
    int32_t rel = int32_t(reinterpret_cast<uintptr_t>(&onFormationKey) - (reinterpret_cast<uintptr_t>(stub) + 8));
    memcpy(stub + 4, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), stub, sizeof(code));
    uint8_t call[sizeof(kKeyOrig)] = { 0xE8, 0, 0, 0, 0, 0x90 };
    rel = int32_t(reinterpret_cast<uintptr_t>(stub) - (kKeyVa + 5));
    memcpy(call + 1, &rel, 4);
    return write(kKeyVa, call, sizeof(call));
  }

  bool hookMeasurement()
  {
    if (memcmp(reinterpret_cast<const void*>(kExecVa), kExecOrig, sizeof(kExecOrig)) != 0 ||
        (memcmp(reinterpret_cast<const void*>(kMoveStepVa), kMoveStepOrig, sizeof(kMoveStepOrig)) != 0 &&
         *reinterpret_cast<const uint8_t*>(kMoveStepVa) != 0xE9)) // E9 = already detoured by the jam reporter
      return false;
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(&(PVOID&)realExec, reinterpret_cast<PVOID>(myExec));
    DetourAttach(&(PVOID&)realMoveStep, reinterpret_cast<PVOID>(myMoveStep));
    return DetourTransactionCommit() == NO_ERROR;
  }
}

void initGroupMove(bool enabled, bool debugLog)
{
  if (memcmp(reinterpret_cast<const void*>(kChooseVa), kChooseOrig, sizeof(kChooseOrig)) != 0 ||
      memcmp(reinterpret_cast<const void*>(kKeyVa), kKeyOrig, sizeof(kKeyOrig)) != 0)
  {
    Log("GroupMove: unexpected code in Game.exe, not hooking\n");
    return;
  }
  if (!patchKey() || !patchChooser())
  {
    Log("GroupMove: hook FAILED\n");
    return;
  }
  gInstalled = true;
  gOn = enabled;
  gMeasure = debugLog && hookMeasurement();
  Log("GroupMove: %s (Taste J schaltet im Spiel um; Messung %s)\n", gOn ? "an" : "aus", gMeasure ? "an" : "aus");
}

void groupMoveUpdateFrame()
{
  if (!gInstalled)
    return;
  bool mission = inMission();
  if (!mission && gWasInMission)
    finishAll("Mission beendet");
  gWasInMission = mission;

  if (!mission)
    gKeyIsDown = false;
  if (gShowState && mission)
  {
    bool de = gameMessageGerman();
    showGameMessage(gOn ? (de ? "Formation: AN" : "Formation: ON") : (de ? "Formation: AUS" : "Formation: OFF"));
  }
  gShowState = false;
}
