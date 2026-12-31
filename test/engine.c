// Runs ezQuake's pmove.c and cmodel.c without the engine: what sv_user.c and
// sv_world.c do around them, and as much of the services they call as a map
// needs to load.

#include "qwsvdef.h"
#include "engine.h"

// the world, then every func_wall
static physent_t brushes[MAX_PHYSENTS];
static int numbrushes;

static void AddBrush(cmodel_t *model)
{
	if (numbrushes == MAX_PHYSENTS)
		Sys_Error("too many brush entities");
	brushes[numbrushes++].model = model;
}

void Engine_LoadMap(const char *file)
{
	unsigned checksum, checksum2;
	cmodel_t *world;
	const char *entity, *end, *model;
	char key[] = "\"model\" \"*";

	CM_Init();
	world = CM_LoadMap((char *)file, true, CM_VIS_NO_PHS, &checksum, &checksum2);
	if (!world)
		Sys_Error("%s: not loaded", file);
	AddBrush(world);

	for (entity = CM_EntityString(); (entity = strchr(entity, '{')); entity = end) {
		char text[4096], name[16];
		end = strchr(entity, '}');
		if (!end)
			break;
		snprintf(text, sizeof(text), "%.*s", (int)(end - entity), entity);
		model = strstr(text, key);
		if (strstr(text, "\"func_wall\"") && model) {
			snprintf(name, sizeof(name), "*%d", atoi(model + sizeof(key) - 1));
			AddBrush(CM_InlineModel(name));
		}
	}
}

const char *Engine_Entities(void)
{
	return CM_EntityString();
}

int Engine_NumBrushes(void)
{
	return numbrushes;
}

void Engine_BrushBounds(int brush, float mins[3], float maxs[3])
{
	VectorCopy(brushes[brush].model->mins, mins);
	VectorCopy(brushes[brush].model->maxs, maxs);
}

// whether what SV_LinkEdict gives the entity as absmin and absmax touches a box
static qbool Touches(const physent_t *ent, const vec3_t boxmins, const vec3_t boxmaxs)
{
	int i;

	for (i = 0; i < 3; i++) {
		float absmin = ent->origin[i] + ent->model->mins[i] - 1;
		float absmax = ent->origin[i] + ent->model->maxs[i] + 1;
		if (absmin > boxmaxs[i] || absmax < boxmins[i])
			return false;
	}
	return true;
}

// The mod's tracebox looks along the whole move instead. A player who gets
// farther than this in one step, above some 5000 u/s at 50 ms, flies through a
// brush entity in the engine and hits it in the mod.
static void AddLinksToPmove(void)
{
	vec3_t pmove_mins, pmove_maxs;
	int i;

	for (i = 0; i < 3; i++) {
		pmove_mins[i] = pmove.origin[i] - 256;
		pmove_maxs[i] = pmove.origin[i] + 256;
	}
	for (i = 1; i < numbrushes; i++)
		if (Touches(&brushes[i], pmove_mins, pmove_maxs))
			pmove.physents[pmove.numphysent++] = brushes[i];
}

// SV_EntityToPmove, PM_PlayerMove, SV_PmoveToEntity
void Engine_RunCmd(engine_player_t *player, const engine_cmd_t *cmd)
{
	VectorCopy(player->origin, pmove.origin);
	VectorCopy(player->velocity, pmove.velocity);
	pmove.waterjumptime = player->waterjumptime;
	VectorCopy(cmd->angles, pmove.cmd.angles);
	pmove.cmd.forwardmove = cmd->forwardmove;
	pmove.cmd.sidemove = cmd->sidemove;
	pmove.cmd.upmove = cmd->upmove;
	pmove.cmd.buttons = cmd->buttons;
	pmove.cmd.msec = cmd->msec;
	pmove.pm_type = PM_NORMAL;
	pmove.onground = player->onground;
	pmove.jump_held = player->jump_held;
	pmove.jump_msec = 0;

	// let KTeams "broken ankle" code work
	if (pmove.velocity[2] == -270 && (pmove.cmd.buttons & BUTTON_JUMP))
		pmove.jump_held = true;

	pmove.physents[0] = brushes[0];
	pmove.numphysent = 1;
	AddLinksToPmove();

	// sv_phys.c's defaults, and pm_surffix
	memset(&movevars, 0, sizeof(movevars));
	movevars.gravity = 800;
	movevars.stopspeed = 100;
	movevars.maxspeed = 320;
	movevars.spectatormaxspeed = 500;
	movevars.accelerate = 10;
	movevars.airaccelerate = 0.7f;
	movevars.wateraccelerate = 10;
	movevars.friction = 4;
	movevars.waterfriction = 4;
	movevars.entgravity = 1;
	movevars.ktjump = 1;
	movevars.surffix = true;

	PM_PlayerMove();

	VectorCopy(pmove.origin, player->origin);
	VectorCopy(pmove.velocity, player->velocity);
	player->waterjumptime = pmove.waterjumptime;
	player->jump_held = pmove.jump_held;
	player->onground = pmove.onground;
	player->waterlevel = pmove.waterlevel;
	player->watertype = pmove.watertype;
}

static trace_t ClipMoveToEntity(physent_t *ent, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end)
{
	hull_t *hull = CM_ModelHullForSize(ent->model, mins, maxs);
	vec3_t offset, start_l, end_l;
	trace_t trace;

	VectorSubtract(hull->clip_mins, mins, offset);
	VectorAdd(offset, ent->origin, offset);
	VectorSubtract(start, offset, start_l);
	VectorSubtract(end, offset, end_l);
	trace = CM_HullTrace(hull, start_l, end_l);
	VectorAdd(trace.endpos, offset, trace.endpos);
	return trace;
}

// SV_Trace with MOVE_NOMONSTERS
engine_trace_t Engine_Trace(const float start[3], const float mins[3], const float maxs[3], const float end[3],
	int ignore)
{
	vec3_t s, n, x, e;
	trace_t clip, trace;
	engine_trace_t result;
	vec3_t boxmins, boxmaxs; // SV_MoveBounds
	int i;

	VectorCopy(start, s);
	VectorCopy(mins, n);
	VectorCopy(maxs, x);
	VectorCopy(end, e);

	for (i = 0; i < 3; i++) {
		boxmins[i] = min(s[i], e[i]) + n[i] - 1;
		boxmaxs[i] = max(s[i], e[i]) + x[i] + 1;
	}

	clip = ClipMoveToEntity(&brushes[0], s, n, x, e);
	for (i = 1; i < numbrushes && !clip.allsolid; i++) {
		if (!Touches(&brushes[i], boxmins, boxmaxs))
			continue;
		if (ignore == 0)
			continue; // "own missiles"
		trace = ClipMoveToEntity(&brushes[i], s, n, x, e);
		clip.startsolid |= trace.startsolid;
		if (trace.allsolid || trace.fraction < clip.fraction) {
			trace.startsolid |= clip.startsolid;
			clip = trace;
		}
	}

	result.allsolid = clip.allsolid;
	result.startsolid = clip.startsolid;
	result.fraction = clip.fraction;
	VectorCopy(clip.endpos, result.endpos);
	VectorCopy(clip.plane.normal, result.normal);
	return result;
}

int Engine_PointContents(const float point[3])
{
	vec3_t p;

	VectorCopy(point, p);
	return CM_HullPointContents(&brushes[0].model->hulls[0], brushes[0].model->hulls[0].firstclipnode, p);
}

//============================================================================

cvar_t pm_rampjump, sv_bspversion, sv_halflifebsp;

void Cvar_SetValue(cvar_t *var, const float value) { (void)var; (void)value; }
void Cvar_ForceSet(cvar_t *var, char *value) { (void)var; (void)value; }

void Sys_Error(const char *error, ...)
{
	va_list args;

	va_start(args, error);
	vprintf(error, args);
	va_end(args);
	printf("\n");
	exit(1);
}

void Host_Error(char *error, ...) { Sys_Error("%s", error); }

void Con_Printf(char *format, ...) { (void)format; }
void Con_DPrintf(char *format, ...) { (void)format; }

// one map in one run, so nothing is freed
void *Hunk_AllocName(size_t size, const char *name) { (void)name; return calloc(1, size + 1); }
void *Hunk_TempAlloc(size_t size) { return calloc(1, size + 1); }
void *Hunk_TempAllocMore(size_t size) { return calloc(1, size + 1); }
size_t Hunk_LowMark(void) { return 0; }
void Hunk_FreeToLowMark(size_t mark) { (void)mark; }
void Hunk_TempFlush(void) {}

static vfsfile_t vfs;
static FILE *vfs_file;

vfsfile_t *FS_OpenVFS(const char *filename, char *mode, relativeto_t relativeto)
{
	(void)relativeto;
	vfs_file = fopen(filename, mode);
	return vfs_file ? &vfs : NULL;
}

int VFS_READ(vfsfile_t *vf, void *buffer, int bytestoread, vfserrno_t *err)
{
	(void)vf;
	(void)err;
	return (int)fread(buffer, 1, bytestoread, vfs_file);
}

int VFS_SEEK(vfsfile_t *vf, int64_t pos, int whence)
{
	(void)vf;
	return fseek(vfs_file, (long)pos, whence);
}

int64_t VFS_GETLEN(vfsfile_t *vf)
{
	long pos = ftell(vfs_file), length;

	(void)vf;
	fseek(vfs_file, 0, SEEK_END);
	length = ftell(vfs_file);
	fseek(vfs_file, pos, SEEK_SET);
	return length;
}

qbool VFS_CLOSE(vfsfile_t *vf) { (void)vf; return fclose(vfs_file) == 0; }

byte *FS_LoadGameHunkFile(const char *path, int *len) { (void)path; (void)len; return NULL; }
void COM_FileBase(const char *in, char *out) { (void)in; strcpy(out, "map"); }
unsigned Com_BlockChecksum(void *buffer, int length) { (void)buffer; (void)length; return 0; }

size_t strlcpy(char *dst, const char *src, size_t size)
{
	return (size_t)snprintf(dst, size, "%s", src);
}
