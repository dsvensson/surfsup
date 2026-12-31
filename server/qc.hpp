#pragma once

// Makes shared/ compile as C++: QuakeC's vector type, builtins and globals.
// Whoever links shared code defines what is only declared here.

#include <cmath>

struct vector {
	float x, y, z;
};

constexpr vector vec(float x, float y, float z) { return {x, y, z}; }

constexpr vector operator+(vector a, vector b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr vector operator-(vector a, vector b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr float operator*(vector a, vector b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr vector operator*(vector v, float f) { return {v.x * f, v.y * f, v.z * f}; }
constexpr vector operator*(float f, vector v) { return v * f; }
// these two as fteqcc compiles them: -0 and the last bit depend on it
constexpr vector operator-(vector v) { return vec(0, 0, 0) - v; }
constexpr vector operator/(vector v, float f) { return v * (1.0f / f); }

constexpr vector &operator+=(vector &a, vector b) { return a = a + b; }
constexpr vector &operator-=(vector &a, vector b) { return a = a - b; }
constexpr vector &operator*=(vector &v, float f) { return v = v * f; }
constexpr vector &operator/=(vector &v, float f) { return v = v / f; }

constexpr bool operator==(vector a, vector b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

constexpr bool bit(float x, float flag) { return (static_cast<int>(x) & static_cast<int>(flag)) != 0; }

using std::ceil;
using std::fabs;
using std::floor;
using std::sqrt;

// The engine's rint: half away from zero, never -0. C's differs, and has the
// name; adding 0.5f instead would round 0.49999997f up.
inline float qc_rint(float f)
{
	float whole = std::trunc(f);
	if (fabs(f - whole) >= 0.5f)
		whole += f > 0 ? 1.0f : -1.0f;
	return whole + 0.0f;
}
#define rint qc_rint

using entity = int;
inline constexpr entity world = 0;
extern entity self;

inline constexpr float MOVE_NOMONSTERS = 1;
void tracebox(vector start, vector mins, vector maxs, vector end, float nomonsters, entity ignore);
extern float trace_allsolid, trace_startsolid, trace_fraction, trace_plane_dist;
extern vector trace_endpos, trace_plane_normal;
extern entity trace_ent;

inline constexpr float CONTENT_EMPTY = -1;
inline constexpr float CONTENT_SOLID = -2;
inline constexpr float CONTENT_WATER = -3;
inline constexpr float CONTENT_SLIME = -4;
float pointcontents(vector point);

void makevectors(vector angles);
extern vector v_forward, v_right, v_up;

extern float input_timelength, input_buttons;
extern vector input_angles, input_movevalues;
