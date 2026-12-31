// Where the player is now, which the server will only say a round trip later:
// its last state and the player's own commands since.
//
// base is that state, head the one after the last command that is built and
// final. As both sides compute the same, a state from the server is what was
// predicted for its command, and all there is to do is a step for each new
// command and one for the time since. Only when they differ, because commands
// were lost or something else moved the player, are the commands since run
// again from the server's state.

static pstate_t base, head;
static float base_known;
static float base_frame, head_frame;
static float base_breaks, base_records;

// What was predicted for the last commands, as many as the engine keeps, by the
// command's number modulo FRAMES. The states are in entities because fteqcc
// indexes an array by code, some 80 KB of it for these.
const float FRAMES = 64;
static entity kept[FRAMES];
.float frame;
.pstate_t state;

// for the HUD, the times of the run in ms
float view_run_time; // at the moment of the view
float run_split;     // at the last checkpoint
float run_split_at;  // when that was, in seconds
float run_finished;  // of the run that the server has as finished, else 0

static float acted_frame; // up to this command events are done with
static float faced;       // the view was turned in this frame...
static vector face_angles;

// A correction is not shown at once: the view starts from where it was, off by
// glide, and is where it should be GLIDE_SECONDS later.
static vector glide;
static float glide_left;
const float GLIDE_SECONDS = 0.1;

// A player at 3500 units a second whose packet with three commands is lost is
// off by 137, and may lose the next one too. More than this is another place.
const float GLIDE_MOST = 300;

void Predict_Init(void)
{
	for (float i = 0; i < FRAMES; i += 1)
		kept[i] = spawn();
}

static void Predict_Keep(void)
{
	entity e = kept[head_frame % FRAMES];
	e.frame = head_frame;
	e.state = head;
}

static vector Predict_Glide(void)
{
	float left = glide_left / GLIDE_SECONDS;
	return glide * (left * left * (3 - 2 * left)); // sets off and arrives gently
}

// Acts on what the last Game_Command did, but for a command that is run again.
static void Predict_Events(void)
{
	if (head_frame <= acted_frame)
		return;
	acted_frame = head_frame;
	if (bit(events, EVENT_FACE)) {
		faced = TRUE;
		face_angles = event_angles;
		glide_left = 0;
		setproperty(VF_CL_VIEWANGLES, event_angles);
		Debug_Faced(head_frame);
	}
	if (bit(events, EVENT_SPLIT)) {
		run_split = event_time;
		run_split_at = time;
	}
}

// Brings head to the last final command.
static void Predict_Commands(void)
{
	while (head_frame + 1 < clientcommandframe) {
		if (!Input_Get(head_frame + 1))
			return; // paused, or too long ago
		ps = head;
		Game_Command();
		debug_steps += 1;
		head = ps;
		head_frame += 1;
		Predict_Keep();
		Predict_Events();
	}
}

// Whether the state in the wire_* globals is what was predicted.
static float Predict_Confirmed(void)
{
	entity e = kept[wire_frame % FRAMES];
	return (e.frame == wire_frame) && Debug_SameState(e.state);
}

static void Predict_Restart(void)
{
	head = base;
	head_frame = base_frame;
	Predict_Keep();
}

// A state has arrived, in the wire_* globals.
void Predict_State(void)
{
	if (bit(wire_player, WIRE_WORLD))
		base_records = wire_records;
	if (base_known && (wire_frame == base_frame) && (wire_breaks == base_breaks))
		return; // sent again

	float ready = base_known && World_Known(base_records);
	float moved = wire_breaks != base_breaks; // by the server, to somewhere else
	if (ready)
		Predict_Commands();
	if (!ready || moved)
		acted_frame = wire_frame; // from there the commands since do other things than before
	float confirmed = ready && !moved && Predict_Confirmed();

	base = wire_state;
	base_frame = wire_frame;
	base_breaks = wire_breaks;
	base_known = TRUE;
	run_finished = (base.run_state == RUN_FINISHED) ? base.run_time : 0;
	if (confirmed) {
		debug_confirmed += 1;
		return;
	}

	vector origin = head.origin;
	float frame = head_frame;
	Predict_Restart();
	if (!ready) {
		debug_unknown += 1;
		return;
	}
	Predict_Commands();
	vector error = origin - head.origin;
	Debug_Resync(moved, vlen(error));
	if (moved || (head_frame != frame) || (vlen(error) > GLIDE_MOST)) {
		glide_left = 0;
		return;
	}
	glide = Predict_Glide() + error;
	glide_left = GLIDE_SECONDS;
}

// Puts in player the player at this moment. Returns whether that is known: it
// is not for a spectator, in a demo and until the world has arrived.
float Predict_View(entity player)
{
	if ((clientcommandframe == 0) || !base_known || !World_Known(base_records))
		return FALSE;
	if (getplayerkeyfloat(player_localnum, "*spectator") != 0) {
		base_known = FALSE; // and starts anew on joining
		return FALSE;
	}

	Predict_Commands();

	// The command being built is as long as what has passed since the last, to
	// less than a millisecond. What it touches waits until it is final.
	ps = head;
	view_run_time = ps.run_time;
	if (Input_Get(clientcommandframe)) {
		PM_Step(input_timelength);
		if (ps.run_state == RUN_RUNNING)
			view_run_time = rint(ps.run_time + input_timelength * 1000);
	}
	debug_steps += 1;

	glide_left = max(glide_left - frametime, 0);
	player.origin = ps.origin + Predict_Glide();
	player.velocity = ps.velocity;
	player.flags = (pm_onground != 0) ? FL_ONGROUND : 0;
	return TRUE;
}

// Turns the view of this frame, which the engine has taken from before the event.
void Predict_Face(void)
{
	if (faced)
		setproperty(VF_ANGLES, face_angles);
	faced = FALSE;
}
