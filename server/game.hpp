#pragma once

#include "engine.hpp"
#include "shared/defs.h"

#include <string>

struct Entity {
	entvars_t v; // the server's part, comes first

	// what v.classname and v.model refer to
	const char *classname, *model;

	// a player's own; between commands v.origin and v.velocity are the truth
	pstate_t state;
};

inline constexpr int MAX_EDICTS = 512; // more, and old clients cannot join

// Indexed by entity; world is 0.
extern Entity entities[MAX_EDICTS];
extern globalvars_t globals;

// main.cpp
void print(const std::string &line);

// world.cpp
void load_entities();
entity spawn_point(entity player);

// shared/
extern pstate_t ps;
extern float pm_onground, pm_waterlevel, pm_watertype;
void PM_Move();
