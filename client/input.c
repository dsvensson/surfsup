// The player's commands, as the server runs them.

// The angle as the server reads it from the 16 bits that are sent.
static float Input_Angle(float degrees)
{
	return (degrees >= 180) ? degrees - 360 : degrees;
}

static float pitch_min, pitch_max;

// Before each command is built, to read the serverinfo once for each only.
void Input_Limits(void)
{
	pitch_min = serverkeyfloat("minpitch", -70);
	pitch_max = serverkeyfloat("maxpitch", 80);
}

// Puts a command in the input_* globals. Returns whether it was to be had: the
// engine keeps the last 64.
float Input_Get(float frame)
{
	if (getinputstate(frame) == 0)
		return FALSE;

	// the engine keeps them from 0 to 360, rounded as they are sent since there is a CSQC_Input_Frame
	input_angles.x = Input_Angle(input_angles.x);
	input_angles.y = Input_Angle(input_angles.y);
	input_angles.z = Input_Angle(input_angles.z);

	// the limits of the view, but rounding for sending can get past them
	input_angles.x = bound(pitch_min, input_angles.x, pitch_max);
	return TRUE;
}
