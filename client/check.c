// Holds this side's Game_Command to the server's: from one state that it sent,
// over the player's own commands, to the next. With cl_surf_debug 1 says once a
// second how many it checked, and shows each that differs.

var float autocvar_cl_surf_debug = 0;

// the last state from the server
static pstate_t base;
static float base_frame, base_breaks, base_records;
static float base_known;

static float check_time;
static float checked, failed; // the states of this second
static float broken;          // no commands lead to them: a kill, a mover's push, a repeated command
static float unknown;         // the commands are gone, or the world is not all here
static float check_commands, check_speed, check_ahead;

typedef union {
	float f;
	entity e; // compared as its bits
} bits_t;

static float Check_Same(string field, string axis, float server, float client)
{
	bits_t s, c;
	s.f = server;
	c.f = client;
	if (s.e == c.e)
		return TRUE;
	print(sprintf("surf: command %g: %s%s is %.9g, the server has %.9g\n", wire_frame, field, axis, client, server));
	return FALSE;
}

static float Check_Vector(string field, vector server, vector client)
{
	return Check_Same(field, ".x", server.x, client.x)
		&& Check_Same(field, ".y", server.y, client.y)
		&& Check_Same(field, ".z", server.z, client.z);
}

static float Check_State(void)
{
	return Check_Vector("origin", wire_state.origin, ps.origin)
		&& Check_Vector("velocity", wire_state.velocity, ps.velocity)
		&& Check_Same("jump_held", "", wire_state.jump_held, ps.jump_held)
		&& Check_Same("waterjumptime", "", wire_state.waterjumptime, ps.waterjumptime)
		&& Check_Same("health", "", wire_state.health, ps.health)
		&& Check_Same("run_state", "", wire_state.run_state, ps.run_state)
		&& Check_Same("run_time", "", wire_state.run_time, ps.run_time)
		&& Check_Same("run_next", "", wire_state.run_next, ps.run_next);
}

static void Check(void)
{
	if (!base_known || !World_Known(base_records) || (wire_frame - base_frame > 60)) {
		unknown += 1;
		return;
	}
	if (wire_breaks != base_breaks) {
		broken += 1;
		return;
	}

	ps = base;
	for (float frame = base_frame + 1; frame <= wire_frame; frame += 1) {
		if (!Input_Get(frame)) {
			unknown += 1;
			return;
		}
		Game_Command();
		check_commands += 1;
	}
	checked += 1;
	check_speed = max(check_speed, vlen(ps.velocity));
	check_ahead = max(check_ahead, clientcommandframe - wire_frame);
	if (Check_State())
		return;

	failed += 1;
	print(sprintf("surf: from command %g at %.9v, velocity %.9v; the last: %g ms, angles %.9v, move %v, buttons %g\n",
		base_frame, base.origin, base.velocity, input_timelength * 1000, input_angles, input_movevalues, input_buttons));
}

// A state has arrived, in the wire_* globals.
void Check_Player(void)
{
	if (bit(wire_player, WIRE_WORLD))
		base_records = wire_records;
	if (base_known && (wire_frame == base_frame) && (wire_breaks == base_breaks))
		return; // sent again

	if (autocvar_cl_surf_debug != 0)
		Check();
	base = wire_state;
	base_frame = wire_frame;
	base_breaks = wire_breaks;
	base_known = TRUE;
}

void Check_Report(void)
{
	if ((autocvar_cl_surf_debug == 0) || (time < check_time))
		return;
	print(sprintf("surf: %g states checked, %g failed, %g broken, %g unknown; %g commands, up to %g u/s, %g ahead\n",
		checked, failed, broken, unknown, check_commands, rint(check_speed), check_ahead));
	check_time = time + 1;
	checked = failed = broken = unknown = check_commands = check_speed = check_ahead = 0;
}
