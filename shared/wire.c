// What the server sends to a client that runs the csprogs, as CSQC entities:
// the player's own state after each command, and once each thing that the
// client needs to know of the world to move the player as the server does.
//
// One text for both sides, so that they cannot disagree. The server puts the
// values in the wire_* globals and its Wire sends the one it is given; the
// client's returns the one that has arrived.

float Wire(float f); // every bit of it
float Wire_Byte(float f);

record_t wire_record; // of kind RECORD_PLAYER, only its kind counts

float wire_player;    // WIRE_*, what is sent of the player besides the state
float wire_frame;     // the last command applied, by the number the client gave it
float wire_breaks;    // counts how often the server put the player elsewhere, modulo 256
pstate_t wire_state;
float wire_records;   // how many records make up the world

static vector Wire_Vector(vector v)
{
	v.x = Wire(v.x);
	v.y = Wire(v.y);
	v.z = Wire(v.z);
	return v;
}

static void Wire_Player(void)
{
	wire_player = Wire_Byte(wire_player);
	wire_frame = Wire(wire_frame);
	wire_breaks = Wire_Byte(wire_breaks);
	wire_state.origin = Wire_Vector(wire_state.origin);
	wire_state.velocity = Wire_Vector(wire_state.velocity);
	wire_state.jump_held = Wire(wire_state.jump_held);
	wire_state.waterjumptime = Wire(wire_state.waterjumptime);
	wire_state.health = Wire(wire_state.health);
	wire_state.run_state = Wire(wire_state.run_state);
	wire_state.run_time = Wire(wire_state.run_time);
	wire_state.run_next = Wire(wire_state.run_next);

	if (bit(wire_player, WIRE_WORLD)) {
		spawn_origin = Wire_Vector(spawn_origin);
		spawn_angles = Wire_Vector(spawn_angles);
		wire_records = Wire(wire_records);
	}
}

void Wire_Message(void)
{
	wire_record.kind = Wire_Byte(wire_record.kind);
	if (wire_record.kind == RECORD_PLAYER) {
		Wire_Player();
		return;
	}
	wire_record.origin = Wire_Vector(wire_record.origin);
	wire_record.model = Wire(wire_record.model);
	if (wire_record.kind == RECORD_WALL)
		return;
	wire_record.mins = Wire_Vector(wire_record.mins);
	wire_record.maxs = Wire_Vector(wire_record.maxs);
	wire_record.v = Wire_Vector(wire_record.v);
	wire_record.f = Wire(wire_record.f);
	if (wire_record.kind == TRIGGER_TELEPORT)
		wire_record.a = Wire_Vector(wire_record.a);
}
