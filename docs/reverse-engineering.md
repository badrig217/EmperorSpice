# Reverse Engineering: Game.exe 1.09 und Dateiformate

Alles hier gilt für **Game.exe v1.09**, MD5 `7dc4fda2f6b7e8a6b70e846686a81938`. Diese Datei ist für die deutsche und die englische Version identisch. Der Launcher prüft die MD5 vor jedem Start, deshalb dürfen die Hooks mit festen Adressen arbeiten. Jeder Patch prüft außerdem die Originalbytes, bevor er schreibt.

Werkzeuge: `tools/re/re_tools.py` (pefile + capstone), `tools/re/rfd.py` (Archive). Was alte Community-Tools über Karten, Musik/Sprache (BAG) und `rules.txt` verraten, steht in [`tools-and-formats.md`](tools-and-formats.md).

---

## Archive (RFH/RFD)

- Pro Thema `<PREFIX>0001.RFH/.RFD`, `<PREFIX>0002…`. Das Spiel lädt aufsteigend und **hört bei der ersten fehlenden Nummer auf**. Eigene Archive müssen deshalb die nächste freie Nummer bekommen. Vorhandene Archive stammen von den CDs oder vom Patch 1.09 (z. B. `MAPS0002`) und dürfen nie überschrieben werden.
- Kommt ein Eintrag doppelt vor, gewinnt der mit dem **neueren Zeitstempel**. Darüber lassen sich Originaldateien ersetzen.
- RFH, pro Eintrag (little-endian): `u32 name_len (inkl. NUL)`, `u32 timestamp`, `u32 flags (2 = zlib)`, `u32 stored_size (inkl. 4-Byte-Präfix)`, `u32 raw_size`, `u32 offset`, `char name[]`.
- RFD, an `offset`: `u32 raw_size`, danach der zlib-Stream.
- Präfixe im Spiel: 3DDATA (Modelle `*.xbf`, Animationen `*.xaf`, Texturen `Textures\*.tga`), UI (Menü-Szenen, `FONT\*.MAP`, `CAMERA.INI`), MAPS, MODEL, STRINGS, AI, MISSIONS, CAMPAIGN, SOUNDS.
- Texturen sind TGA mit 24 oder 32 Bit, selten 16 Bit ARGB1555. Magenta (255,0,255) dient als Farbschlüssel für Transparenz.

## Schriften (CFont3D)

- Font-Tabelle in `.rdata` ab `0x5d3540`, Datensätze zu 16 Byte: `char* name`, `u8 rowHeight (+4)`, `u8 (+5)`, `u32 pages (+8)`, `u8 (+0xc)`.
  - Index 0 „Small“: Zeilenhöhe 16, 2 Seiten (`small0.tga`, `small1.tga`). Damit werden Meldungen und Hinweise im Spiel gezeichnet.
  - Index 1 „Standard“: Zeilenhöhe 30, 1 Seite (`Standard.tga`). Damit werden Menüs, Buttons und der Ladebildschirm gezeichnet. **Das Spiel skaliert diese Schrift selbst mit der Auflösung.** Eine 2x-Version ist deshalb doppelt zu groß, das wurde bei 720p und 1440p getestet.
- Ladefunktion: `0x4ab330(mapPath, tgaPath, rowHeight, flag)`. Format-Strings `%s\%s%d.MAP` (mehrseitig) und `%s\%s.MAP`, Ordner „FONT“.
- `.MAP` = UTF-16 mit BOM, nur die Zeichenliste in Reihenfolge.
- Der Glyphen-Scanner läuft Zeilenband für Zeilenband (Höhe = rowHeight), **beginnt bei x = 1**, überspringt leere Spalten und nimmt eine zusammenhängende Folge nicht-leerer Spalten als Glyphe. Spalte 0 von Zeile 0 ist eine Markierung. Lücken innerhalb einer Glyphe (z. B. bei `"`) überbrückt man mit einem schwachen Pixel. Das Original nutzt dafür den Wert 16. Alle Werte sollten ≥ 16 sein, falls das Spiel eine 16-Bit-Kopie scannt.
- Leerzeichen = Breite von `_` mit leerem UV-Bereich bei (0,98–0,99). Diese Ecke der Seite muss leer bleiben.
- Emperor Spice: `tools/fonts/build_fontpack.py` rendert SmallHD/StandardHD aus DejaVu Sans und prüft das Layout gegen eine Nachbildung des Scanners. `EmperorHooks/LargeFont.cpp` biegt „Small“ auf „SmallHD“ mit Zeilenhöhe 32 um.

## Kamera (CAMERA.INI, UI-Archiv)

- Werte: `MinZoom 0.5` (am weitesten weg), `MaxZoom 1.25` (am nächsten), `StartZoom 0.35` usw.
- `0x532e5e: fdivr dword [0x5d0720]` mit 1.0f ⇒ `1/MinZoom`, gespeichert als größter Abstandsfaktor bei `[edi+0x30]`. MaxZoom landet analog bei `+0x34`.
- `EmperorHooks/CameraZoom.cpp` lässt den Operanden auf eine eigene Konstante k zeigen ⇒ der größte Abstand wird k/MinZoom. Getestet: 1,5 sieht gut aus, 2,0 ist zu weit.

## Geld / Skript-Interpreter

- Skript-Interpreter: Switch bei `0x4ef5d5`, Sprungtabelle `0x4f3fb4`, Index = Funktions-ID.
- Funktionstabelle `0x60a978`, Datensätze zu 92 Byte (`name[36]` + id). Ids: GetPlayerSide 14, GetSideCash 0x13, AddSideCash 0x3e, SetSideCash 0x98, Multiplayer 2.
- `[0x7d75d4]` Setup-Objekt; `0x5344e0(setup)` = Spieltyp (3 = Multiplayer); `0x5356a0(setup)` = Spielerseite.
- `[0x817c00]` Seiten-Manager (nur in einer Mission ≠ 0); `0x597bb0(sides, i)` = GetSide.
- `0x53ebf0(side, amount)` AddCash, `0x53ec10` SetCash; das Geld liegt bei `side+0x868`.

## Kartenboden (MAPS-Archiv, pro Karte ein Ordner)

- `map.inf`: WIDTH/HEIGHT in Zellen.
- `test.CPT`: „Wash“, also die Farb- und Übergangsschicht des Bodens. Header `u32 w=2048, u32 h=2048`, danach DXT3 in 64 Blöcken zu 256×256, angeordnet als Raster 8×8. Benutzt wird nur der Bereich der Karte. Das entspricht 8 Pixeln pro Zelle.
- `test.CPF`: 256×256 RGB565, Variante für niedrige Detailstufe.
- `texture.dat`: 2048×2048, 8 Bit, Schattenkarte.
- `test.xbf`: Geländenetz; `test.lit`: Licht.
- Laut Map-Editor-Handbuch sind die Gelände-Schatten vorgebacken (Shadowmaker), nur Gebäude und Einheiten werfen Echtzeit-Schatten. Pflichtdateien einer Karte: siehe tools-and-formats.md.
- **Lädt zuerst `test.tga`**, falls vorhanden („Loading TGA Wash“, Funktion `0x54f680`). Die Größe ist beliebig quadratisch, Blockgröße = Breite/8.
- Ergebnis eines Tests mit 2x per Real-ESRGAN: **im Spiel kaum sichtbar**. Der Wash ist nur eine weiche Farbschicht, die scharfen Risse und Krusten kommen von gekachelten Detailtexturen aus 3DDATA. Nicht weiterverfolgt.

## Icons im Seitenmenü

- `Textures\AT_*.tga`, `HK_*.tga`, `OR_*.tga` und `Grey_*` (nicht verfügbar), 64×64 mit 24 Bit, inklusive Scanline-Muster.
- Test mit 2x per Real-ESRGAN in einem eigenen 3DDATA-Archiv: wird geladen, ist aber **kaum besser**, weil die Vorlage zu klein ist. Wirklich besser würde es nur durch Neu-Rendern aus den 3D-Modellen. Das wäre ein großes Projekt, als Vorlage für einen XBF-Reader eignet sich CorrinoEngine.

## Grafik-Pipeline

- Das Spiel nutzt D3D7 über DirectDraw. dgVoodoo2 (`DDraw.dll`, `D3DImm.dll`) übersetzt das nach D3D11.
- MSAA in dgVoodoo **hängt das Spiel auf**. Supersampling über `[DirectX] Resolution = 2x` mit `Resampling = lanczos-3` ist der Test-Stand.
- ReShade wird von EmperorHooks per `LoadLibrary("ReShade32.dll")` aus dem data-Ordner geladen. Ein Proxy über dxgi/d3d11 funktioniert mit dgVoodoo nicht.
- Tiefe für ReShade: Im Gefecht passt `RESHADE_DEPTH_LINEARIZATION_FAR_PLANE=1.5`, nicht umgedreht, nicht kopfüber. Das Hauptmenü ist eine 3D-Szene, deren Tiefe Glamarye nicht verträgt (Bild schwarz). Deshalb schaltet `ReShadeAddon.cpp` solche Effekte ab, solange das Missions-Flag `0x817c0c` 0 ist.
- **Modell-Dateinamen `*_H0/H1/H2/M3/HC.xbf` sind keine Entfernungs-LODs, sondern Schadensstufen** (untersucht 13.11.):
  - Name wird bei `0x4f7c50` gebaut: `sprintf("%s%s_%c%c.xbf", …)`. Buchstabe = `"LMH"[[0x60f700]]`, Ziffer = `"C0123"[slot]`.
  - `[0x60f700]` = Spieloption **ModelLOD** (0 = Low, 1 = Medium, 2 = High), wird bei Missionsstart aus den Grafik-Einstellungen kopiert (`0x576745`). Standard und im Log des Testers: **H**, also schon die höchste Stufe. Fehlt eine Datei, probiert das Spiel die anderen Buchstaben (daher `M3`, ein `H3` gibt es nicht).
  - Slot-Auswahl bei `0x4fc7a0`: Verhältnis aktuelle/maximale Lebenspunkte. Über 0,66 (`[0x5d4408]`) → Slot 1 (`H0`, heil), über 0,33 (`[0x5d4404]`) → Slot 2 (`H1`), über 0 → Slot 3 (`H2`), sonst Slot 4 (`M3`, Ruine). Typen 0x35–0x37 → Slot 0 (`HC`, im Bau).
  - Ergebnis: Es gibt keine gröberen Modelle bei weitem Zoom. **„Höchste Detailstufe erzwingen“ bringt nichts**, das Spiel nutzt sie schon.

## Netzwerk (WOL-Emulation aus Emperor Reborn)

- IRC-ähnlicher Server auf TCP 4005, dazu ein UDP-Proxy (WolProxyServer/Client). Bei v1.1 abgesichert: unbekannte Befehle werden ignoriert, die Zahl der Verbindungen und die Puffer sind begrenzt, der Client akzeptiert nur Pakete vom eigenen Host.
- Wine/Proton: `OaEnablePerUserTLibRegistration` muss dynamisch geladen werden (PR #7).

## Archive loading and textures (found 15.11.2026, HD texture hang)
- `0x402f90` reads the RFH indexes `PREFIX0001.RFH`… with `fopen`/`fread` until the first gap; fields per entry go to a 0x20 struct (+4 ts, +8 flags, +0xC stored, +0x10 raw, +0x1C offset, +0x14 name), inserted via `0x4038b0`.
- `0x403b70` opens the RFDs. If the library flag `[this+0x97c]` is set, every RFD is read **completely into one malloc block** (`_stat` → `malloc(size)` → `fread`). Game.exe is 32 bit without Large Address Aware.
- `0x403490` `ResourceLibrary::Load(name, uint32* size, 0, 0)` (thiscall, `ret 0x10`) returns the file data. The texture loader at `0x54c2b8` builds `TEXTURES\name`, calls it and logs "Failed to find texture %s" on 0, then creates the texture with `0x417810(data, info)` (cdecl).
- Diagnostic hook: `EmperorHooks/TextureTrace.cpp` logs both calls until the first mission.

## Selection limit 64 (looked at 15.11.2026, not changed)
The player can select at most 64 units (box selection, reported by the project owner). In Game.exe 64 is not one
setting but the size of fixed lists: e.g. an array of 64 entries at `[obj+0x34]` (`0x4ba0c1`–`0x4ba102`,
`0x4bcb07`–`0x4bcb0d`), stack arrays of 64 (`0x4bb4ac`–`0x4bb4b7`), and about 50 more `cmp reg, 0x40` checks,
many in `0x4b7d32`–`0x4be829`. Raising the limit would mean moving these lists into bigger memory and changing
every access; orders in multiplayer and save games probably carry the same lists. Big and risky, not planned.

## XBF models: vertex animation (decoded 15.11.2026)
- Base reader: IceReaper/ebfd-re (`LibEmperor`, MIT); Python port in `tools/experiments/models/xbf.py`.
- Infantry (`Units\AT_inf_H0.xbf`): body object `LtINF` has only **60 vertices / 106 triangles**, animated per vertex (flag 4), 390 stored poses of 711. Gun, muzzle flash and selection marker are separate objects with object (matrix) animation.
- Vertex animation entry: 8 bytes per vertex and pose = 4 × int16. **Positions = first three int16 × 2^-unk** (`unk` from the animation header, 9 for the infantry = /512); pose 0 matches the static vertices exactly. The 4th int16 is a packed normal (decoded 15.11.2026, no table in Game.exe needed):
  - Bits 0-3 = |x| (0-15), bit 4 = sign x; bits 5-8 = |y|, bit 9 = sign y; bits 10-13 = |z|, bit 14 = sign z; bit 15 unused.
  - Normal = normalize(±x, ±y, ±z). Code 0 = no normal (82 of 12,931 entries).
  - Check against the normals computed from the infantry geometry: median deviation 2.0°, 99.3 % under 5° (all outliers are code 0). The best possible value with this grid would be 1.2°, so Westwood rounded slightly differently or smoothed the normals.
  - Encoding for new models: scale the normal so that the largest component is 15, round, set the sign bits.
- Feasibility of smoother infantry: PN triangles (curved patch per triangle from positions + normals, corners stay) give rounder shoulders/arms without changing proportions (Loop subdivision shrinks the figure). Level 3 = 954 triangles. Renders: `tools/experiments/models/render.py`.

## Units and movement (15.11.2026)
- `CUnitObject::Update` `0x55fe10` (vtable slot `+0x29c`): switch on the unit state `[unit+0x38]` (1–0x3a; default case logs "CUnitObject::Update, Invalid state"). Unit vtables are 0x2a8 bytes apart from `0x5d607c` to `0x5d7dc0` (plus `0x5d4f18`); all of them have `0x4413f0` at `+0x1b4`.
- Unit fields: `+0x0c` side, `+0x14/+0x18/+0x1c` position x/height/z (world units, 32 per tile, `0x4e40e0` world → tile, `0x4e41c0` tile → world), `+0x38` state, `+0x70` type (`+0` category, `+8` type name as inline chars), `+0xfc` destination vec3 (getter `0x4413f0` = vtable `+0x1b4`), `+0x140` path: up to 64 × {u8 x, u8 y}, `+0x1c0` path index, `+0x1c4` path length, `+0x1ee` path cursor.
- Move step `0x562f00` (thiscall, 1 arg, `ret 4`, starts `6A FF 68 76 C6 5C 00`): returns 0 when position x/z equals the destination exactly; otherwise follows the path, rebuilds it through `[world+0xab88]` (`0x471650`), checks/reserves tiles through `[world+0xabd8]` (`0x4ad040`). Called from many states (move, attack-move, harvest …). Hooked read-only by the jam reporter (`StuckLog.cpp`).
- Map: world `[0x817c00]`, `+0xa270` width, `+0xa274` height, `+0xa278` tiles (8 bytes; low nibble of byte 0 = object count, `+4` → int16 object indices), row start of row y = `[0x880058 + y*4]`. Object table `[0xb7d130]` (= `[world+0x104]`), 16 bytes per entry, `+4` object pointer.
- AI helper "Moving unit %s off tile as its in way" at `0x430bb6`: the AI moves its own units off a building site via `0x438e10` → `0x4c2e40` (builds a network order). The player's idle units have no such logic.

## Orders, move groups and speed (15.11.2026)
- **Command executor** `0x4c3900(packet)` (cdecl). Every order goes through it, the player's orders as well, via the network/command queue at `0x50a280`. Packet (0x138 bytes): `+8` type (0..0x32, jump table `0x4c5014`), `+0xc` side, `+0x14/+0x18/+0x1c` target x/y/z (world units), `+0x30` unit count, `+0x34` unit ids (int32, max 64), `+0x134` byte. Id → object: `0x59b350(world, &id)` (thiscall on `[0x817c00]`).
- Types 0,1,2,3,4,6,8,11,13,17 → `0x4c463a`: first `0x4abcc0(packet)` on `[world+0xabd8]` (move groups), then for each unit `unit->vtable[+0x20](packet)` (call at `0x4c47fe`–`0x4c4801`: `push ebx; mov edx,[ecx]; call [edx+0x20]`). All units get the **same** target; the move group then gives each unit its own free end tile (see "Built-in formation move"). Type 0 = move (`0x4c2e40` builds it; AI "Moving unit %s off tile as its in way").
- **Move groups** `[world+0xabd8]`: up to 64 records of 0x424 bytes. Types 0,1,2,4,11,12 with ≥ 2 units get a group (`0x4abd4b`); unit `+0x200` = group index+1, `+0x204` = group serial. During path search (`0x4ad040` → `0x4ad0e0` / path search `0x471580` on `[world+0xab88]` / `0x4ad220`) the group keeps a shared usage grid of its members' planned path tiles (counts at `+0x124/+0x324`), so members spread over several paths.
- **Speed**: `rules.txt` key table at `0x61bff4` (records of 0xc8 bytes, name first; sections before it from `0x61b11c`). Parse switch `0x5267a0` (table `0x528644`, index = key - 0x2f, the handler at index k belongs to key k+1). `Speed` → type `+0xbc` (float), `HeightOffset` `+0xc4`, `RoofHeight` `+0xc8`, `TurnRate` `+0xcc`?, `CanFly` `+0x3bd`.
- **Unit::GetSpeed** `0x564d30` (vtable `+0x104`, thiscall, float in st0): type flag `+0x382` → `[unit+0x5c]`; else vtable `+0x130` (mech/deployed?) → type `+0xc0`, otherwise type `+0xbc`; minus hit slowdown (type `+0x330` × `[unit+0x22c]` / type `+0x334`). Hook point for "the whole group at the speed of the slowest unit".
- **Game frame counter:** `[[0x7cb9d4]+0x14]` (command/network manager), +1 per logic tick in `0x50a0f0`, which then executes the queued commands of that frame (packet `+0` = frame) through `0x4c3900`. About 15 ticks/s (to be confirmed in the log). Packet `+0x2c` > 0: the unit list comes from a stored group (control group).
- Blocked unit: `0x565300` sets flags in `[unit+0x1ec]` and waits a random 17–51 ticks.

## Built-in formation move and group layout (read from the code 28.12.2026; the J formation was confirmed in the game the same day)
Corrects the older note that group destinations are not coordinated.
- **Action 37 "Formation", default key J (hold), then click** (`0x4bd254` stores the key state in `[screen+0x198]`; the order code at `0x4ba297` then sends **type 2** instead of 0). Type 1 and 2 are turned into type 0 in the executor (`0x4c4657`) after the move group was created, so only the group remembers them.
- Group record flags (base + index * 0x424): `+0x20` layout done, `+0x21` layout requested (`0x4ad370`, when a unit starts its move), `+0x22` keep formation (type 2), `+0x23` common speed (types 1 and 2).
- **Common speed:** the step code (`0x5658f5`) reports each unit's speed to `0x4ac130` (minimum per tick, `+0x18`); `0x4ac0b0` returns last tick's minimum (`+0x1c`), which replaces the unit's own speed. Only with `+0x23`.
- **Layout** `0x4ac2a0`, once per group order, from the per-tick update `0x4ac010`: handles the units from the leader outwards, searches a free, reachable tile for each (`0x562c10`/`0x562170`; `0x4ac180` = tile already is another member's destination), then plans the paths of groups with more than 4 units. With `+0x22` the search starts at target + (unit position - leader position). It also runs after GroupMove's targets and may move them.
- **A* cost** `0x470710`: straight step 27; a tile with a unit of another group +300, whether it moves or stands; units of the same group +0 (states 4 and 5 excepted); group usage grid +300 for every 4 planned paths on a tile.
- **Blocked:** `0x565300` waits 17-51 ticks (random) before the next try, 4x that when it stays without a way; paths are kept up to 64 tiles. When the end tile is taken, `0x562c30` searches the nearest free one (radius 10, doubling).
- Measured in the test log of 27.12.2026: about 24 ticks/s (6750 ticks in 281 s), so the blocked wait is about 0.7-2.1 s.
- **Orders in single player do not go through the queue:** `0x50a5b0` checks the side's connection `[net + side*4 + 0x5c]`; when it is 0 it calls `0x4c38d0(1, packet)` (`0x50a836`), which runs the executor at once (return address `0x4c38e2`, the same one AI orders have). `GroupMove.cpp` only accepts the return address `0x50a285` of the queue, so it did nothing in single player: the test log has GroupMove on with measuring, but not one "Befehl Tick" or "Gruppe" line.
- **Used by `GroupMove.cpp` (28.12.2026):** `0x4ba2a0`-`0x4ba2bf` is replaced by a call that chooses the type where the local order is built, and the store at `0x4bd254` (`bl` = pressed) by one that toggles the feature. The order carries the choice, so all machines of a multiplayer game do the same without comparing settings.

## Waiting and jams (28.12.2026)
- `0x565300` (thiscall, 2 args): phase in the low nibble of `[unit+0x1ec]` (0 = not blocked, 1 = waiting, 2 = path dropped, new search), counter `[unit+0x13c]`. Wait `rand % 35 + 17` ticks, set at four places (`0x565349`, `0x5654cd`, `0x565536`, `0x565570`; `mov ecx,23h` / `add edx,11h`), x4 at `0x565416`. Path searches per tick are counted in `[world+0xab98]`, limit `[world+0xaba0]`; above it the unit retries after 1-4 ticks, up to 5 times.
- `0x5612c0` (thiscall, vec3*, unit) goes through the units on the next tile and calls `0x561610` on each, which looks like "move aside" (state 3, `[unit+0x12c]` = 50; not tried in the game).
- **`PathTuning.cpp`** changes the wait to 8-23 ticks (same number of random calls) and lets the A* cost (`0x47088b`) charge +100 for a unit of the same move group that is blocked itself. Units of the same group in states 4 and 5 already cost +300 in the original.

## In-game messages (15.11.2026)
- `[0x8aa5c4]` message manager (0 outside a mission). `0x4e9940` manager->Add(const char* text, 0, 0) (thiscall, `ret 0xc`, starts `8B 44 24 0C 56 8B F1`) shows a line in the game's message area and copies the text (`0x4e9820`/`0x4e9bd0`). The script function `Message` (id 45, `0x4ef759`) and the hints go through `0x4e9d50`/`0x4e9d10`, which look up the string table `0xb7d098` first. One caller formats with `vsprintf` (`0x5b3148`) into a stack buffer, so the text is `char`. Used by `EmperorHooks/GameMessage.cpp`.

## Correction: 0x817c0c is a pointer (code review 15.11.2026)
`[0x817c0c]` is not a byte flag but the battlefield sidebar/HUD object (`new(0x94)` at `0x4b541a`, stored at `0x4b543f`, cleared at `0x4b7282`). Non-null = a battlefield runs. Always read the whole dword (`EmperorHooks/GameState.hpp`); the low byte of a heap pointer can be 0. Object ids: `obj+4` int16 index, `obj+6` int16 generation (checked by FindObject `0x59b350`). A new game creates a new net manager `[0x7cb9d4]` with the frame counter at 0.

## Symbol map
Generated names for ~1,200 functions, the classes, the developers' source files and the unit type struct: `docs/re/` (see `docs/re/README.md`), built by `tools/re/symbols.py`. Verified addresses from this file are in its `MANUAL` table.

## Radar (15.11.2026)
- Radar object from the sidebar script `Radar\%s.ini` (loader around `0x519588`). Colours (16 bit ARGB4444) from the ini: `Default` `+0x218`, `Spice` `+0x21a`, `Shroud` `+0x21c`, `LayerColour` `+0x21e`, `Layers`, `AdditiveBlend`, `FogAlpha`/`FogAmount` (`+0x220`/`+0x221`); defaults set at `0x5194ef`. Terrain colour per tile: lowest set bit of tile byte 1 (terrain type mask: Sand, Rock, Cliff, NBRock, InfRock, DustBowl, MapEdge, Ramp) indexes 8 colours at `+0x208`; spice tiles (`0x4e63c0` on `[0x8824dc]`) use the Spice colour.
- Tile colour function `0x51a030` (thiscall, ret 0x10) asks `0x51a340` Visibility(side, int* tileXY) (thiscall on world+0xa270, ret 8; 2 bits per tile, rows via `0x87fc50`): 3 = shroud (shroud colour), 2 = fog (terrain darkened by FogAlpha/FogAmount, no unit dots), else visible (unit dots from the objects on the tile). Callers of `0x51a340`: `0x51a061`, `0x51a0b4` (radar) and `0x564a06` (unit code).
- **Flicker at cliffs:** height blocks sight, fog regrows (`FogRegrowRate`), sight is recalculated, so tiles at the edge of sight keep switching between fog and visible. `EmperorHooks/RadarCalm.cpp` changes only the radar's fog check (return address `0x51a0b9`): a tile that was fog stays fog on the radar until it has been visible for 2.5 s without a break (never shows more than the player sees).

## Movies (Bink), findings for HD videos
Read from the code of Game.exe 1.09, not yet tried in the game.
- The intro (`IntroPrologue`) plays only once: `0x4d5bf1` skips it if the option `IntroPlayed` is set, then sets it. Stored in the registry under `Options\Game` (redirected to `HKCU\Software\WestwoodRedirect\Emperor`), not in `data`. The launcher deletes the value after making the HD movie.
- Data: 74 `.BIK` files, all 640x480 and 15 fps (credits: 1 fps), 74,922 frames, about 86 minutes, 1.26 GB. Loose in `data/DATA/MOVIES` (9) and uncompressed in `disks/EMPEROR2..4/MOVIES0001.RFD` (65, RFH flags 0).
- Full-screen player: open `0x4aed80`, per frame `0x4af150`, close `0x4af0f0`. Object: `+0` HBINK, `+4` file, `+8` movie surface, `+0xc` subtitles, `+0x18` frame counter, `+0x1c` frames to play, `+0x28` Bink surface type.
- `BinkOpen` gets a file handle (flag `0x800000`), not a name. Its return address is `0x4aee67`; the movie name is in `edi` there.
- The movie surface is created with the width/height from the HBINK (`0x40db00`), so larger Bink files should be accepted. There is no free redistributable Bink encoder, so this is not the planned route.
- Per frame: `BinkCopyToBuffer` into the movie surface, Blt to the back buffer (NULL rects, stretched; this is the Blt `MovieFix` already redirects), subtitles drawn on top (`0x547a80`), Blt to the primary, then `BinkNextFrame`/`BinkDoFrame`. If the byte `0x7d75c5` is set, the movie surface goes straight to the primary and no subtitles are drawn.
- HD movies (`EmperorHooks/HdMovie.cpp`): Bink keeps running (sound, timing, skipping), only the source surface of that Blt is replaced with the same frame (HBINK `+0xc`, from 1) of our own HD video. Subtitles stay as they are. The HD file is found by size and frame count from the Bink header, read through the file handle.
- Second player `MovieObject` (`0x4fde70` open, `0x4fe100` per frame) plays loose movies onto a texture of a 3D object. It does not use that Blt.

## Saving a running battle (read from the code 24.12.2026, not tried in the game)
- **`BattleManager::Save(file)` `0x480bc0`** (thiscall on `[0x817c0c]`, 1 arg, `ret 4`, returns bool in al, starts `6A FF 68 A2 59 5C 00`) writes the whole save: campaign or map data, random state, world (`CWorld::Save` `0x59aa70`), AI (`0x428e20`), spice, scripts and so on. Do not call `CWorld::Save` alone. On success it calls `0x4a34a0(0x30, 1, -1, -1)` (probably the "game saved" sound or voice, unconfirmed).
- The in-game save menu (`0x511230`, after the overwrite question `0x511570`) does only this, on `[0x7d75b8]` (resource manager): `file = 0x405aa0("SAVED_GAMES", name, "wb" (0x5efd08), 0)` (thiscall, `ret 0x10`, 0 = failed) -> `0x480bc0(file)` -> `0x404030(&file)` (thiscall, `ret 4`, closes). `name` is a plain file name ending in `.igs`, so a hook can choose its own. `SAVED_GAMES` = `data\saves` below the `data` folder (`resource.cfg`).
- The file is opened with "wb" and written directly: a crash while writing leaves a broken file, so rotate between several names.
- Logic step `0x47e940` (thiscall on `[0x817c0c]`, `ret 8`, calls `0x50a0f0`), called from the battle screen update `0x4b5a80` at `0x4b5cf2` (normal) and `0x4b6025` (network game while a menu is open). With a menu open (`[screen+0x18] > 1`) single player does not tick. Safe moment to save: right after this call returned, i.e. between two ticks.
- Do not save when: `[[0x7cb9d4]+0x24]` != 0 (network game), byte `[0xb7da25]` != 0 (online/coop, the game hides Save there), byte `[[0x817c0c]+0x54]` != 0 (battle is ending), `[0x817c0c]` == 0.
- The load list `0x5749b0` shows every `*.igs` in the folder whose header is valid.
- The game has its own campaign autosave (`0x48d890` -> `0x48d800`, names like "AutosaveChap1", options `AutoSave`/`AutoSaveName`). It writes only the campaign state (`0x48de30`), not a running battle.
- Used by `EmperorHooks/AutoSave.cpp` (hook on `0x47e940`). Names: map folder name from the setup object (`0x535450` on `[0x7d75d4]`), display name in the game's language from `0x574ca0(folderName)` (string table section "Frontend", key `#T5`, `#M30` ...), house = side object `+4` (0 Atreides, 1 Ordos, 2 Harkonnen, order of `[HouseTypes]` in rules.txt).
- The load list cuts the file name at the **first** dot (`0x574a88`), so a save name must not contain a dot. It is sorted by the file's creation time, not by name.
- Game.exe's C runtime is single-threaded: call its file functions only from the main thread.
