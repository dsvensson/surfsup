// The player's move: ezQuake's pmove.c with PR #1037's pm_surffix on, pm_ktjump
// at its default of 1 and the other pm_* features off. Names and order are the
// engine's, and test/pmove_diff holds every step to the engine's exact bits.
//
// Two expressions are rounded to float where the engine has double, and a brush
// entity is solid only near its bounds, where the engine's position tests know
// no bounds: test/engine_float.patch and engine_cull.patch make the engine do
// the same. Other players are not solid.
//
// Left out, as nothing here reaches it: spectators, flying, dead and locked
// players, ladders and the game's own water; the list of touched entities;
// jump_msec, which every move starts with at 0; airstep and what it alone uses;
// the first loop of PM_NudgePosition, whose result is overwritten; and scaling
// wishvel to the speed limit, as only its direction is used after that.

const float STEPSIZE = 18;
const float MAX_TRIES = 6;
const float MAXGROUNDSPEED = 180;

pstate_t ps;

// what the last step found
float pm_onground, pm_waterlevel, pm_watertype;

static float pm_frametime;
static vector pm_forward, pm_right;
static vector groundnormal; // valid while pm_onground is set

// Half-Life maps clip players with a hull 72 units tall, whatever the box says.
// The server skips brush entities that the box does not touch, so it must be
// as tall; its width and mins alone choose and place the hull. It also skips
// what the entity to ignore owns, and the world owns everything unowned: that
// entity must be the player.
const vector TRACE_MAXS = vec(16, 16, 48);

static void PM_PlayerTrace(vector start, vector end)
{
	tracebox(start, PLAYER_MINS, TRACE_MAXS, end, MOVE_NOMONSTERS, self);

	// tracebox leaves these as the hull trace had them, or a rounding away
	if (trace_allsolid != 0)
		trace_startsolid = 1;
	if (trace_startsolid != 0)
		trace_fraction = 0;
	if (trace_fraction == 1)
		trace_endpos = end;
}

static float PM_TestPlayerPosition(vector pos)
{
	PM_PlayerTrace(pos, pos);
	return trace_startsolid == 0;
}

static float PM_PointContents_AllBSPs(vector p)
{
	tracebox(p, vec(0, 0, 0), vec(0, 0, 0), p, MOVE_NOMONSTERS, self);
	if (trace_startsolid != 0)
		return CONTENT_SOLID;
	return pointcontents(p);
}

static vector VectorNormalize(vector v, float length)
{
	if (length != 0)
		return v * (1.0f / length);
	return v;
}

static vector PM_ClipVelocity(vector in, vector normal, float overbounce)
{
	float backoff = (in * normal) * overbounce;
	return in - normal * backoff;
}

// Returns whether anything was in the way.
static float PM_SlideMove(void)
{
	vector original_velocity = ps.velocity;
	float try_count = 0;

	while (try_count < MAX_TRIES) {
		PM_PlayerTrace(ps.origin, ps.origin + ps.velocity * pm_frametime);
		if (trace_startsolid != 0) {
			ps.velocity = vec(0, 0, 0);
			return 1;
		}
		if (trace_fraction == 1)
			break;
		// the closer the plane, the more of the velocity into it goes
		ps.velocity = PM_ClipVelocity(ps.velocity, trace_plane_normal, 1.0f - trace_fraction * 0.9f);
		ps.velocity = ps.velocity + trace_plane_normal;
		try_count += 1;
	}
	if ((ps.velocity * original_velocity <= 0) || (try_count >= MAX_TRIES))
		ps.velocity = vec(0, 0, 0);
	ps.origin = ps.origin + ps.velocity * pm_frametime;
	if (ps.waterjumptime != 0)
		ps.velocity = original_velocity;
	return try_count > 0;
}

// Slides, and when that is blocked also a step higher; the farther one counts.
static void PM_StepSlideMove(void)
{
	vector original = ps.origin;
	vector originalvel = ps.velocity;

	if (PM_SlideMove() == 0)
		return;

	vector down = ps.origin;
	vector downvel = ps.velocity;

	ps.origin = original;
	ps.velocity = originalvel;

	// move up a stair height
	vector dest = ps.origin;
	dest.z += STEPSIZE;
	PM_PlayerTrace(ps.origin, dest);
	if (trace_startsolid == 0)
		ps.origin = trace_endpos;

	PM_SlideMove();

	// press down the stepheight
	dest = ps.origin;
	dest.z -= STEPSIZE;
	PM_PlayerTrace(ps.origin, dest);
	if ((trace_fraction == 1) || (trace_plane_normal.z > 0.7f)) {
		if (trace_startsolid == 0)
			ps.origin = trace_endpos;
		if (ps.origin.z >= original.z) {
			float downdist = (down.x - original.x) * (down.x - original.x)
				+ (down.y - original.y) * (down.y - original.y);
			float updist = (ps.origin.x - original.x) * (ps.origin.x - original.x)
				+ (ps.origin.y - original.y) * (ps.origin.y - original.y);
			if (downdist < updist) {
				ps.velocity.z = downvel.z;
				return;
			}
		}
	}

	ps.origin = down;
	ps.velocity = downvel;
}

static void PM_Friction(void)
{
	if (ps.waterjumptime != 0)
		return;

	float speed = sqrt(ps.velocity * ps.velocity);
	if (speed < 1) {
		ps.velocity.x = 0;
		ps.velocity.y = 0;
		return;
	}

	float drop;
	if (pm_waterlevel >= 2) {
		drop = speed * WATERFRICTION * pm_waterlevel * pm_frametime;
	} else if (pm_onground != 0) {
		float friction = FRICTION;

		// if the leading edge is over a dropoff, increase friction
		vector start = vec(ps.origin.x + ps.velocity.x / speed * 16.0f,
			ps.origin.y + ps.velocity.y / speed * 16.0f, ps.origin.z + PLAYER_MINS.z);
		vector stop = start;
		stop.z = start.z - 34.0f;
		PM_PlayerTrace(start, stop);
		if (trace_fraction == 1)
			friction *= 2;

		float control = (speed < STOPSPEED) ? STOPSPEED : speed;
		drop = control * friction * pm_frametime;
	} else {
		return;
	}

	float newspeed = speed - drop;
	newspeed = (newspeed > 0) ? newspeed : 0.0f;
	newspeed /= speed;
	ps.velocity = ps.velocity * newspeed;
}

static void PM_Accelerate(vector wishdir, float wishspeed, float accel)
{
	if (ps.waterjumptime != 0)
		return;

	float addspeed = wishspeed - ps.velocity * wishdir;
	if (addspeed <= 0)
		return;
	float accelspeed = accel * pm_frametime * wishspeed;
	if (accelspeed > addspeed)
		accelspeed = addspeed;
	ps.velocity = ps.velocity + wishdir * accelspeed;
}

static void PM_AirAccelerate(vector wishdir, float wishspeed, float accel)
{
	if (ps.waterjumptime != 0)
		return;

	float wishspd = (wishspeed < 30) ? wishspeed : 30.0f;
	float addspeed = wishspd - ps.velocity * wishdir;
	if (addspeed <= 0)
		return;
	float accelspeed = accel * wishspeed * pm_frametime;
	if (accelspeed > addspeed)
		accelspeed = addspeed;
	ps.velocity = ps.velocity + wishdir * accelspeed;
}

static void PM_WaterMove(void)
{
	vector wishvel = pm_forward * input_movevalues.x + pm_right * input_movevalues.y;

	if ((input_movevalues.x == 0) && (input_movevalues.y == 0) && (input_movevalues.z == 0))
		wishvel.z -= 60; // drift towards bottom
	else
		wishvel.z += input_movevalues.z;

	float wishspeed = sqrt(wishvel * wishvel);
	vector wishdir = VectorNormalize(wishvel, wishspeed);
	if (wishspeed > MAXSPEED)
		wishspeed = MAXSPEED;
	wishspeed *= 0.7f;

	PM_Accelerate(wishdir, wishspeed, WATERACCELERATE);
	PM_StepSlideMove();
}

static void PM_AirMove(void)
{
	pm_forward.z = 0;
	pm_right.z = 0;
	pm_forward = VectorNormalize(pm_forward, sqrt(pm_forward * pm_forward));
	pm_right = VectorNormalize(pm_right, sqrt(pm_right * pm_right));

	vector wishvel = pm_forward * input_movevalues.x + pm_right * input_movevalues.y;
	wishvel.z = 0;

	float wishspeed = sqrt(wishvel * wishvel);
	vector wishdir = VectorNormalize(wishvel, wishspeed);
	if (wishspeed > MAXSPEED)
		wishspeed = MAXSPEED;

	if (pm_onground != 0) {
		ps.velocity.z = 0;
		PM_Accelerate(wishdir, wishspeed, ACCELERATE);
		if ((ps.velocity.x == 0) && (ps.velocity.y == 0)) {
			ps.velocity.z = 0;
			return;
		}
		PM_StepSlideMove();
	} else {
		PM_AirAccelerate(wishdir, wishspeed, ACCELERATE);
		ps.velocity.z -= GRAVITY * pm_frametime;
		PM_SlideMove();
	}
}

static void PM_CategorizePosition(void)
{
	// see if standing on something solid
	vector point = ps.origin;
	point.z = ps.origin.z - 1.0f;
	pm_onground = 0;
	float startsolid = 0;
	vector endpos = ps.origin;
	if (ps.velocity.z <= MAXGROUNDSPEED) {
		PM_PlayerTrace(ps.origin, point);
		startsolid = trace_startsolid;
		endpos = trace_endpos;
		if ((trace_fraction != 1) && (trace_plane_normal.z > 0.7f)) {
			groundnormal = trace_plane_normal;
			pm_onground = 1;
			ps.waterjumptime = 0;
		}
	}

	pm_waterlevel = 0;
	pm_watertype = CONTENT_EMPTY;
	point.z = ps.origin.z + PLAYER_MINS.z + 1.0f;
	float cont = pointcontents(point);
	if (cont <= CONTENT_WATER) {
		pm_watertype = cont;
		pm_waterlevel = 1;
		point.z = ps.origin.z + (PLAYER_MINS.z + PLAYER_MAXS.z) * 0.5f;
		if (pointcontents(point) <= CONTENT_WATER) {
			pm_waterlevel = 2;
			point.z = ps.origin.z + (PLAYER_MINS.z + 24.0f + 22.0f);
			if (pointcontents(point) <= CONTENT_WATER)
				pm_waterlevel = 3;
		}
	}

	// snap to ground so that we can't jump higher than we're supposed to
	if ((pm_onground != 0) && (pm_waterlevel < 2) && (startsolid == 0))
		ps.origin = endpos;
}

static void PM_CheckJump(void)
{
	if (!bit(input_buttons, BUTTON_JUMP)) {
		ps.jump_held = 0;
		return;
	}
	if (ps.waterjumptime != 0)
		return;

	if (pm_waterlevel >= 2) {
		// swimming, not jumping
		pm_onground = 0;
		if (pm_watertype == CONTENT_WATER)
			ps.velocity.z = 100;
		else if (pm_watertype == CONTENT_SLIME)
			ps.velocity.z = 80;
		else
			ps.velocity.z = 50;
		return;
	}

	if (pm_onground == 0)
		return;
	if (ps.jump_held != 0)
		return; // don't pogo stick

	// check for jump bug: clip a velocity that points into the ground
	if ((ps.velocity.z < 0) && (ps.velocity * groundnormal <= -0.1f))
		ps.velocity = PM_ClipVelocity(ps.velocity, groundnormal, 1);

	pm_onground = 0;
	ps.velocity.z += 270;
	if (ps.velocity.z < 270)
		ps.velocity.z = 270;
	ps.jump_held = 1;
}

static void PM_CheckWaterJump(void)
{
	if (ps.waterjumptime != 0)
		return;

	// don't hop out if we just jumped in
	if (ps.velocity.z < -180)
		return;

	// see if near an edge
	vector flatforward = vec(pm_forward.x, pm_forward.y, 0);
	flatforward = VectorNormalize(flatforward, sqrt(flatforward * flatforward));
	vector spot = ps.origin + flatforward * 24.0f;
	spot.z += 8.0f + 24.0f + PLAYER_MINS.z;
	if (PM_PointContents_AllBSPs(spot) != CONTENT_SOLID)
		return;
	spot.z += 24;
	if (PM_PointContents_AllBSPs(spot) != CONTENT_EMPTY)
		return;

	// jump out of water
	ps.velocity = flatforward * 50.0f;
	ps.velocity.z = 310;
	ps.waterjumptime = 2; // safety net
	ps.jump_held = 1;
}

// 0, -1, 1 for 0, 1, 2
static float PM_NudgeSign(float i)
{
	return (i == 2) ? 1.0f : 0.0f - i;
}

// If the player is stuck, tries nearby positions.
static void PM_NudgePosition(void)
{
	vector base = ps.origin;

	for (float z = 0; z <= 2; z += 1) {
		for (float y = 0; y <= 2; y += 1) {
			for (float x = 0; x <= 2; x += 1) {
				ps.origin = base + vec(PM_NudgeSign(x), PM_NudgeSign(y), PM_NudgeSign(z)) * 0.125f;
				if (PM_TestPlayerPosition(ps.origin) != 0)
					return;
			}
		}
	}

	// some maps spawn the player several units into the ground
	ps.origin = base;
	for (float up = 1; up <= 18; up += 1) {
		ps.origin.z = base.z + up;
		if (PM_TestPlayerPosition(ps.origin) != 0)
			return;
	}

	ps.origin = base;
}

// The engine's PM_PlayerMoveMsec, and what SV_EntityToPmove does before it.
void PM_Step(float seconds)
{
	if ((ps.velocity.z == -270) && bit(input_buttons, BUTTON_JUMP))
		ps.jump_held = 1;

	pm_frametime = seconds;
	makevectors(input_angles);
	pm_forward = v_forward;
	pm_right = v_right;

	PM_NudgePosition();
	PM_CategorizePosition();

	if (pm_waterlevel == 2)
		PM_CheckWaterJump();

	if (ps.velocity.z < 0)
		ps.waterjumptime = 0;
	if (ps.waterjumptime != 0) {
		ps.waterjumptime -= pm_frametime;
		if (ps.waterjumptime < 0)
			ps.waterjumptime = 0;
	}

	PM_CheckJump();
	PM_Friction();
	if (pm_waterlevel >= 2)
		PM_WaterMove();
	else
		PM_AirMove();

	// for the final spot
	PM_CategorizePosition();

	// so that falling damage and the landing sound come once
	if ((pm_onground != 0) && (ps.velocity.z < -300) && (ps.velocity * groundnormal <= -0.1f))
		ps.velocity = PM_ClipVelocity(ps.velocity, groundnormal, 1);
}

// One command. The engine halves a long one until no part is over 50 ms.
void PM_Move(void)
{
	float ms = rint(input_timelength * 1000.0f);
	float steps = 1;

	while (ms > 50) {
		ms = floor(ms / 2.0f);
		steps *= 2;
	}
	for (float i = 0; i < steps; i += 1)
		PM_Step(ms / 1000.0f);
}
