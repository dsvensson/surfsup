// The client's part of the whole command, on triggers that the test puts here.
float num_triggers;
float trigger_kind[8], trigger_f[8];
vector trigger_mins[8], trigger_maxs[8], trigger_v[8], trigger_a[8];

// The test's tracebox is the server's.
void Trace(vector start, vector mins, vector maxs, vector end)
{
	tracebox(start, mins, maxs, end, MOVE_NOMONSTERS, self);
}

float Touch_Brush(entity trigger, vector origin)
{
	return TRUE; // they are boxes
}

void Touch_Triggers(void)
{
	for (float i = 0; i < num_triggers; i += 1) {
		float kind = trigger_kind[i];
		vector mins = trigger_mins[i];
		vector maxs = trigger_maxs[i];
		vector v = trigger_v[i];
		vector a = trigger_a[i];
		float f = trigger_f[i];
		Touch(world, kind, mins, maxs, v, a, f);
	}
}

// fteqcc makes no .dat without an entry point it knows.
void CSQC_Input_Frame(void)
{
	Game_Command();
}
