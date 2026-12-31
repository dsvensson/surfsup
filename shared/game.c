// What a command does to the player: the move, and after each of its steps the
// triggers touched, health and the clock of the run. The server runs this, and
// so does a client that predicts.
//
// Whoever runs it sets spawn_origin and spawn_angles, ps and the input_*
// globals, and provides Trace, Touch_Triggers and Touch_Brush.

// the player's spawn point
vector spawn_origin, spawn_angles;

// What the command did that is not in ps: bits of EVENT_*.
float events;
vector event_angles; // EVENT_FACE: turn the player to these
float event_time;    // EVENT_SPLIT and EVENT_FINISH: the clock then, in ms

static float step_seconds;
static vector touch_origin, touch_mins, touch_maxs; // the player as the step's move left it
static float touched_start;
static float touched_zone; // the zone that is next in the run, or TRIGGER_NONE

// Calls Touch for each trigger, in the order of the server's entities.
void Touch_Triggers(void);

// Whether the box of a player at origin reaches into the trigger's brush, by
// the clip hull that would stop it if the brush were solid. True if there is no
// brush, and false for a player who is stuck in the world: the server's trace
// does not get past that.
float Touch_Brush(entity trigger, vector origin);

static void Event(float event)
{
	if (!bit(events, event))
		events += event;
}

static void Face(vector angles)
{
	Event(EVENT_FACE);
	event_angles = angles;
}

void Respawn(void)
{
	ps.origin = spawn_origin;
	ps.velocity = vec(0, 0, 0);
	ps.jump_held = 0;
	ps.waterjumptime = 0;
	ps.health = 100;
	ps.run_state = RUN_IDLE;
	ps.run_time = 0;
	ps.run_next = 0;
	pm_onground = 0;
	Face(spawn_angles);
}

// mins and maxs are the trigger's absmin and absmax, which the server has
// widened from its box. Returns whether the player touches it.
//
// QuakeWorld goes by the box alone. Half-Life asks for the brush too, and its
// maps rely on that: the box of a slanted one is mostly the open air above it.
float Touch(entity trigger, float kind, vector mins, vector maxs, vector v, vector a, float f)
{
	if ((touch_mins.x > maxs.x) || (touch_mins.y > maxs.y) || (touch_mins.z > maxs.z))
		return 0;
	if ((touch_maxs.x < mins.x) || (touch_maxs.y < mins.y) || (touch_maxs.z < mins.z))
		return 0;
	if (Touch_Brush(trigger, touch_origin) == 0)
		return 0;

	if (kind == TRIGGER_PUSH) {
		ps.velocity = v;
	} else if (kind == TRIGGER_TELEPORT) {
		ps.origin = v;
		ps.velocity = vec(0, 0, 0);
		ps.waterjumptime = 0;
		pm_onground = 0;
		Face(a);
	} else if (kind == TRIGGER_HURT) {
		ps.health -= f * step_seconds;
	} else if (kind == TRIGGER_START) {
		touched_start = 1;
	} else if ((kind == TRIGGER_CHECKPOINT) || (kind == TRIGGER_FINISH)) {
		if (f == ps.run_next)
			touched_zone = kind;
	}
	return 1;
}

// The step in which the player leaves the start is the first that counts.
static void Run_Clock(float ms)
{
	if (touched_start != 0) {
		ps.run_state = RUN_ARMED;
		ps.run_time = 0;
		ps.run_next = 1;
		return;
	}
	if (ps.run_state == RUN_ARMED)
		ps.run_state = RUN_RUNNING;
	if (ps.run_state != RUN_RUNNING)
		return;

	ps.run_time += ms;
	if (touched_zone == TRIGGER_CHECKPOINT) {
		ps.run_next += 1;
		Event(EVENT_SPLIT);
		event_time = ps.run_time;
	} else if (touched_zone == TRIGGER_FINISH) {
		ps.run_state = RUN_FINISHED;
		Event(EVENT_FINISH);
		event_time = ps.run_time;
	}
}

static void Game_Step(float ms)
{
	step_seconds = ms / 1000.0f;
	PM_Step(step_seconds);

	// as SV_LinkEdict widens it
	touch_origin = ps.origin;
	touch_mins = touch_origin + PLAYER_MINS - vec(1, 1, 1);
	touch_maxs = touch_origin + PLAYER_MAXS + vec(1, 1, 1);
	touched_start = 0;
	touched_zone = TRIGGER_NONE;
	Touch_Triggers();

	if (ps.health <= 0)
		Respawn();
	else
		Run_Clock(ms);
}

// One command. The engine halves a long one until no part is over 50 ms.
void Game_Command(void)
{
	float ms = rint(input_timelength * 1000.0f);
	float steps = 1;

	while (ms > 50) {
		ms = floor(ms / 2.0f);
		steps *= 2;
	}
	events = 0;
	event_angles = vec(0, 0, 0);
	event_time = 0;
	for (float i = 0; i < steps; i += 1)
		Game_Step(ms);
}
