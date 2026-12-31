// How fast the player is, and the clock of the run, at the moment that the view
// is of: they are as right at any ping as the view is.
//
// All of it is rectangles on whole pixels, digits too, as in the display of a
// stopwatch: the engine's characters are 8 by 8 pixels and blur when enlarged.

// Lengths are for a screen 480 units high, with the crosshair at 240.
const float SPEED_TOP = 286;
const float SPEED_SIZE = 32;
const float BAR_TOP = 329;
const float BAR_HEIGHT = 2.7;
const float CLOCK_TOP = 342;
const float CLOCK_SIZE = 16;
const float NOTE_TOP = 366;
const float BEST_SIZE = 12;

const float BAR_SPEED = 3500;      // fills the bar
const float SPEED_INTERVAL = 0.05; // digits that change with every frame cannot be read
const float PEAK_SECONDS = 3;
const float SPLIT_SECONDS = 2.5;

const vector WHITE = '1 1 1';
const vector GREY = '0.65 0.65 0.65';
const vector AMBER = '1 0.8 0.3';
const vector GREEN = '0.4 1 0.4';
const vector RED = '1 0.5 0.4';

// The segments of each digit, by these bits:
//
//      1
//   32   2
//     64
//   16   4
//      8
const float SEGMENTS[10] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};

static vector hud_pixel; // its size in the units of 2D drawing
static float hud_unit;   // in pixels, as is all below

// the digits being drawn: their size, how thick a segment is and the space between
// two digits; and whether it is what lies below them that is drawn
static float digit_width, digit_height, digit_line, digit_space, digit_below;
static vector digit_color;

static float speed_shown, speed_next;
static float peak, peak_until;

// Times are in ms, and 0 when there is none.
static float best;     // of the runs before the last
static float finished; // the last, while the server has it as finished

static float Hud_Pixels(float units)
{
	return max(rint(units * hud_unit), 1);
}

static void Hud_Rect(float left, float top, float width, float height, vector color, float alpha)
{
	drawfill([left * hud_pixel.x, top * hud_pixel.y, 0], [width * hud_pixel.x, height * hud_pixel.y, 0], color, alpha);
}

// A segment, or a dot. Below the digits goes a dark edge, as some maps are as
// light as they are, and a trace of the segments that are not lit.
static void Hud_Segment(float lit, float left, float top, float width, float height)
{
	if (digit_below) {
		float edge = ceil(digit_line / 4);
		Hud_Rect(left - edge, top - edge, width + 2 * edge, height + 2 * edge, '0 0 0', lit ? 0.6 : 0.2);
		return;
	}
	if (!lit)
		return;
	// the ends are pointed: each rectangle is thinner and longer than the last
	float point = floor((digit_line - 1) / 2);
	float step = max(ceil(point / 4), 1); // for at most five
	for (float i = 0; i <= point; i += step) {
		if (width > height)
			Hud_Rect(left + point - i, top + i, width - 2 * (point - i), height - 2 * i, digit_color, 1);
		else
			Hud_Rect(left + i, top + point - i, width - 2 * i, height - 2 * (point - i), digit_color, 1);
	}
}

static void Hud_Digit(float segments, float left, float top)
{
	// each goes from corner to corner, but for a gap
	float right = left + digit_width - digit_line;
	float half = (digit_height - digit_line) / 2;
	float gap = floor(digit_line / 2) + 1;
	float across = digit_width - 2 * gap;
	float down = half + digit_line - 2 * gap;

	Hud_Segment(bit(segments, 1), left + gap, top, across, digit_line);
	Hud_Segment(bit(segments, 2), right, top + gap, digit_line, down);
	Hud_Segment(bit(segments, 4), right, top + half + gap, digit_line, down);
	Hud_Segment(bit(segments, 8), left + gap, top + 2 * half, across, digit_line);
	Hud_Segment(bit(segments, 16), left, top + half + gap, digit_line, down);
	Hud_Segment(bit(segments, 32), left, top + gap, digit_line, down);
	Hud_Segment(bit(segments, 64), left + gap, top + half, across, digit_line);
}

// Of digits and " :.+-". It ends at right, and every digit is as wide, so that
// none moves when another changes.
static void Hud_Text(string text, float right, float top, vector color)
{
	digit_color = color;
	float half = (digit_height - digit_line) / 2;
	float quarter = rint(half / 2);
	float arm = (digit_width - digit_line) / 2;
	for (digit_below = 1; digit_below >= 0; digit_below -= 1) {
		float left = right + digit_space;
		for (float i = strlen(text) - 1; i >= 0; i -= 1) {
			float c = str2chr(text, i);
			left -= digit_space + (((c == '.') || (c == ':')) ? digit_line : digit_width);
			if (c == '.') {
				Hud_Segment(TRUE, left, top + 2 * half, digit_line, digit_line);
			} else if (c == ':') {
				Hud_Segment(TRUE, left, top + quarter, digit_line, digit_line);
				Hud_Segment(TRUE, left, top + 2 * half - quarter, digit_line, digit_line);
			} else if ((c == '+') || (c == '-')) {
				Hud_Segment(TRUE, left, top + half, digit_width, digit_line);
				if (c == '+')
					Hud_Segment(TRUE, left + arm, top + half - arm, digit_line, digit_width);
			} else {
				Hud_Digit((c == ' ') ? 0 : SEGMENTS[c - '0'], left, top);
			}
		}
	}
}

// All sizes are such that the middle of a digit is on whole pixels too.
static void Hud_Size(float size)
{
	digit_line = Hud_Pixels(size * 0.11);
	digit_height = digit_line + 2 * Hud_Pixels(size * 0.445);
	digit_width = digit_line + 2 * Hud_Pixels(size * 0.225);
	digit_space = ceil(digit_line * 1.5);
}

static string Hud_Time(float ms)
{
	float seconds = floor(ms / 1000);
	return sprintf("%d:%02d.%03d", floor(seconds / 60), seconds % 60, ms % 1000);
}

static void Hud_Speed(float center, float speed)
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

	// four digits are in the middle, and as wide as the bar
	Hud_Size(SPEED_SIZE);
	float width = 4 * digit_width + 3 * digit_space;
	float left = center - floor(width / 2);
	Hud_Text(sprintf("%4d", speed_shown), left + width, Hud_Pixels(SPEED_TOP), WHITE);

	float top = Hud_Pixels(BAR_TOP);
	float height = Hud_Pixels(BAR_HEIGHT);
	float mark = Hud_Pixels(1.5);
	Hud_Rect(left - 1, top - 1, width + 2, height + 2, '0 0 0', 0.55);
	Hud_Rect(left, top, rint(width * min(speed / BAR_SPEED, 1)), height, AMBER, 1);
	Hud_Rect(left + rint((width - mark) * min(peak / BAR_SPEED, 1)), top - mark, mark, height + 2 * mark, WHITE, 1);
}

static void Hud_Clock(float center)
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

	// 0:00.000 is in the middle
	Hud_Size(CLOCK_SIZE);
	float width = 6 * digit_width + 2 * digit_line + 7 * digit_space;
	float right = center + ceil(width / 2);
	Hud_Text(Hud_Time(view_run_time), right, Hud_Pixels(CLOCK_TOP), color);

	// What this run has to compare with the clock is below it, digit by digit,
	// and the best of the others is smaller.
	float top = Hud_Pixels(NOTE_TOP);
	if ((ps.run_state == RUN_RUNNING) && (ps.run_next > 1) && (time < run_split_at + SPLIT_SECONDS)) {
		Hud_Text(Hud_Time(run_split), right, top, AMBER);
	} else if ((finished != 0) && (best != 0)) {
		float slower = finished > best;
		string sign = slower ? "+" : "-";
		Hud_Text(strcat(sign, Hud_Time(fabs(finished - best))), right, top, slower ? RED : GREEN);
	} else if (best != 0) {
		Hud_Size(BEST_SIZE);
		Hud_Text(Hud_Time(best), right, top, GREY);
	}
}

// Of the state that Predict_View has left. The size is the one 2D drawing uses,
// not that in pixels.
void Hud_Draw(float width, float height)
{
	vector pixels = getproperty(VF_SCREENPSIZE);
	hud_pixel = [width / pixels.x, height / pixels.y, 0];
	hud_unit = pixels.y / 480;
	float center = floor(pixels.x / 2);
	Hud_Speed(center, vlen([ps.velocity.x, ps.velocity.y, 0]));
	Hud_Clock(center);
}
