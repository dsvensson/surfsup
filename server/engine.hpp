#pragma once

// What the server and a native game module are to each other: ezQuake's
// g_public.h and progdefs.h, as far as this mod uses them.

#include "qc.hpp"

#include <bit>
#include <cstdint>
#include <type_traits>

inline constexpr int GAME_API_VERSION = 18;
inline constexpr int MAX_CLIENTS = 32; // entities 1 to 32 are theirs

enum game_import_t {
	G_ERROR = 2,
	G_GETENTITYTOKEN = 3,
	G_SPAWN_ENT = 4,
	G_PRECACHE_MODEL = 7,
	G_LIGHTSTYLE = 8,
	G_SETORIGIN = 9,
	G_SETSIZE = 10,
	G_SETMODEL = 11,
	G_BPRINT = 12,
	G_SPRINT = 13,
	G_LOCALCMD = 20,
	G_CVAR = 21,
	G_POINTCONTENTS = 27,
	G_GETINFOKEY = 34,
	G_WRITEBYTE = 37,
	G_WRITELONG = 40,
	G_CMD_ARGC = 56,
	G_CMD_ARGV = 57,
	G_TRACECAPSULE = 58, // traces a box, whatever the name
	G_CVAR_SET_FLOAT = 66,
	G_MAP_EXTENSION = 68,
	G_MAKEVECTORS = 87,

	// from 256 on by the name given to G_MAP_EXTENSION
	G_MAPGLOBAL = 256,
	G_ENABLERUNCLIENTCOMMAND,
	G_RUNSTANDARDPLAYERPHYSICS,
	G_MAPEXTFIELDPTR,
	G_SETEXTFIELDPTR,
	G_SETSENDNEEDED,
};

enum game_export_t {
	GAME_INIT,
	GAME_LOADENTS,
	GAME_SHUTDOWN,
	GAME_CLIENT_CONNECT,
	GAME_PUT_CLIENT_IN_SERVER,
	GAME_CLIENT_USERINFO_CHANGED,
	GAME_CLIENT_DISCONNECT,
	GAME_CLIENT_COMMAND,
	GAME_CLIENT_PRETHINK,
	GAME_CLIENT_THINK,
	GAME_CLIENT_POSTTHINK,
	GAME_START_FRAME,
	GAME_SETCHANGEPARMS,
	GAME_SETNEWPARMS,
	GAME_CONSOLE_COMMAND,
	GAME_EDICT_TOUCH,
	GAME_EDICT_THINK,
	GAME_EDICT_BLOCKED,
	GAME_CLIENT_SAY,
	GAME_PAUSED_TIC,
	GAME_CLEAR_EDICT,
	GAME_EDICT_CSQCSEND = 200,
	GAME_QCREQUEST,
	GAME_CLIENT_RUNCOMMAND,
};

enum fieldtype_t { F_FLOAT = 1, F_VECTOR = 3 };

struct field_t {
	intptr_t name;
	int ofs, type;
};

struct gameData_t {
	intptr_t ents;
	int sizeofent;
	intptr_t global, fields;
	int APIversion, maxentities;
};

// With sv_pr2references a string is the distance in bytes from the first
// entity to where its pointer is, and a function likewise, or 0 for none.
using string_ref = int;
using func_ref = int;
// An entity is the distance in bytes from the first entity.
using entity_ref = int;

struct globalvars_t {
	int pad[28];
	entity_ref self, other, world;
	float time, frametime;
	entity_ref newmis;
	float force_retouch;
	string_ref mapname;
	float serverflags, total_secrets, total_monsters, found_secrets, killed_monsters;
	float parm[16];
	vector v_forward, v_up, v_right;
	float trace_allsolid, trace_startsolid, trace_fraction;
	vector trace_endpos, trace_plane_normal;
	float trace_plane_dist;
	entity_ref trace_ent;
	float trace_inopen, trace_inwater;
	entity_ref msg_entity;
	func_ref main, StartFrame, PlayerPreThink, PlayerPostThink, ClientKill, ClientConnect,
		PutClientInServer, ClientDisconnect, SetNewParms, SetChangeParms;
};

struct entvars_t {
	float modelindex;
	vector absmin, absmax;
	float ltime, lastruntime, movetype, solid;
	vector origin, oldorigin, velocity, angles, avelocity;
	string_ref classname, model;
	float frame, skin, effects;
	vector mins, maxs, size;
	func_ref touch, use, think, blocked;
	float nextthink;
	entity_ref groundentity;
	float health, frags, weapon;
	string_ref weaponmodel;
	float weaponframe, currentammo, ammo_shells, ammo_nails, ammo_rockets, ammo_cells, items, takedamage;
	entity_ref chain;
	float deadflag;
	vector view_ofs;
	float button0, button1, button2, impulse, fixangle;
	vector v_angle;
	string_ref netname;
	entity_ref enemy;
	float flags, colormap, team, max_health, teleport_time, armortype, armorvalue, waterlevel, watertype,
		ideal_yaw, yaw_speed;
	entity_ref aiment, goalentity;
	float spawnflags;
	string_ref target, targetname;
	float dmg_take, dmg_save;
	entity_ref dmg_inflictor, owner;
	vector movedir;
	string_ref message;
	float sounds;
	string_ref noise, noise1, noise2, noise3;
};

static_assert(sizeof(globalvars_t) == 4 * 90 && sizeof(entvars_t) == 4 * 102);

inline constexpr float MOVETYPE_NONE = 0;
inline constexpr float MOVETYPE_WALK = 3;
inline constexpr float MOVETYPE_PUSH = 7;

inline constexpr float SOLID_NOT = 0;
inline constexpr float SOLID_SLIDEBOX = 3;
inline constexpr float SOLID_BSP = 4; // only with MOVETYPE_PUSH

inline constexpr int FL_CLIENT = 8;
inline constexpr int FL_ITEM = 256;
inline constexpr int FL_ONGROUND = 512;

inline constexpr int PRINT_HIGH = 2;

inline constexpr int MOVE_NOMONSTERS = 1;

inline constexpr int MSG_CSQC = 5; // what GAME_EDICT_CSQCSEND writes
inline constexpr float PVSF_IGNOREPVS = 3;

// The server passes this function to dllEntry. Every argument is one machine
// word, a float its bits.
extern intptr_t (*syscall)(intptr_t call, ...);

inline intptr_t word(float f) { return std::bit_cast<int32_t>(f); }
template <typename T> requires std::is_integral_v<T> || std::is_enum_v<T>
intptr_t word(T i) { return static_cast<intptr_t>(i); }
inline intptr_t word(const void *p) { return reinterpret_cast<intptr_t>(p); }

template <typename... Args>
intptr_t trap(game_import_t call, Args... args)
{
	return syscall(call, word(args)...);
}

inline void error(const char *message) { trap(G_ERROR, message); } // does not return
inline bool entity_token(char *token, int size) { return trap(G_GETENTITYTOKEN, token, size) != 0; }
inline entity spawn() { return static_cast<entity>(trap(G_SPAWN_ENT)); }

// the server keeps the pointers it gets from these three
inline void precache_model(const char *name) { trap(G_PRECACHE_MODEL, name); }
inline void lightstyle(int style, const char *value) { trap(G_LIGHTSTYLE, style, value); }
inline void setmodel(entity e, const char *name) { trap(G_SETMODEL, e, name); }

inline void setorigin(entity e, vector v) { trap(G_SETORIGIN, e, v.x, v.y, v.z); }
inline void setsize(entity e, vector mins, vector maxs)
{
	trap(G_SETSIZE, e, mins.x, mins.y, mins.z, maxs.x, maxs.y, maxs.z);
}

inline void sprint(entity client, const char *text) { trap(G_SPRINT, client, PRINT_HIGH, text, 0); }
inline void bprint(const char *text) { trap(G_BPRINT, PRINT_HIGH, text, 0); }
inline void localcmd(const char *text) { trap(G_LOCALCMD, text); }
inline int argc() { return static_cast<int>(trap(G_CMD_ARGC)); }
inline void argv(int i, char *value, int size) { trap(G_CMD_ARGV, i, value, size); }
inline void infokey(entity e, const char *key, char *value, int size) { trap(G_GETINFOKEY, e, key, value, size); }
inline float cvar(const char *name) { return std::bit_cast<float>(static_cast<int32_t>(trap(G_CVAR, name))); }
inline void cvar_set(const char *name, float value) { trap(G_CVAR_SET_FLOAT, name, value); }

inline bool map_extension(const char *name, game_import_t call) { return trap(G_MAP_EXTENSION, name, call) >= 0; }
inline bool map_global(const char *name, float *f) { return trap(G_MAPGLOBAL, name, F_FLOAT, f) > 0; }
inline bool map_global(const char *name, vector *v) { return trap(G_MAPGLOBAL, name, F_VECTOR, v) > 0; }
inline void enable_run_client_command() { trap(G_ENABLERUNCLIENTCOMMAND, 1); }
inline void runstandardplayerphysics(entity e) { trap(G_RUNSTANDARDPLAYERPHYSICS, e); }
inline intptr_t map_ext_field(const char *name) { return trap(G_MAPEXTFIELDPTR, name); }

// asks for GAME_EDICT_CSQCSEND, which may well come once for several of these; client 0 is all
inline void set_send_needed(entity e, int flags, entity client) { trap(G_SETSENDNEEDED, e, flags, client); }
inline void write_byte(int value) { trap(G_WRITEBYTE, MSG_CSQC, value); }
inline void write_float(float value) { trap(G_WRITELONG, MSG_CSQC, value); }

inline void set_ext_field(const void *entity_data, intptr_t field, float value)
{
	trap(G_SETEXTFIELDPTR, entity_data, field, &value, sizeof value);
}
