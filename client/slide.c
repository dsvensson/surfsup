// The sound of sliding on a ramp: it sings, higher and louder the faster.
//
// The engine cannot change a sound that plays. This one is therefore made of
// short grains, each of the pitch and volume that are right when it starts, which
// fade in and out over each other. What still sounds when the player leaves the
// ramp is the end of it.

var float autocvar_cl_surf_sound = 1;

// as sound/slide.cpp makes them
const float GRAIN_PERIOD = 0.12; // half of a grain's length
const float NOTES = 11;
const float TAKES = 3; // of each note, as one repeated would throb

const float SLIDE_SLOW = 150; // the speeds of the first note and the last
const float SLIDE_FAST = 3500;
const float SLIDE_VOLUME = 0.8; // at the last

static entity slide; // for channels of its own
static float slide_next, slide_note, slide_grain, slide_take;

static string Slide_Sample(float note, float take)
{
	return sprintf("surf/slide%02d%c.wav", note, 'a' + take);
}

void Slide_Init(void)
{
	slide = spawn();
	for (float note = 0; note < NOTES; note += 1) {
		for (float take = 0; take < TAKES; take += 1)
			precache_sound(Slide_Sample(note, take));
	}
}

// What PM_CategorizePosition finds below the player, and does not take for ground.
static float Slide_Touching(void)
{
	Trace(ps.origin, PLAYER_MINS, TRACE_MAXS, ps.origin - '0 0 1');
	return (trace_startsolid == 0) && (trace_fraction < 1) && (trace_plane_normal.z <= 0.7);
}

static void Slide_Grain(void)
{
	float speed = vlen(ps.velocity);
	float note = (NOTES - 1) * log(max(speed, SLIDE_SLOW) / SLIDE_SLOW) / log(SLIDE_FAST / SLIDE_SLOW);
	if (fabs(note - slide_note) > 0.75) // more than half, or it would trill between two
		slide_note = rint(min(note, NOTES - 1));
	slide_take = (slide_take + 1 + floor(random() * (TAKES - 1))) % TAKES; // another one
	float volume = SLIDE_VOLUME * sqrt(min(speed / SLIDE_FAST, 1));

	// The mixer starts a sound up to 12 ms late, so with two channels the end of a
	// grain would be cut off.
	slide_grain = (slide_grain + 1) % 3;
	sound(slide, 1 + slide_grain, Slide_Sample(slide_note, slide_take), volume * autocvar_cl_surf_sound, ATTN_NONE);

	debug_grains += 1;
	debug_note = slide_note;
	debug_volume = volume;
}

// Of the state that Predict_View has left.
void Slide_Frame(void)
{
	if (pm_onground != 0) {
		debug_ground += 1;
		return;
	}
	if (!Slide_Touching()) {
		debug_air += 1;
		return;
	}
	debug_ramp += 1;
	if (time < slide_next)
		return;
	if (time > slide_next + GRAIN_PERIOD / 2)
		slide_next = time; // the last grain was not just now
	slide_next += GRAIN_PERIOD;
	Slide_Grain();
}
