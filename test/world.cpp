#include "world.hpp"
#include "qclib.hpp"
#include "server/qc.hpp"
#include "vm.hpp"

extern "C" {
#include "engine.h"
}

#include <cstring>

float trace_allsolid, trace_startsolid, trace_fraction, trace_plane_dist;
vector trace_endpos, trace_plane_normal;
vector v_forward, v_right, v_up;
entity trace_ent;
entity self = 1;

void tracebox(vector start, vector mins, vector maxs, vector end, float, entity ignore)
{
	const engine_trace_t trace = Engine_Trace(&start.x, &mins.x, &maxs.x, &end.x, ignore);
	trace_allsolid = static_cast<float>(trace.allsolid);
	trace_startsolid = static_cast<float>(trace.startsolid);
	trace_fraction = trace.fraction;
	trace_endpos = vec(trace.endpos[0], trace.endpos[1], trace.endpos[2]);
	trace_plane_normal = vec(trace.normal[0], trace.normal[1], trace.normal[2]);
}

float pointcontents(vector point)
{
	return static_cast<float>(Engine_PointContents(&point.x));
}

void makevectors(vector angles)
{
	AngleVectors(&angles.x, &v_forward.x, &v_right.x, &v_up.x);
}

static struct {
	float *allsolid, *startsolid, *fraction, *endpos, *plane_normal;
	float *forward, *right, *up;
} globals;

void bind_world_globals(const Vm &vm)
{
	globals = {
		.allsolid = vm.global("trace_allsolid"),
		.startsolid = vm.global("trace_startsolid"),
		.fraction = vm.global("trace_fraction"),
		.endpos = vm.global("trace_endpos"),
		.plane_normal = vm.global("trace_plane_normal"),
		.forward = vm.global("v_forward"),
		.right = vm.global("v_right"),
		.up = vm.global("v_up"),
	};
	std::memcpy(vm.global("self"), &self, sizeof self);
}

static vector parm(globalvars_s *pr_globals, int offset)
{
	vector v;
	std::memcpy(&v, &G_FLOAT(offset), sizeof v);
	return v;
}

static void PF_tracebox(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	tracebox(parm(pr_globals, OFS_PARM0), parm(pr_globals, OFS_PARM1), parm(pr_globals, OFS_PARM2),
		parm(pr_globals, OFS_PARM3), G_FLOAT(OFS_PARM4), G_INT(OFS_PARM5));
	*globals.allsolid = trace_allsolid;
	*globals.startsolid = trace_startsolid;
	*globals.fraction = trace_fraction;
	std::memcpy(globals.endpos, &trace_endpos, sizeof trace_endpos);
	std::memcpy(globals.plane_normal, &trace_plane_normal, sizeof trace_plane_normal);
}

static void PF_pointcontents(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	G_FLOAT(OFS_RETURN) = pointcontents(parm(pr_globals, OFS_PARM0));
}

static void PF_makevectors(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	makevectors(parm(pr_globals, OFS_PARM0));
	std::memcpy(globals.forward, &v_forward, sizeof v_forward);
	std::memcpy(globals.right, &v_right, sizeof v_right);
	std::memcpy(globals.up, &v_up, sizeof v_up);
}

void add_world_builtins()
{
	builtins[1] = PF_makevectors;
	builtins[41] = PF_pointcontents;
	builtins[90] = PF_tracebox;
}
