// The module's two entry points, and its clients.

#include <algorithm>
#include <cstdlib>
#include <format>
#include <string>
#include <string_view>

#include "game.hpp"

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

intptr_t (*syscall)(intptr_t call, ...);
Entity entities[MAX_EDICTS];
globalvars_t globals;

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
		{"setsendneeded", G_SETSENDNEEDED},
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

// Puts a player where the shared code works on it.
static void load_player(entity player)
{
	set_spawn_point(player);
	moving = player;
	ps = entities[player].state;
	ps.origin = entities[player].v.origin;
	ps.velocity = entities[player].v.velocity;
}

static void store_player(entity player)
{
	entvars_t &v = entities[player].v;
	entities[player].state = ps;
	v.velocity = ps.velocity;
	v.health = ps.health;
	v.teleport_time = ps.waterjumptime;
	if (pm_onground != 0) {
		v.flags = static_cast<float>(static_cast<int>(v.flags) | FL_ONGROUND);
		v.groundentity = to_ref(pm_groundentity); // a mover takes along who stands on it
	} else {
		v.flags = static_cast<float>(static_cast<int>(v.flags) & ~FL_ONGROUND);
	}
	setorigin(player, ps.origin);
}

static void face(entity player, vector angles)
{
	entities[player].v.angles = angles;
	entities[player].v.fixangle = 1;
}

static void respawn(entity player)
{
	load_player(player);
	Respawn();
	store_player(player);
	entities[player].breaks++;
	face(player, spawn_angles);
}

static void spawn_player(entity player)
{
	entvars_t &v = entities[player].v;
	entities[player].classname = "player";
	v.flags = FL_CLIENT;
	v.movetype = MOVETYPE_WALK;
	v.solid = SOLID_SLIDEBOX;
	v.view_ofs = vec(0, 0, 22);
	setmodel(player, "progs/player.mdl");
	setsize(player, PLAYER_MINS, PLAYER_MAXS);
	respawn(player);
}

static void remove_player(entity player)
{
	entities[player].v.solid = SOLID_NOT;
	setmodel(player, "");
	setorigin(player, entities[player].v.origin); // for solid to take effect
}

static bool info_is(entity e, const char *key, std::string_view wanted)
{
	char value[8];
	infokey(e, key, value, sizeof value);
	return value == wanted;
}

static void announce_finish(entity player)
{
	char name[64];
	infokey(player, "name", name, sizeof name);
	const int ms = static_cast<int>(event_time);
	bprint(std::format("{} finished in {}:{:02}.{:03}\n", name, ms / 60000, ms / 1000 % 60, ms % 1000).c_str());
}

static void run_command(entity player, int sequence)
{
	Entity &p = entities[player];
	// After too many lost packets the server repeats the last command it has, or
	// skips some; and between two commands a mover may push the player.
	if (sequence != p.sequence + 1 || p.v.origin != p.state.origin || p.v.velocity != p.state.velocity)
		p.breaks++;
	p.sequence = sequence;

	load_player(player);
	Game_Command();
	store_player(player);
	entities[player].v.waterlevel = pm_waterlevel;
	entities[player].v.watertype = pm_watertype;

	// a client that runs the mod's csprogs has turned already
	if (bit(events, EVENT_FACE) && !info_is(player, "*csqcactive", "1"))
		face(player, event_angles);
	if (bit(events, EVENT_FINISH))
		announce_finish(player);
	send_player(player);
}

static float argument(int i)
{
	char value[32];
	argv(i, value, sizeof value);
	return std::strtof(value, nullptr);
}

// setpos x y z [pitch yaw]
static void setpos(entity player)
{
	vector angles = entities[player].v.v_angle;
	if (argc() > 5)
		angles = vec(argument(4), argument(5), 0);
	load_player(player);
	ps.origin = vec(argument(1), argument(2), argument(3));
	ps.velocity = vec(0, 0, 0);
	pm_onground = 0;
	store_player(player);
	entities[player].breaks++;
	face(player, angles);
}

// getpos [entity]
static void getpos(entity player)
{
	const entity e = argc() > 1 ? std::clamp(static_cast<entity>(argument(1)), 0, MAX_EDICTS - 1) : player;
	const entvars_t &v = entities[e].v;
	std::string line = std::format("origin {} {} {} velocity {} {} {}", v.origin.x, v.origin.y, v.origin.z,
		v.velocity.x, v.velocity.y, v.velocity.z);
	if (e > world && e <= MAX_CLIENTS) {
		const pstate_t &s = entities[e].state;
		line += std::format(" yaw {} onground {} on {} health {} run {} time {} next {}", v.v_angle.y,
			bit(v.flags, FL_ONGROUND), to_entity(v.groundentity), s.health, s.run_state, s.run_time, s.run_next);
	}
	sprint(player, (line + "\n").c_str());
}

// Returns whether the command is one of the mod's.
static bool client_command(entity player)
{
	char name[16];
	argv(0, name, sizeof name);
	const std::string_view command = name;

	if (command == "kill")
		respawn(player);
	else if (!info_is(world, "*cheats", "ON")) // the rest is for testing
		return false;
	else if (command == "setpos" && argc() > 3)
		setpos(player);
	else if (command == "getpos")
		getpos(player);
	else
		return false;
	return true;
}

EXPORT void dllEntry(intptr_t (*server)(intptr_t call, ...))
{
	syscall = server;
}

EXPORT intptr_t vmMain(int command, int arg0, int arg1, int, int, int, int, int, int, int, int, int, int)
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
			run_command(subject, arg1);
		else
			runstandardplayerphysics(subject);
		return 0;

	case GAME_START_FRAME:
		send_movers();
		return 0;
	case GAME_EDICT_CSQCSEND:
		return send(subject, to_entity(globals.other), arg0);

	// the movers' only
	case GAME_EDICT_THINK:
		mover_think(subject);
		return 0;
	case GAME_EDICT_BLOCKED:
		mover_blocked(subject, to_entity(globals.other));
		return 0;

	case GAME_CLIENT_COMMAND:
		return client_command(subject);

	// The rest have nothing to do here, and 0 lets the server go on: a changed
	// userinfo is allowed, and what is said is the server's to pass on.
	default:
		return 0;
	}
}
