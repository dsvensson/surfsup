// How fast the player is, and the clock of the run, at the moment that the view
// is of: they are as right at any ping as the view is.

// Lengths are for a screen 480 units high, with the crosshair at 240. The
// engine's status bar has a size of its own, and gets up to 384 on a small screen.
const float SPEED_TOP = 284;
const float SPEED_SIZE = 40;
const float BAR_TOP = 330;
const float BAR_WIDTH = 200;
const float BAR_HEIGHT = 4;
const float CLOCK_TOP = 344;
const float CLOCK_SIZE = 20;
const float NOTE_TOP = 372;
const float NOTE_SIZE = 12;

const float BAR_SPEED = 3500;      // fills the bar
const float SPEED_INTERVAL = 0.05; // digits that change with every frame cannot be read
const float PEAK_SECONDS = 3;
const float SPLIT_SECONDS = 2.5;

const vector WHITE = '1 1 1';
const vector GREY = '0.65 0.65 0.65';
const vector AMBER = '1 0.8 0.3';
const vector GREEN = '0.4 1 0.4';
const vector RED = '1 0.5 0.4';

static float hud_unit, hud_center;

static float speed_shown, speed_next;
static float peak, peak_until;

// Times are in ms, and 0 when there is none.
static float best;     // of the runs before the last
static float finished; // the last, while the server has it as finished

static void Hud_Rect(float left, float top, float width, float height, vector color, float alpha)
{
	drawfill([hud_center + left * hud_unit, top * hud_unit, 0], [width * hud_unit, height * hud_unit, 0], color, alpha);
}

// Each character has a cell of its own, so that no digit pushes the others
// about in a proportional font, and a shadow, as some maps are as light as it.
static void Hud_Text(string text, float top, float size, vector color)
{
	float length = strlen(text);
	size *= hud_unit;
	vector cell = [size, size, 0];
	vector pos = [hud_center - length * size / 2, top * hud_unit, 0];
	for (float i = 0; i < length; i += 1) {
		float c = str2chr(text, i);
		drawcharacter(pos + cell / 12, c, cell, '0 0 0', 0.7);
		drawcharacter(pos, c, cell, color, 1);
		pos.x += size;
	}
}

static string Hud_Time(float ms)
{
	float seconds = floor(ms / 1000);
	return sprintf("%d:%02d.%03d", floor(seconds / 60), seconds % 60, ms % 1000);
}

static void Hud_Speed(float speed)
{
	// A speed between two whole numbers would flicker, if the one shown did not
	// stay until it is wrong by one.
	if ((time >= speed_next) && (fabs(speed - speed_shown) >= 1)) {
		speed_shown = rint(speed);
		speed_next = time + SPEED_INTERVAL;
	}

	if (speed >= peak) {
		peak = speed;
		peak_until = time + PEAK_SECONDS;
	} else if (time > peak_until) {
		peak = max(speed, peak - BAR_SPEED * frametime);
	}

	float left = -BAR_WIDTH / 2;
	Hud_Text(ftos(speed_shown), SPEED_TOP, SPEED_SIZE, WHITE);
	Hud_Rect(left - 1, BAR_TOP - 1, BAR_WIDTH + 2, BAR_HEIGHT + 2, '0 0 0', 0.5);
	Hud_Rect(left, BAR_TOP, BAR_WIDTH * min(speed / BAR_SPEED, 1), BAR_HEIGHT, AMBER, 1);
	Hud_Rect(left + BAR_WIDTH * min(peak / BAR_SPEED, 1) - 1, BAR_TOP - 2, 2, BAR_HEIGHT + 4, WHITE, 1);
}

static void Hud_Clock(void)
{
	// The clock is the predicted one. What is kept of a run is the server's, a
	// round trip later: a predicted finish may yet be corrected.
	if (run_finished != 0) {
		finished = run_finished;
	} else if (finished != 0) {
		best = (best == 0) ? finished : min(best, finished);
		finished = 0;
	}

	vector color = GREY;
	if (ps.run_state == RUN_ARMED)
		color = AMBER;
	else if (ps.run_state == RUN_RUNNING)
		color = WHITE;
	else if (ps.run_state == RUN_FINISHED)
		color = GREEN;
	Hud_Text(Hud_Time(view_run_time), CLOCK_TOP, CLOCK_SIZE, color);

	if ((ps.run_state == RUN_RUNNING) && (ps.run_next > 1) && (time < run_split_at + SPLIT_SECONDS)) {
		Hud_Text(strcat("split ", Hud_Time(run_split)), NOTE_TOP, NOTE_SIZE, AMBER);
	} else if ((finished != 0) && (best != 0)) {
		float slower = finished > best;
		string sign = slower ? "+" : "-";
		Hud_Text(strcat(sign, Hud_Time(fabs(finished - best))), NOTE_TOP, NOTE_SIZE, slower ? RED : GREEN);
	} else if (best != 0) {
		Hud_Text(strcat("best ", Hud_Time(best)), NOTE_TOP, NOTE_SIZE, GREY);
	}
}

// Of the state that Predict_View has left. The size is the one 2D drawing uses,
// not that in pixels.
void Hud_Draw(float width, float height)
{
	hud_unit = height / 480;
	hud_center = width / 2;
	Hud_Speed(vlen([ps.velocity.x, ps.velocity.y, 0]));
	Hud_Clock();
}
