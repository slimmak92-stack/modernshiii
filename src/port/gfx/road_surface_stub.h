#pragma once
// road_surface.h was left out of this build (road puddles). The player-reflection code only asks one question of it:
// "is there paved ground under the player?". Always answering "no" makes RenderPlayer() fall back to the normal render.
inline bool FindPavedGround(float, float, float, float &) { return false; }
