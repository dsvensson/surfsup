#pragma once

// ezQuake's own move and collision code, on one map.

typedef struct {
	float origin[3], velocity[3];
	float waterjumptime;
	int jump_held;
	int onground, waterlevel, watertype; // results only
} engine_player_t;

typedef struct {
	float angles[3];
	short forwardmove, sidemove, upmove;
	unsigned char buttons, msec;
} engine_cmd_t;

typedef struct {
	int allsolid, startsolid;
	float fraction, endpos[3], normal[3];
} engine_trace_t;

extern int pm_float; // engine_float.patch
extern int pm_svtrace; // engine_svtrace.patch

void Engine_LoadMap(const char *file);
const char *Engine_Entities(void);
int Engine_NumBrushes(void); // the world and every func_wall
void Engine_BrushBounds(int brush, float mins[3], float maxs[3]);

// The part of SV_RunCmd that moves a player, for a command of at most 50 ms.
void Engine_RunCmd(engine_player_t *player, const engine_cmd_t *cmd);

// SV_Trace, which skips what the entity to ignore owns. The world, 0, owns every
// func_wall.
engine_trace_t Engine_Trace(const float start[3], const float mins[3], const float maxs[3], const float end[3],
	int ignore);
int Engine_PointContents(const float point[3]);
void AngleVectors(float angles[3], float forward[3], float right[3], float up[3]);
