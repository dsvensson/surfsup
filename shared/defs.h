#ifndef DEFS_H
#define DEFS_H

// Shared code is C as fteqcc compiles it, into version 6 bytecode, and is also
// compiled as C++ through server/qc.hpp. Both must compute the same bits;
// test/dialect.c tries each construct used here in both.
//
// - Types are float, vector, structs of them, and entity. No int, double,
//   pointer, array, switch (C++ has none on floats) or recursion.
// - Float literals carry f and have no exponent: fteqcc cannot read 1e-3f.
// - Vectors are written vec(x, y, z), flags tested with bit(x, FLAG).
// - Conditions are comparisons. fteqcc branches on the bits of x in if (!x),
//   where -0 is not zero.
// - Write 0.0f - x, not -x: fteqcc compiles it so, and it is +0 for x = 0.
//   Negative literals and -v of a vector are fine.
// - Never scale a vector in place by its own component, v = v * v.x: ezQuake's
//   VM overwrites v.x before it scales y and z. Copy the component first.
//   The test's loader finds these in the bytecode.
// - One call with side effects per expression: C++ does not order them.
// - A global with an initialiser is a constant; set the others in code.
// - Where the engine compares a float with a double constant, write the
//   comparison that is exact in float: n.z < 0.7 is n.z <= 0.7f, and
//   d < -0.1 is d <= -0.1f.
//
// Precedence, block scope and short-circuit && and || are C's, by the flags in
// cmake/csprogs.cmake.
//
// Client code may also use arrays, but must read a vector array's element in a
// statement of its own: fteqcc loses y and z across another call or element.

#ifdef __FTEQCC__
#define vec(x, y, z) [x, y, z]
#define bit(x, flag) (((x) & (flag)) != 0)
#endif

typedef struct {
	vector origin, velocity;
	float jump_held, waterjumptime, health;
	float run_state; // RUN_*
	float run_time;  // in ms, always whole
	float run_next;  // the number of the zone to reach next
} pstate_t;

const vector PLAYER_MINS = vec(-16, -16, -24);
const vector PLAYER_MAXS = vec(16, 16, 32);

const float BUTTON_JUMP = 2;

// What a client has to know of a trigger or a solid brush entity. The box is the
// absmin and absmax that the server gives the entity.
typedef struct {
	float kind; // TRIGGER_* or RECORD_*
	vector mins, maxs;
	vector origin; // of the brush
	float model;   // its index, or 0 for a trigger that is all of the box
	vector v, a;   // what a trigger does
	float f;
} record_t;

// what a trigger does, by its v, a and f
const float TRIGGER_NONE = 0;
const float TRIGGER_PUSH = 1;       // sets the velocity to v
const float TRIGGER_TELEPORT = 2;   // puts the player at v, facing a, at rest
const float TRIGGER_HURT = 3;       // takes f health a second
const float TRIGGER_START = 4;      // the clock starts on leaving it
const float TRIGGER_CHECKPOINT = 5; // the run's zones are numbered f = 1, 2...
const float TRIGGER_FINISH = 6;     // ...and this is the last
const float RECORD_WALL = 7;
const float RECORD_PLAYER = 8;      // not of the world: see shared/wire.c

// what is to be sent again
const float WIRE_WORLD = 1; // the player's spawn point and the number of records
const float WIRE_CHANGED = 2;

const float RUN_IDLE = 0;
const float RUN_ARMED = 1; // in the start zone
const float RUN_RUNNING = 2;
const float RUN_FINISHED = 3;

const float EVENT_FACE = 1;
const float EVENT_SPLIT = 2;
const float EVENT_FINISH = 4;

// the engine's defaults for sv_gravity and so on
const float GRAVITY = 800;
const float STOPSPEED = 100;
const float MAXSPEED = 320;
const float ACCELERATE = 10;
const float FRICTION = 4;
const float WATERACCELERATE = 10;
const float WATERFRICTION = 4;

#endif
