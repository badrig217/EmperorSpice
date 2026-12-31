#pragma once
// Group movement: the player's plain group move orders use the game's own formation (action "Formation",
// default key J): the units keep their places and drive at the speed of the slowest one, so they arrive
// together. Pressing J switches it on/off, with an info text in the game (the launcher box is the state at
// the start of the game).
// Safe in multiplayer: only the order type of the local player's order changes, and that travels inside
// the order, so every machine executes the same thing even when the players' settings differ.
// With the debug log on, every group order is measured (arrival times), also when the feature is off.
// See GroupMove.cpp.
void initGroupMove(bool enabled, bool debugLog);
void groupMoveUpdateFrame(); // call once per rendered frame
