#pragma once
// Automatic saves in single player battles (campaign and skirmish), every N minutes of played time. Uses the
// game's own save function, so the files are normal saves that show up in the game's load list. Each save gets
// its own name (AutoSaveName.hpp); older automatic saves are removed, the player's own saves never are.
// Never active in multiplayer. The launcher switches it on/off and sets the minutes.
void initAutoSave(bool enabled, int minutes, bool german);
