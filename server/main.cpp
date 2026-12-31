// The module's two entry points, and its clients.

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <format>
#include <string>

#include "game.hpp"

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

intptr_t (*syscall)(intptr_t call, ...);
Entity entities[MAX_EDICTS];
globalvars_t globals;

static entity to_entity(entity_ref ref) { return ref / static_cast<int>(sizeof(Entity)); }

// By echo, as the server's own print for mods is silent in a client.
void print(const std::string &line)
{
	localcmd(std::format("echo \"{}\"\n", line).c_str());
}

static const gameData_t *init()
{
	static constexpr struct {
		const char *name;
		game_import_t call;
	} extensions[] = {
		{"map_global", G_MAPGLOBAL},
		{"EnableRunClientCommand", G_ENABLERUNCLIENTCOMMAND},
		{"runstandardplayerphysics", G_RUNSTANDARDPLAYERPHYSICS},
		{"MapExtFieldPtr", G_MAPEXTFIELDPTR},
		{"SetExtFieldPtr", G_SETEXTFIELDPTR},
	};
	for (const auto &e : extensions)
		if (!map_extension(e.name, e.call))
			error(std::format("surfsup needs a newer ezQuake server: this one has no {}", e.name).c_str());

	// where the server puts each command
	if (!map_global("input_timelength", &input_timelength) || !map_global("input_angles", &input_angles)
		|| !map_global("input_movevalues", &input_movevalues) || !map_global("input_buttons", &input_buttons))
		error("surfsup needs a newer ezQuake server: this one has no input_* globals");

	cvar_set("sv_pr2references", 1); // see string_ref

	// the server has read it for this map already
	if (cvar("sv_bigcoords") == 0)
		print("surfsup: sv_bigcoords is 0, players will be shown in the wrong places. Set it to 1 and restart the map");

	std::ranges::fill(entities, Entity{}); // the module may still be loaded from the last map

	static const field_t no_fields = {};
	static const gameData_t data = {word(entities), sizeof(Entity), word(&globals), word(&no_fields),
		GAME_API_VERSION, MAX_EDICTS};
	return &data;
}

// The server has zeroed the entity, by spawn() or for a new client.
static void clear_edict(entity e)
{
	const auto ref = [](const auto &pointer) {
		return static_cast<int>(reinterpret_cast<const char *>(&pointer) - reinterpret_cast<const char *>(entities));
	};
	entities[e].v.classname = ref(entities[e].classname);
	entities[e].v.model = ref(entities[e].model);
}

static void place_player(entity player, vector origin, vector angles)
{
	entvars_t &v = entities[player].v;
	entities[player].state = {};
	v.velocity = {};
	v.angles = angles;
	v.fixangle = 1;
	setorigin(player, origin);
}

static void spawn_player(entity player)
{
	entvars_t &v = entities[player].v;
	entities[player].classname = "player";
	v.health = 100;
	v.flags = FL_CLIENT;
	v.movetype = MOVETYPE_WALK;
	v.solid = SOLID_SLIDEBOX;
	v.view_ofs = vec(0, 0, 22);
	setmodel(player, "progs/player.mdl");
	setsize(player, PLAYER_MINS, PLAYER_MAXS);

	const entvars_t &spot = entities[spawn_point(player)].v;
	place_player(player, spot.origin + vec(0, 0, 1), spot.angles);
}

static void remove_player(entity player)
{
	entities[player].v.solid = SOLID_NOT;
	setmodel(player, "");
	setorigin(player, entities[player].v.origin); // for solid to take effect
}

static void run_command(entity player)
{
	entvars_t &v = entities[player].v;

	self = player;
	ps = entities[player].state;
	ps.origin = v.origin;
	ps.velocity = v.velocity;

	PM_Move();

	entities[player].state = ps;
	v.velocity = ps.velocity;
	v.teleport_time = ps.waterjumptime;
	v.waterlevel = pm_waterlevel;
	v.watertype = pm_watertype;
	if (pm_onground != 0) {
		v.flags = static_cast<float>(static_cast<int>(v.flags) | FL_ONGROUND);
		v.groundentity = globals.trace_ent; // the last trace of a move looks for the ground
	} else {
		v.flags = static_cast<float>(static_cast<int>(v.flags) & ~FL_ONGROUND);
	}
	setorigin(player, ps.origin);
}

static bool cheats()
{
	char value[8];
	infokey(world, "*cheats", value, sizeof value);
	return std::strcmp(value, "ON") == 0;
}

// Returns whether the command is one of the mod's.
static bool client_command(entity player)
{
	const entvars_t &v = entities[player].v;
	char name[16];
	argv(0, name, sizeof name);

	if (std::strcmp(name, "kill") == 0) {
		spawn_player(player);
		return true;
	}
	// for testing: setpos x y z [pitch yaw], and getpos
	if (std::strcmp(name, "setpos") == 0 && cheats() && argc() >= 4) {
		float f[] = {0, 0, 0, v.v_angle.x, v.v_angle.y};
		for (int i = 0; i < std::min(argc() - 1, 5); i++) {
			char value[32];
			argv(i + 1, value, sizeof value);
			f[i] = std::strtof(value, nullptr);
		}
		place_player(player, vec(f[0], f[1], f[2]), vec(f[3], f[4], 0));
		return true;
	}
	if (std::strcmp(name, "getpos") == 0 && cheats()) {
		sprint(player, std::format("origin {} {} {} velocity {} {} {} yaw {} onground {} on {}\n", v.origin.x, v.origin.y,
			v.origin.z, v.velocity.x, v.velocity.y, v.velocity.z, v.v_angle.y, bit(v.flags, FL_ONGROUND),
			to_entity(v.groundentity)).c_str());
		return true;
	}
	return false;
}

EXPORT void dllEntry(intptr_t (*server)(intptr_t call, ...))
{
	syscall = server;
}

EXPORT intptr_t vmMain(int command, int arg0, int, int, int, int, int, int, int, int, int, int, int)
{
	const entity subject = to_entity(globals.self);

	switch (command) {
	case GAME_INIT:
		return word(init());
	case GAME_LOADENTS:
		enable_run_client_command(); // for this map
		load_entities();
		return 0;
	case GAME_CLEAR_EDICT:
		clear_edict(subject);
		return 0;

	// arg0 is whether the client is a spectator, whom the server alone handles
	case GAME_PUT_CLIENT_IN_SERVER:
		if (arg0 == 0)
			spawn_player(subject);
		return 0;
	case GAME_CLIENT_DISCONNECT:
		if (arg0 == 0)
			remove_player(subject);
		return 0;
	case GAME_CLIENT_RUNCOMMAND:
		if (arg0 == 0)
			run_command(subject);
		else
			runstandardplayerphysics(subject);
		return 0;

	case GAME_CLIENT_COMMAND:
		return client_command(subject);

	// The rest have nothing to do here, and 0 lets the server go on: a changed
	// userinfo is allowed, and what is said is the server's to pass on.
	default:
		return 0;
	}
}
