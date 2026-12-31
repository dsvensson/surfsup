// The shared code compiled into this module, and its builtins on the server's.

#include "game.hpp"

#include "shared/pmove.c"
#include "shared/game.c"
#include "shared/wire.c"

entity moving;
entity trace_ent;
float trace_allsolid, trace_startsolid, trace_fraction, trace_plane_dist;
vector trace_endpos, trace_plane_normal;
vector v_forward, v_right, v_up;
float input_timelength, input_buttons;
vector input_angles, input_movevalues;

// The server also skips what the entity to ignore owns, and the world owns
// everything unowned: to ignore none is to ignore every brush entity.
void Trace(vector start, vector mins, vector maxs, vector end)
{
	trap(G_TRACECAPSULE, start.x, start.y, start.z, end.x, end.y, end.z, MOVE_NOMONSTERS,
		moving, mins.x, mins.y, mins.z, maxs.x, maxs.y, maxs.z);
	trace_allsolid = globals.trace_allsolid;
	trace_startsolid = globals.trace_startsolid;
	trace_fraction = globals.trace_fraction;
	trace_endpos = globals.trace_endpos;
	trace_plane_normal = globals.trace_plane_normal;
	trace_plane_dist = globals.trace_plane_dist;
	trace_ent = to_entity(globals.trace_ent);
}

// The server keeps the trigger among the solid entities, where it was linked,
// and passes over it while it is SOLID_NOT: it is solid for this trace only, and
// has a model only then, or clients would be told of it. The trace ignores the
// world, which leaves out all brushes that do not have an owner; a trigger owns
// itself.
float Touch_Brush(entity trigger, vector origin)
{
	entvars_t &v = entities[trigger].v;
	const float model = entities[trigger].trigger.model;
	if (model == 0)
		return 1;
	v.solid = SOLID_BSP;
	v.modelindex = model;
	trap(G_TRACECAPSULE, origin.x, origin.y, origin.z, origin.x, origin.y, origin.z, MOVE_NOMONSTERS,
		world, PLAYER_MINS.x, PLAYER_MINS.y, PLAYER_MINS.z, PLAYER_MAXS.x, PLAYER_MAXS.y, PLAYER_MAXS.z);
	v.solid = SOLID_NOT;
	v.modelindex = 0;
	return to_entity(globals.trace_ent) == trigger;
}

float pointcontents(vector point)
{
	return static_cast<float>(trap(G_POINTCONTENTS, point.x, point.y, point.z));
}

void makevectors(vector angles)
{
	trap(G_MAKEVECTORS, &angles);
	v_forward = globals.v_forward;
	v_right = globals.v_right;
	v_up = globals.v_up;
}
