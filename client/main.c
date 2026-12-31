// What the engine calls.

float Wire(float f)
{
	return readfloat();
}

float Wire_Byte(float f)
{
	return readbyte();
}

void CSQC_Ent_Update(float isnew)
{
	Wire_Message();
	if (wire_record.kind == RECORD_PLAYER)
		Check_Player();
	else
		World_Record(isnew);
}

// Before each command is sent. That it exists has the engine round the angles
// it records as it does those it sends.
void CSQC_Input_Frame(void)
{
	Check_Report();
}
