// The map's entities: reads the entity lump and spawns what this mod knows.

#include <cstdlib>
#include <format>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "game.hpp"

using Keys = std::map<std::string, std::string>;

static std::vector<entity> starts;

static const char *text(const Keys &keys, const char *key)
{
	const auto it = keys.find(key);
	return it == keys.end() ? "" : it->second.c_str();
}

static float number(const Keys &keys, const char *key)
{
	return std::strtof(text(keys, key), nullptr);
}

static vector vector3(const Keys &keys, const char *key)
{
	vector v = {};
	std::istringstream(text(keys, key)) >> v.x >> v.y >> v.z;
	return v;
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
	entvars_t &v = entities[e].v;
	v.origin = vector3(keys, "origin");
	v.angles = keys.contains("angles") ? vector3(keys, "angles") : vec(0, number(keys, "angle"), 0);
	starts.push_back(e);
}

static void brush(entity e, const Keys &keys)
{
	static std::set<std::string> names; // the server keeps pointers to them
	setmodel(e, names.insert(text(keys, "model")).first->c_str());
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
}

static void func_illusionary(entity e, const Keys &keys)
{
	entities[e].v.solid = SOLID_NOT;
	entities[e].v.movetype = MOVETYPE_NONE;
	brush(e, keys);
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
			c.spawn(e, keys);
			return true;
		}
	}
	return classname.starts_with("light") || classname == "info_null"; // for the compiler only
}

void load_entities()
{
	Keys keys;
	std::map<std::string, int> unknown;

	starts.clear();
	while (read_entity(keys)) {
		const std::string classname = text(keys, "classname");
		if (!spawn_entity(classname, keys))
			unknown[classname]++;
	}
	for (const auto &[classname, count] : unknown)
		print(std::format("surfsup: ignored {} {}", count, classname));
}

entity spawn_point(entity player)
{
	return starts.empty() ? world : starts[static_cast<size_t>(player - 1) % starts.size()];
}
