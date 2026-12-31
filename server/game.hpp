#pragma once

#include "engine.hpp"
#include "shared/defs.h"

#include <string>
#include <vector>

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
	int sequence; // of the last command
	int breaks;   // counts how often the server put the player elsewhere, as by kill

	// an entity's from the map
	const char *targetname, *target;
	record_t trigger;
	float wait, ready; // a trigger_multiple's seconds between two firings, and when it may again
	Mover mover;

	entity sent; // the player or the brush that this entity tells clients of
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
void set_spawn_point(entity player);
void fire(const char *target);

// mover.cpp
void mover_use(entity e);
void mover_think(entity e);
void mover_blocked(entity e, entity player);

// send.cpp
void add_player_senders();
void send_world(const std::vector<entity> &triggers, const std::vector<entity> &walls);
void send_movers();
void send_player(entity player);
bool send(entity e, entity client, int flags);

// shared/
extern entity moving; // the player that the shared code works on
extern pstate_t ps;
extern float pm_onground, pm_waterlevel, pm_watertype;
extern entity pm_groundentity;
extern vector spawn_origin, spawn_angles, event_angles;
extern float events, event_time;
void Game_Command();
void Respawn();
void Wire_Message();
extern record_t wire_record;
extern pstate_t wire_state;
extern float wire_player, wire_frame, wire_breaks, wire_records;
float Touch(entity trigger, float kind, vector mins, vector maxs, vector v, vector a, float f);
