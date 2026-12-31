#pragma once

#include "engine.hpp"
#include "shared/defs.h"

#include <string>

// What a client needs to know of a trigger to predict it: the arguments of Touch.
struct Trigger {
	float kind;
	vector mins, maxs, v, a;
	float f;
};

struct Mover {
	vector home, outside;
	float speed, wait, damage;
	bool is_button;
	int state;
};

struct Entity {
	entvars_t v; // the server's part, comes first

	// what v.classname and v.model refer to
	const char *classname, *model;

	// a player's own; between commands v.origin and v.velocity are the truth
	pstate_t state;

	// an entity's from the map
	const char *targetname, *target;
	Trigger trigger;
	float wait, ready; // a trigger_multiple's seconds between two firings, and when it may again
	Mover mover;
};

inline constexpr int MAX_EDICTS = 512; // more, and old clients cannot join

// Indexed by entity; world is 0.
extern Entity entities[MAX_EDICTS];
extern globalvars_t globals;

inline entity to_entity(entity_ref ref) { return ref / static_cast<int>(sizeof(Entity)); }
inline entity_ref to_ref(entity e) { return e * static_cast<int>(sizeof(Entity)); }

// main.cpp
void print(const std::string &line);

// world.cpp
void load_entities();
const entvars_t &spawn_point(entity player); // its origin and angles
void fire(const char *target);

// mover.cpp
void mover_use(entity e);
void mover_think(entity e);
void mover_blocked(entity e, entity player);

// shared/
extern pstate_t ps;
extern float pm_onground, pm_waterlevel, pm_watertype;
extern entity pm_groundentity;
extern vector spawn_origin, spawn_angles, event_angles;
extern float events, event_time;
void Game_Command();
void Respawn();
float Touch(float kind, vector mins, vector maxs, vector v, vector a, float f);
