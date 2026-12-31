// The player's commands, as the server runs them.

// The angle as the server reads it from the 16 bits that are sent.
static float Input_Angle(float degrees)
{
	return (degrees >= 180) ? degrees - 360 : degrees;
}

static float Input_PitchLimit(string key, float unset)
{
	string value = serverkey(key);
	return (value != "") ? stof(value) : unset;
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
	input_angles.x = bound(Input_PitchLimit("minpitch", -70), input_angles.x, Input_PitchLimit("maxpitch", 80));
	return TRUE;
}
