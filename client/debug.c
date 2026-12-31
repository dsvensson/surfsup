// With cl_surf_debug 1, how well the prediction does, once a second, and what
// was wrong with each that the server did not confirm.

var float autocvar_cl_surf_debug = 0;

float debug_confirmed;
float debug_unknown; // before the world has arrived
float debug_steps;   // of the move, in this frame

// frames, by where the player was in them, and grains of the slide's sound
float debug_ground, debug_ramp, debug_air, debug_grains;
float debug_note, debug_volume; // of the last grain

static float debug_time;
static float debug_resyncs, debug_error; // the predictions that were wrong, and by how much at most
static float debug_moved;                // by the server: a kill or setpos
static float debug_frames, debug_all_steps, debug_most_steps;

typedef union {
	float f;
	entity e; // compared as its bits
} bits_t;

static float Debug_Same(string field, string axis, float server, float client)
{
	bits_t s, c;
	s.f = server;
	c.f = client;
	if (s.e == c.e)
		return TRUE;
	if (autocvar_cl_surf_debug != 0)
		print(sprintf("surf: command %g: %s%s is %.9g, the server has %.9g\n", wire_frame, field, axis, client, server));
	return FALSE;
}

static float Debug_SameVector(string field, vector server, vector client)
{
	return Debug_Same(field, ".x", server.x, client.x)
		&& Debug_Same(field, ".y", server.y, client.y)
		&& Debug_Same(field, ".z", server.z, client.z);
}

// Whether the state that has arrived is this one, to the bit.
float Debug_SameState(pstate_t state)
{
	return Debug_SameVector("origin", wire_state.origin, state.origin)
		&& Debug_SameVector("velocity", wire_state.velocity, state.velocity)
		&& Debug_Same("jump_held", "", wire_state.jump_held, state.jump_held)
		&& Debug_Same("waterjumptime", "", wire_state.waterjumptime, state.waterjumptime)
		&& Debug_Same("health", "", wire_state.health, state.health)
		&& Debug_Same("run_state", "", wire_state.run_state, state.run_state)
		&& Debug_Same("run_time", "", wire_state.run_time, state.run_time)
		&& Debug_Same("run_next", "", wire_state.run_next, state.run_next);
}

void Debug_Resync(float moved, float error)
{
	if (moved) {
		debug_moved += 1;
		return;
	}
	debug_resyncs += 1;
	debug_error = max(debug_error, error);
}

void Debug_Faced(float frame)
{
	if (autocvar_cl_surf_debug != 0)
		print(sprintf("surf: command %g turns the view, the server is at %g\n", frame, wire_frame));
}

// At the end of each frame.
void Debug_Frame(void)
{
	debug_frames += 1;
	debug_all_steps += debug_steps;
	debug_most_steps = max(debug_most_steps, debug_steps);
	debug_steps = 0;
	if (time < debug_time)
		return;
	debug_time = time + 1;
	if (autocvar_cl_surf_debug != 0) {
		print(sprintf("surf: %g confirmed, %g resynced by up to %g, %g moved, %g unknown; ", debug_confirmed, debug_resyncs,
			debug_error, debug_moved, debug_unknown));
		print(sprintf("%g ahead; %g frames of %.2f steps, at most %g\n", clientcommandframe - wire_frame, debug_frames,
			debug_all_steps / debug_frames, debug_most_steps));
		print(sprintf("surf: %g frames on the ground, %g on a ramp, %g in the air; %g grains, the last of note %g at %.2f\n",
			debug_ground, debug_ramp, debug_air, debug_grains, debug_note, debug_volume));
	}
	debug_confirmed = debug_resyncs = debug_error = debug_moved = debug_unknown = 0;
	debug_frames = debug_all_steps = debug_most_steps = 0;
	debug_ground = debug_ramp = debug_air = debug_grains = 0;
}
