#include <windows.h>
#include <cstdint>
#include <cstring>
#include "PathTuning.hpp"
#include "Log.hpp"

// Game.exe 1.09 (see docs/reverse-engineering.md, "Waiting and jams"):
//   0x565300  a blocked unit waits rand % 35 + 17 game ticks (0.7-2.1 s) before the next try. Four places
//             with "mov ecx,23h ... add edx,11h". Only the two numbers change, the game's random generator
//             is still called equally often. The game's own limit for path searches per tick stays.
//   0x47088b  A* step cost, unit of the same move group on the tile: free, even when it stands there
//             blocked. The stub adds kBlockedCost for a member that is waiting (low nibble of +0x1ec).
//             Other units keep the game's cost of 300 (a straight step costs 27).
// Multiplayer-safe as long as all players have the same setting: depends on unit data only.
namespace
{
  const uint8_t kWaitRange = 16, kWaitMin = 8; // 8-23 ticks, about 0.3-1 s
  const uint32_t kBlockedCost = 100;           // a detour of about 4 tiles

  const uintptr_t kRangeVa[] = { 0x00565349, 0x005654cd, 0x00565536, 0x00565570 };
  const uint8_t kRangeOrig[] = { 0xB9, 0x23, 0x00, 0x00, 0x00 }; // mov ecx,23h
  const uintptr_t kMinVa[] = { 0x00565353, 0x005654d4, 0x0056553e, 0x0056557d };
  const uint8_t kMinOrig[] = { 0x83, 0xC2, 0x11 };               // add edx,11h

  const uintptr_t kCostVa = 0x0047088b;
  // mov eax,[esi+204h]; cmp edx,eax; je 4708C0h   (before: mov edx,[ecx+204h])
  const uint8_t kCostOrig[] = { 0x8B, 0x86, 0x04, 0x02, 0x00, 0x00, 0x3B, 0xD0, 0x74, 0x2B };
  const uintptr_t kCostNext = 0x004708c0;  // next object on the tile
  const uintptr_t kCostOther = 0x00470895; // unit of another group: +300

  bool same(uintptr_t va, const uint8_t* bytes, size_t n) { return memcmp(reinterpret_cast<const void*>(va), bytes, n) == 0; }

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

  void putRel(uint8_t* at, uintptr_t target)
  {
    int32_t rel = int32_t(target - (reinterpret_cast<uintptr_t>(at) + 4));
    memcpy(at, &rel, 4);
  }
}

void initPathTuning(bool enabled)
{
  if (!enabled)
  {
    Log("PathTuning: off\n");
    return;
  }
  bool ok = same(kCostVa, kCostOrig, sizeof(kCostOrig));
  for (uintptr_t va : kRangeVa) ok = ok && same(va, kRangeOrig, sizeof(kRangeOrig));
  for (uintptr_t va : kMinVa) ok = ok && same(va, kMinOrig, sizeof(kMinOrig));
  if (!ok)
  {
    Log("PathTuning: unexpected code in Game.exe, not patching\n");
    return;
  }

  // edx = own group serial, esi = unit on the tile, edi = cost so far
  uint8_t code[] = {
    0x3B, 0x96, 0x04, 0x02, 0x00, 0x00,       //  0 cmp edx,[esi+204h]
    0x0F, 0x85, 0, 0, 0, 0,                   //  6 jne kCostOther
    0xF6, 0x86, 0xEC, 0x01, 0x00, 0x00, 0x0F, // 12 test byte ptr [esi+1ECh],0Fh
    0x0F, 0x84, 0, 0, 0, 0,                   // 19 je kCostNext
    0x81, 0xC7, 0, 0, 0, 0,                   // 25 add edi,kBlockedCost
    0xE9, 0, 0, 0, 0,                         // 31 jmp kCostNext
  };
  uint8_t* stub = static_cast<uint8_t*>(VirtualAlloc(nullptr, sizeof(code), MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
  if (!stub)
  {
    Log("PathTuning: no memory, not patching\n");
    return;
  }
  memcpy(stub, code, sizeof(code));
  putRel(stub + 8, kCostOther);
  putRel(stub + 21, kCostNext);
  memcpy(stub + 27, &kBlockedCost, 4);
  putRel(stub + 32, kCostNext);
  FlushInstructionCache(GetCurrentProcess(), stub, sizeof(code));

  uint8_t jump[sizeof(kCostOrig)];
  memset(jump, 0x90, sizeof(jump));
  jump[0] = 0xE9;
  int32_t rel = int32_t(reinterpret_cast<uintptr_t>(stub) - (kCostVa + 5));
  memcpy(jump + 1, &rel, 4);
  ok = write(kCostVa, jump, sizeof(jump));
  for (uintptr_t va : kRangeVa) ok = write(va + 1, &kWaitRange, 1) && ok;
  for (uintptr_t va : kMinVa) ok = write(va + 2, &kWaitMin, 1) && ok;
  Log("PathTuning: %s (Warten bei Blockade %d-%d Ticks, blockierte Gruppenmitglieder kosten %u)\n", ok ? "an" : "FAILED",
      kWaitMin, kWaitMin + kWaitRange - 1, kBlockedCost);
}
