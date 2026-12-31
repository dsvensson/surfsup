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
