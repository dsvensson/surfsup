// What the engine calls.

// not in fteextensions.qc
void(entity e, float flags) V_CalcRefdef = #640;
const float MASK_STDVIEWMODEL = 2;

static entity player; // where the engine puts the view

float Wire(float f)
{
	return readfloat();
}

float Wire_Byte(float f)
{
	return readbyte();
}

void CSQC_Init(float apilevel, string enginename, float engineversion)
{
	player = spawn();
	Predict_Init();
	Slide_Init();
}

void CSQC_Ent_Update(float isnew)
{
	Wire_Message();
	if (wire_record.kind == RECORD_PLAYER)
		Predict_State();
	else
		World_Record(isnew);
}

// Before each command is sent. That it exists has the engine round the angles
// it records as it does those it sends.
void CSQC_Input_Frame(void)
{
	Input_Limits();
}

// All is the engine's own but where the player is, and the HUD.
void CSQC_UpdateView(float width, float height, float notmenu)
{
	clearscene();
	float predicted = Predict_View(player);
	if (predicted) {
		V_CalcRefdef(player, 0);
		Predict_Face();
		Slide_Frame();
	}
	setproperty(VF_DRAWENGINESBAR, !predicted);
	setproperty(VF_DRAWCROSSHAIR, 1);
	addentities(MASK_ENGINE | MASK_STDVIEWMODEL);
	renderscene();
	if (predicted && notmenu)
		Hud_Draw(width, height);
	Debug_Frame();
}
