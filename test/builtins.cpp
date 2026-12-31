// What the engine gives shared code, for the VM: ezQuake's CSQC builtins, by
// the numbers of fteextensions.qc. The bodies are those of its pr_cmds.c.

#include "qclib.hpp"

#include <cmath>

static void PF_rint(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	const float f = G_FLOAT(OFS_PARM0);
	const double nudged = static_cast<double>(f) + (f > 0 ? 0.5 : -0.5);
	G_FLOAT(OFS_RETURN) = static_cast<float>(static_cast<int>(nudged));
}

static void PF_floor(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	G_FLOAT(OFS_RETURN) = static_cast<float>(std::floor(static_cast<double>(G_FLOAT(OFS_PARM0))));
}

static void PF_ceil(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	G_FLOAT(OFS_RETURN) = static_cast<float>(std::ceil(static_cast<double>(G_FLOAT(OFS_PARM0))));
}

static void PF_fabs(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	G_FLOAT(OFS_RETURN) = static_cast<float>(std::fabs(static_cast<double>(G_FLOAT(OFS_PARM0))));
}

static void PF_sqrt(pubprogfuncs_t *, globalvars_s *pr_globals)
{
	G_FLOAT(OFS_RETURN) = static_cast<float>(std::sqrt(static_cast<double>(G_FLOAT(OFS_PARM0))));
}

static void unknown(pubprogfuncs_t *progs, globalvars_s *)
{
	int number = 0;
	char name[64] = "?";
	progs->GetBuiltinCallInfo(progs, &number, name, sizeof name);
	progs->parms->Abort("builtin %s (#%d) is not implemented\n", name, number);
}

builtin_t builtins[NUM_BUILTINS];

static const bool filled = [] {
	for (builtin_t &builtin : builtins)
		builtin = unknown;
	builtins[36] = PF_rint;
	builtins[37] = PF_floor;
	builtins[38] = PF_ceil;
	builtins[43] = PF_fabs;
	builtins[62] = PF_sqrt;
	return true;
}();
