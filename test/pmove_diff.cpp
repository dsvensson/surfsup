// Walks a map with ezQuake's own pmove.c, patched, and, from the same state and input at
// every step, with shared/pmove.c natively and as bytecode. All three must
// agree on every bit.

#include "server/qc.hpp"
#include "vm.hpp"
#include "world.hpp"

#include "shared/defs.h"
#include "shared/pmove.c"

extern "C" {
#include "engine.h"
}

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <string_view>
#include <vector>

float input_timelength, input_buttons;
vector input_angles, input_movevalues;

struct State {
	vector origin, velocity;
	float jump_held, waterjumptime;
	float onground, waterlevel, watertype;
};
static constexpr std::array<const char *, 11> FIELDS{"origin.x", "origin.y", "origin.z", "velocity.x", "velocity.y",
	"velocity.z", "jump_held", "waterjumptime", "onground", "waterlevel", "watertype"};
using Floats = std::array<float, FIELDS.size()>;

static Floats floats(const State &s) { return std::bit_cast<Floats>(s); }
static bool same(const State &a, const State &b) { return std::memcmp(&a, &b, sizeof a) == 0; }

// ---- the three moves ----

static State engine_step(const State &from, engine_cmd_t cmd, int ms, int in_float, int svtrace)
{
	engine_player_t p{
		.origin = {from.origin.x, from.origin.y, from.origin.z},
		.velocity = {from.velocity.x, from.velocity.y, from.velocity.z},
		.waterjumptime = from.waterjumptime,
		.jump_held = from.jump_held != 0,
		.onground = from.onground != 0,
		.waterlevel = 0,
		.watertype = 0,
	};
	cmd.msec = static_cast<unsigned char>(ms);
	pm_float = in_float;
	pm_svtrace = svtrace;
	Engine_RunCmd(&p, &cmd);
	return {vec(p.origin[0], p.origin[1], p.origin[2]), vec(p.velocity[0], p.velocity[1], p.velocity[2]),
		static_cast<float>(p.jump_held), p.waterjumptime, static_cast<float>(p.onground),
		static_cast<float>(p.waterlevel), static_cast<float>(p.watertype)};
}

static void set_input(const engine_cmd_t &cmd)
{
	input_timelength = static_cast<float>(cmd.msec) / 1000.0f;
	input_buttons = cmd.buttons;
	input_angles = vec(cmd.angles[0], cmd.angles[1], cmd.angles[2]);
	input_movevalues = vec(cmd.forwardmove, cmd.sidemove, cmd.upmove);
}

template <class Move> static State native(const State &from, Move move)
{
	ps = {};
	ps.origin = from.origin;
	ps.velocity = from.velocity;
	ps.jump_held = from.jump_held;
	ps.waterjumptime = from.waterjumptime;
	move();
	return {ps.origin, ps.velocity, ps.jump_held, ps.waterjumptime, pm_onground, pm_waterlevel, pm_watertype};
}

struct Bytecode {
	explicit Bytecode(const char *dat) : vm(dat) {}

	State run(const State &from, unsigned function, float parm = 0) const
	{
		put(timelength, input_timelength);
		put(buttons, input_buttons);
		put(angles, input_angles);
		put(movevalues, input_movevalues);
		put(origin, from.origin);
		put(velocity, from.velocity);
		put(jump_held, from.jump_held);
		put(waterjumptime, from.waterjumptime);
		*vm.parm(0) = parm;
		vm.call(function);
		State to;
		std::memcpy(&to.origin, origin, sizeof to.origin);
		std::memcpy(&to.velocity, velocity, sizeof to.velocity);
		to.jump_held = *jump_held;
		to.waterjumptime = *waterjumptime;
		to.onground = *onground;
		to.waterlevel = *waterlevel;
		to.watertype = *watertype;
		return to;
	}

	Vm vm;
	unsigned step = vm.function("PM_Step"), move = vm.function("PM_Move");

private:
	template <class T> static void put(float *global, const T &value) { std::memcpy(global, &value, sizeof value); }

	float *timelength = vm.global("input_timelength"), *buttons = vm.global("input_buttons"),
		  *angles = vm.global("input_angles"), *movevalues = vm.global("input_movevalues"),
		  *origin = vm.global("ps.origin"), *velocity = vm.global("ps.velocity"),
		  *jump_held = vm.global("ps.jump_held"), *waterjumptime = vm.global("ps.waterjumptime"),
		  *onground = vm.global("pm_onground"), *waterlevel = vm.global("pm_waterlevel"),
		  *watertype = vm.global("pm_watertype");
};

// ---- the player ----

// Draws are never two in one unordered expression, so that every compiler
// walks alike.
static std::mt19937 rng;

static int below(int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); }
static bool chance(int n) { return below(n) == 0; }
static float between(float low, float high)
{
	return low + (high - low) * static_cast<float>(rng() >> 8) * 0x1p-24f;
}

// as MSG_WriteAngle16 sends it and MSG_ReadAngle16 reads it
static float network_angle(float degrees)
{
	const int sent = static_cast<int>(degrees * 65536 / 360) & 65535;
	return static_cast<float>(static_cast<short>(sent) * (360.0 / 65536));
}

struct Player {
	engine_cmd_t next()
	{
		if (--held < 0) {
			static constexpr std::array<int, 7> SPEEDS{0, 0, 400, 400, -400, 320, 127};
			held = below(80);
			forward = SPEEDS[static_cast<std::size_t>(below(7))];
			side = SPEEDS[static_cast<std::size_t>(below(7))];
			if (chance(2))
				side = -side;
			up = chance(4) ? (chance(2) ? 400 : -400) : 0;
			turn = chance(3) ? 0 : between(-4, 4);
			if (chance(4))
				pitch = between(-80, 80);
			jumping = below(3);
		}
		yaw = std::remainder(yaw + turn, 360.0f);
		const bool jump = jumping == 1 || (jumping == 2 && chance(3));
		return {
			.angles = {network_angle(pitch), network_angle(yaw), 0},
			.forwardmove = static_cast<short>(forward),
			.sidemove = static_cast<short>(side),
			.upmove = static_cast<short>(up),
			.buttons = static_cast<unsigned char>((jump ? 2 : 0) | (chance(8) ? 1 : 0)),
			.msec = static_cast<unsigned char>(chance(16) ? 1 + below(255) : 4 + below(17)),
		};
	}

	float yaw = between(-180, 180), pitch = 0, turn = 0;
	int held = 0, forward = 0, side = 0, up = 0, jumping = 0;
};

static std::vector<vector> spawn_points()
{
	std::vector<vector> spawns;
	std::string_view text = Engine_Entities();
	for (std::size_t begin; (begin = text.find('{')) != text.npos;) {
		const std::string_view entity = text.substr(begin, text.find('}', begin) - begin);
		text.remove_prefix(begin + entity.size());
		const std::size_t origin = entity.find("\"origin\" \"");
		if (entity.find("\"info_") == entity.npos || origin == entity.npos)
			continue;
		vector v;
		if (std::sscanf(std::string(entity.substr(origin + 10)).c_str(), "%f %f %f", &v.x, &v.y, &v.z) == 3)
			spawns.push_back(v);
	}
	return spawns;
}

static vector bounds_mins, bounds_maxs; // the world's

static bool in_world(vector p)
{
	return p.x > bounds_mins.x && p.y > bounds_mins.y && p.z > bounds_mins.z && p.x < bounds_maxs.x
		&& p.y < bounds_maxs.y && p.z < bounds_maxs.z && Engine_PointContents(&p.x) != CONTENT_SOLID;
}

// A spawn point, or anywhere in the open, half of the time near a func_wall;
// now and then inside a wall, for PM_NudgePosition.
static State random_start(const std::vector<vector> &spawns)
{
	State s{};
	if (chance(4) && !spawns.empty()) {
		s.origin = spawns[static_cast<std::size_t>(below(static_cast<int>(spawns.size())))];
		return s;
	}
	vector mins = bounds_mins, maxs = bounds_maxs;
	if (Engine_NumBrushes() > 1 && chance(2)) {
		Engine_BrushBounds(1 + below(Engine_NumBrushes() - 1), &mins.x, &maxs.x);
		mins -= vec(64, 64, 64);
		maxs += vec(64, 64, 64);
	}
	const bool anywhere = chance(16);
	for (int tries = 0; tries < 1000; tries++) {
		s.origin = {between(mins.x, maxs.x), between(mins.y, maxs.y), between(mins.z, maxs.z)};
		tracebox(s.origin, PLAYER_MINS, PLAYER_MAXS, s.origin, MOVE_NOMONSTERS, self);
		if (in_world(s.origin) && (anywhere || trace_startsolid == 0))
			break;
	}
	if (chance(2)) {
		const float speed = between(0, 2000);
		s.velocity = {between(-speed, speed), between(-speed, speed), between(-speed, speed)};
	}
	if (chance(16))
		s.waterjumptime = between(0, 0.5f);
	return s;
}

// ---- comparison ----

static void print(const char *who, const State &s)
{
	std::printf("  %-18s", who);
	for (float f : floats(s))
		std::printf(" %.9g", static_cast<double>(f));
	std::printf("\n");
}

static void print(const engine_cmd_t &cmd)
{
	std::printf("  %d ms, angles %.9g %.9g, move %d %d %d, buttons %d\n", cmd.msec, static_cast<double>(cmd.angles[0]),
		static_cast<double>(cmd.angles[1]), cmd.forwardmove, cmd.sidemove, cmd.upmove, cmd.buttons);
}

static bool agree(const char *what, long long step, const engine_cmd_t &cmd, const State &from, const State &engine,
	const State &cpp, const State &bytecode)
{
	if (same(engine, cpp) && same(cpp, bytecode))
		return true;
	std::printf("%s differs at step %lld:", what, step);
	for (std::size_t i = 0; i < FIELDS.size(); i++)
		if (floats(engine)[i] != floats(cpp)[i] || floats(cpp)[i] != floats(bytecode)[i])
			std::printf(" %s", FIELDS[i]);
	std::printf("\n");
	print(cmd);
	print("from", from);
	print("engine", engine);
	print("shared, C++", cpp);
	print("shared, bytecode", bytecode);
	return false;
}

// What one patch changes in the engine's steps.
struct Effect {
	void add(long long step, const State &without, const State &with)
	{
		if (same(without, with))
			return;
		steps++;
		const vector o = without.origin - with.origin, v = without.velocity - with.velocity;
		origin = std::max({origin, fabs(o.x), fabs(o.y), fabs(o.z)});
		velocity = std::max({velocity, fabs(v.x), fabs(v.y), fabs(v.z)});
		if (without.jump_held != with.jump_held || without.onground != with.onground
			|| without.waterlevel != with.waterlevel || without.watertype != with.watertype
			|| (without.waterjumptime != 0) != (with.waterjumptime != 0)) {
			if (flags++ < 10) {
				std::printf("step %lld: %s changes a flag\n", step, patch);
				print("without", without);
				print("with", with);
			}
		}
	}

	void report() const
	{
		std::printf("%s: %lld steps differ, origin by up to %.3g, velocity by up to %.3g, %lld in a flag\n", patch,
			steps, static_cast<double>(origin), static_cast<double>(velocity), flags);
	}

	const char *patch;
	long long steps = 0, flags = 0;
	float origin = 0, velocity = 0;
};

int main(int argc, char **argv)
{
	long long steps = 2'000'000;
	unsigned seed = 1037;
	const std::vector<std::string_view> args(argv + 1, argv + argc);
	for (std::size_t i = 2; i + 1 < args.size(); i += 2) {
		const char *end = args[i + 1].data() + args[i + 1].size();
		if (args[i] == "--steps")
			std::from_chars(args[i + 1].data(), end, steps);
		else if (args[i] == "--seed")
			std::from_chars(args[i + 1].data(), end, seed);
	}
	if (args.size() < 2 || args.size() % 2 != 0) {
		std::printf("usage: pmove_diff pmove.dat map.bsp [--steps n] [--seed n]\n");
		return 2;
	}

	// frametime needs no patch: the float quotient is the engine's rounded product
	for (int ms = 1; ms <= 255; ms++) {
		if (static_cast<float>(ms) / 1000.0f != static_cast<float>(ms * 0.001)) {
			std::printf("%d ms: frametime differs\n", ms);
			return 1;
		}
	}

	add_world_builtins();
	const Bytecode bytecode(args[0].data());
	bind_world_globals(bytecode.vm);
	Engine_LoadMap(args[1].data());
	Engine_BrushBounds(0, &bounds_mins.x, &bounds_maxs.x);
	const std::vector<vector> spawns = spawn_points();
	rng.seed(seed);

	Effect in_float{"engine_float"}, svtrace{"engine_svtrace"};
	int walks = 0, failures = 0;
	for (long long step = 0; step < steps && failures < 5; walks++) {
		State state = random_start(spawns);
		Player player;
		int still = 0;
		for (int length = 100 + below(2000); length > 0 && still < 200 && in_world(state.origin); length--) {
			const engine_cmd_t cmd = player.next();
			const State start = state;
			set_input(cmd);

			// SV_RunCmd halves a long command, and each half
			int ms = cmd.msec, parts = 1;
			for (; ms > 50; ms /= 2)
				parts *= 2;
			const float frametime = static_cast<float>(ms) / 1000.0f;
			bool ok = true;
			for (int i = 0; i < parts && ok; i++, step++) {
				const State from = state;
				state = engine_step(from, cmd, ms, 1, 1);
				in_float.add(step, engine_step(from, cmd, ms, 0, 1), state);
				svtrace.add(step, engine_step(from, cmd, ms, 1, 0), state);
				ok = agree("PM_Step", step, cmd, from, state, native(from, [&] { PM_Step(frametime); }),
					bytecode.run(from, bytecode.step, frametime));
			}
			if (ok)
				ok = agree("PM_Move", step, cmd, start, state, native(start, PM_Move), bytecode.run(start, bytecode.move));
			if (!ok) {
				failures++;
				break;
			}
			still = same(state, start) ? still + 1 : 0;
		}
	}

	std::printf("%lld steps in %d walks from %zu spawn points, %d brush models: %s\n", steps, walks, spawns.size(),
		Engine_NumBrushes(), failures ? "DIFFERENT" : "identical");
	in_float.report();
	svtrace.report();
	return failures != 0;
}
