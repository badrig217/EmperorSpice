#pragma once
// Less waiting and jamming: blocked units try again sooner, and the path search avoids members of the own
// group that are blocked themselves. Changes the simulation: all players of a multiplayer game need the
// same setting (launcher, multiplayer page). See PathTuning.cpp.
void initPathTuning(bool enabled);
