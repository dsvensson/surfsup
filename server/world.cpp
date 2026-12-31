// The map's entities: reads the entity lump and spawns what this mod knows.

#include <cstdlib>
#include <format>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "game.hpp"

using Keys = std::map<std::string, std::string>;

// What the map has, each in the order of the entities.
static std::vector<entity> starts, routes, markers, destinations, triggers, movers, walls, all;

static const char *text(const Keys &keys, const char *key)
{
	const auto it = keys.find(key);
	return it == keys.end() ? "" : it->second.c_str();
}

// A key that is absent or 0 has the default.
static float number(const Keys &keys, const char *key, float unset = 0)
{
	const float value = std::strtof(text(keys, key), nullptr);
	return value == 0 ? unset : value;
}

static vector vector3(const Keys &keys, const char *key)
{
	vector v = {};
	std::istringstream(text(keys, key)) >> v.x >> v.y >> v.z;
	return v;
}

static vector angles(const Keys &keys)
{
	return keys.contains("angles") ? vector3(keys, "angles") : vec(0, number(keys, "angle"), 0);
}

// Quake's SetMovedir
static vector direction(const Keys &keys)
{
	const vector a = angles(keys);
	if (a == vec(0, -1, 0))
		return vec(0, 0, 1);
	if (a == vec(0, -2, 0))
		return vec(0, 0, -1);
	makevectors(a);
	return v_forward;
}

static const char *keep(const char *string) // for pointers that stay
{
	static std::set<std::string> strings;
	return strings.insert(string).first->c_str();
}

static entity find(const std::vector<entity> &among, std::string_view targetname)
{
	for (entity e : among)
		if (!targetname.empty() && entities[e].targetname == targetname)
			return e;
	return world;
}

static void worldspawn(entity, const Keys &)
{
	static constexpr const char *styles[] = {
		"m", // normal
		"mmnmmommommnonmmonqnmmo", // flicker, first variety
		"abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba", // slow strong pulse
		"mmmmmaaaaammmmmaaaaaabcdefgabcdefg", // candle, first variety
		"mamamamamama", // fast strobe
		"jklmnopqrstuvwxyzyxwvutsrqponmlkj", // gentle pulse
		"nmonqnmomnmomomno", // flicker, second variety
		"mmmaaaabcdefgmmmmaaaammmaamm", // candle, second variety
		"mmmaaammmaaammmabcdefaaaammmmabcdefmmmaaaa", // candle, third variety
		"aaaaaaaazzzzzzzz", // slow strobe
		"mmamammmmammamamaaamammma", // fluorescent flicker
		"abcdefghijklmnopqrrqponmlkjihgfedcba", // slow pulse, not to black
	};
	int style = 0;
	for (const char *value : styles)
		lightstyle(style++, value);

	precache_model("progs/player.mdl");
}

static void info_player_start(entity e, const Keys &keys)
{
	entities[e].v.origin = vector3(keys, "origin");
	entities[e].v.angles = angles(keys);
	starts.push_back(e);
}

static void info_teleport_destination(entity e, const Keys &keys)
{
	entities[e].v.origin = vector3(keys, "origin");
	entities[e].v.angles = angles(keys);
	destinations.push_back(e);
}

static void brush(entity e, const Keys &keys)
{
	setmodel(e, keep(text(keys, "model")));
	setorigin(e, vector3(keys, "origin"));

	float alpha = number(keys, "alpha");
	if (number(keys, "rendermode") != 0) // Half-Life's way
		alpha = number(keys, "renderamt") / 255;
	set_ext_field(&entities[e], map_ext_field("alpha"), alpha); // 0 is opaque too
}

static void func_wall(entity e, const Keys &keys)
{
	entities[e].v.solid = SOLID_BSP;
	entities[e].v.movetype = MOVETYPE_PUSH;
	brush(e, keys);
	walls.push_back(e);
}

static void func_illusionary(entity e, const Keys &keys)
{
	entities[e].v.solid = SOLID_NOT;
	entities[e].v.movetype = MOVETYPE_NONE;
	brush(e, keys);
}

// ---- triggers ----

// Its box is known to the server by now.
static void add_trigger(entity e, float kind)
{
	entities[e].trigger.kind = kind;
	entities[e].trigger.mins = entities[e].v.absmin;
	entities[e].trigger.maxs = entities[e].v.absmax;
	triggers.push_back(e);
}

static record_t &brush_trigger(entity e, const Keys &keys, float kind)
{
	Entity &trigger = entities[e];
	trigger.v.solid = SOLID_BSP; // to be linked as such, which Touch_Brush needs
	trigger.v.movetype = MOVETYPE_PUSH;
	trigger.v.owner = to_ref(e);
	setmodel(e, keep(text(keys, "model")));
	setorigin(e, vector3(keys, "origin"));
	trigger.trigger.origin = trigger.v.origin;
	trigger.trigger.model = trigger.v.modelindex;
	trigger.v.solid = SOLID_NOT;
	setmodel(e, "");
	add_trigger(e, kind);
	return trigger.trigger;
}

static void trigger_push(entity e, const Keys &keys)
{
	brush_trigger(e, keys, TRIGGER_PUSH).v = direction(keys) * number(keys, "speed", 1000) * 10;
}

static void trigger_teleport(entity e, const Keys &keys)
{
	if (number(keys, "StartDisabled") == 0) // nothing could enable it
		brush_trigger(e, keys, TRIGGER_TELEPORT);
}

static void trigger_hurt(entity e, const Keys &keys)
{
	brush_trigger(e, keys, TRIGGER_HURT).f = number(keys, "dmg", 5);
}

// A client has no use for it: it does nothing to the player.
static void trigger_multiple(entity e, const Keys &keys)
{
	brush_trigger(e, keys, TRIGGER_NONE);
	entities[e].wait = number(keys, "wait", 0.2f);
}

void Touch_Triggers()
{
	for (entity e : triggers) {
		Entity &touched = entities[e];
		const record_t &t = touched.trigger;
		if (Touch(e, t.kind, t.mins, t.maxs, t.v, t.a, t.f) == 0)
			continue;
		if (touched.wait != 0 && globals.time >= touched.ready) {
			touched.ready = touched.wait < 0 ? std::numeric_limits<float>::infinity() : globals.time + touched.wait;
			fire(touched.target);
		}
	}
}

void fire(const char *target)
{
	for (entity e : movers)
		if (*target != 0 && std::string_view(target) == entities[e].targetname)
			mover_use(e);
}

// ---- movers ----

static Mover &mover(entity e, const Keys &keys, float speed, float wait, float lip)
{
	entvars_t &v = entities[e].v;
	Mover &m = entities[e].mover;
	func_wall(e, keys);
	v.think = v.blocked = 1; // the server asks only whether there is one

	const vector way = direction(keys);
	m.home = v.origin;
	m.outside = v.origin + way * (fabs(way * v.size) - number(keys, "lip", lip));
	m.speed = number(keys, "speed", speed);
	m.wait = number(keys, "wait", wait);
	movers.push_back(e);
	return m;
}

static void func_button(entity e, const Keys &keys)
{
	mover(e, keys, 40, 1, 4).is_button = true;
}

static void func_door(entity e, const Keys &keys)
{
	mover(e, keys, 100, 3, 8).damage = number(keys, "dmg", 2);
}

// ---- the route, as KTX's race mode has it ----

static void zone(entity e, const Keys &keys, vector mins, vector maxs)
{
	entities[e].v.flags = FL_ITEM; // which widens the box as it does in KTX
	setsize(e, mins, maxs);
	setorigin(e, vector3(keys, "origin"));
	add_trigger(e, TRIGGER_NONE); // until link_route
}

static void race_route_start(entity e, const Keys &keys)
{
	zone(e, keys, PLAYER_MINS, PLAYER_MAXS);
	entities[e].v.angles = vec(number(keys, "race_route_start_pitch"), number(keys, "race_route_start_yaw"), 0);
	routes.push_back(e);
}

static void race_route_marker(entity e, const Keys &keys)
{
	const vector half = vector3(keys, "size") * 0.5f;
	zone(e, keys, -half, half);
	markers.push_back(e);
}

static constexpr struct {
	const char *name;
	void (*spawn)(entity, const Keys &);
} classes[] = {
	{"worldspawn", worldspawn},
	{"info_player_start", info_player_start},
	{"info_player_deathmatch", info_player_start},
	{"func_wall", func_wall},
	{"func_illusionary", func_illusionary},
	{"func_button", func_button},
	{"func_door", func_door},
	{"info_teleport_destination", info_teleport_destination},
	{"trigger_push", trigger_push},
	{"trigger_teleport", trigger_teleport},
	{"trigger_hurt", trigger_hurt},
	{"trigger_multiple", trigger_multiple},
	{"race_route_start", race_route_start},
	{"race_route_marker", race_route_marker},
};

static bool read_token(std::string &token)
{
	char buffer[1024];
	if (!entity_token(buffer, sizeof buffer))
		return false;
	token = buffer;
	return true;
}

static bool read_entity(Keys &keys)
{
	keys.clear();
	std::string key, value;
	if (!read_token(key)) // the opening brace
		return false;
	while (read_token(key) && key != "}" && read_token(value))
		keys[key] = value;
	return true;
}

static bool spawn_entity(const std::string &classname, const Keys &keys)
{
	for (const auto &c : classes) {
		if (classname == c.name) {
			const entity e = c.spawn == worldspawn ? world : spawn();
			entities[e].classname = c.name; // the server looks for info_player_start to place spectators
			entities[e].targetname = keep(text(keys, "targetname"));
			entities[e].target = keep(text(keys, "target"));
			all.push_back(e);
			c.spawn(e, keys);
			return true;
		}
	}
	return classname.starts_with("light") || classname == "info_null"; // for the compiler only
}

// ---- what needs all the entities ----

static void link_teleporters()
{
	std::string missing;
	for (entity e : triggers) {
		record_t &t = entities[e].trigger;
		if (t.kind != TRIGGER_TELEPORT)
			continue;
		const entity to = find(destinations, entities[e].target);
		if (to == world) {
			t.kind = TRIGGER_NONE;
			missing += std::format(" {}", entities[e].target);
		} else {
			t.v = entities[to].v.origin;
			t.a = entities[to].v.angles;
		}
	}
	if (!missing.empty())
		print("surfsup: teleporters do nothing, their destinations do not exist:" + missing);
}

// The first route's start, and the markers that its target leads through. The last is the finish.
static void link_route()
{
	if (routes.empty())
		return;
	record_t *last = nullptr;
	float count = 0;
	for (entity e = find(markers, entities[routes[0]].target); e != world; e = find(markers, entities[e].target)) {
		if (entities[e].trigger.kind != TRIGGER_NONE)
			break; // it leads back
		last = &entities[e].trigger;
		last->kind = TRIGGER_CHECKPOINT;
		last->f = ++count;
	}
	if (last) {
		last->kind = TRIGGER_FINISH;
		entities[routes[0]].trigger.kind = TRIGGER_START;
	}
}

// The name that a chain of targets ends in, which no entity has.
static std::string_view last_target(entity e)
{
	for (size_t links = 0; links < all.size(); links++) {
		const entity next = find(all, entities[e].target);
		if (next == world)
			return entities[e].target;
		e = next;
	}
	return ""; // a circle
}

// A trigger of its own, which has no brush: the zone is the room that the map's
// trigger is a curtain around, and that is the curtain's box.
static void add_zone(const record_t &curtain, float kind, float f)
{
	const entity e = spawn();
	entities[e].trigger = {kind, curtain.mins, curtain.maxs, {}, 0, {}, {}, f};
	triggers.push_back(e);
}

// surf_utopia had a clock of its own, worked by triggers around its spawn room
// and at the bottom. The clock was lost on the way from Counter-Strike, but the
// triggers still fire at it.
static void link_counter()
{
	const std::size_t count = triggers.size(); // the zones come after
	for (std::size_t i = 0; i < count; i++) {
		const entity e = triggers[i];
		if (entities[e].wait == 0)
			continue; // not a trigger_multiple
		if (last_target(e) == "counter_start")
			add_zone(entities[e].trigger, TRIGGER_START, 0);
		else if (last_target(e) == "counter_off")
			add_zone(entities[e].trigger, TRIGGER_FINISH, 1);
	}
}

static void print_zones()
{
	for (entity e : triggers) {
		const record_t &t = entities[e].trigger;
		if (t.kind < TRIGGER_START)
			continue;
		const char *name = t.kind == TRIGGER_START ? "start" : t.kind == TRIGGER_FINISH ? "finish" : "checkpoint";
		print(std::format("surfsup: {} {}: {} {} {} to {} {} {}", name, t.f, t.mins.x, t.mins.y, t.mins.z, t.maxs.x,
			t.maxs.y, t.maxs.z));
	}
}

void load_entities()
{
	Keys keys;
	std::map<std::string, int> unknown;

	for (auto *list : {&starts, &routes, &markers, &destinations, &triggers, &movers, &walls, &all})
		list->clear();
	add_player_senders();
	while (read_entity(keys)) {
		const std::string classname = text(keys, "classname");
		if (!spawn_entity(classname, keys))
			unknown[classname]++;
	}
	for (const auto &[classname, count] : unknown)
		print(std::format("surfsup: ignored {} {}", count, classname));

	link_teleporters();
	link_route();
	link_counter();
	print_zones();
	send_world(triggers, walls);
}

// Where the shared code puts the player on a respawn.
void set_spawn_point(entity player)
{
	entity spot = world;
	if (!routes.empty())
		spot = routes[0];
	else if (!starts.empty())
		spot = starts[static_cast<size_t>(player - 1) % starts.size()];
	spawn_origin = entities[spot].v.origin + vec(0, 0, 1);
	spawn_angles = entities[spot].v.angles;
}
