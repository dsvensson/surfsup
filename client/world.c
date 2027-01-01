// The world as the server has it: its triggers, and its solid brush entities.
// Each is an entity of the csprogs, which tracebox meets while it is solid: a
// wall always but in Touch_Brush, and a trigger there only.

// Both lists are in the order of the server's entities, and end in world.
static entity triggers, walls;
static float records;

.entity next;
.vector box_mins, box_maxs, v, a;
.float kind, f;

// Whether the whole world has arrived.
float World_Known(float expected)
{
	return (expected > 0) && (records == expected);
}

// A list with e in its place.
static entity World_Insert(entity list, entity e)
{
	if ((list == world) || (list.entnum > e.entnum)) {
		e.next = list;
		return e;
	}
	entity before = list;
	while ((before.next != world) && (before.next.entnum < e.entnum))
		before = before.next;
	e.next = before.next;
	before.next = e;
	return list;
}

// self is the record that has arrived, in wire_record.
//
// FTE's tracebox meets only what setorigin has linked, by the box it had then:
// the model's, if it was solid. ezQuake's goes by the fields alone.
void World_Record(float isnew)
{
	self.kind = wire_record.kind;
	self.solid = SOLID_BSP;
	setmodelindex(self, wire_record.model);
	setorigin(self, wire_record.origin);
	if (isnew)
		records += 1;

	if (self.kind == RECORD_WALL) {
		if (isnew)
			walls = World_Insert(walls, self);
		return;
	}
	self.solid = SOLID_NOT; // until Touch_Brush
	self.box_mins = wire_record.mins;
	self.box_maxs = wire_record.maxs;
	self.v = wire_record.v;
	self.a = wire_record.a;
	self.f = wire_record.f;
	if (isnew)
		triggers = World_Insert(triggers, self);
}

void Touch_Triggers(void)
{
	for (entity t = triggers; t != world; t = t.next)
		Touch(t, t.kind, t.box_mins, t.box_maxs, t.v, t.a, t.f);
}

static void Walls_Solid(float value)
{
	for (entity wall = walls; wall != world; wall = wall.next)
		wall.solid = value;
}

// The server's trace meets the world and this trigger only, so no wall is solid
// here. It does not get to the trigger for a player who is in the world, and a
// start in either looks the same to tracebox, so the world is asked first.
float Touch_Brush(entity trigger, vector origin)
{
	if (trigger.modelindex == 0)
		return TRUE;
	float touched = FALSE;
	Walls_Solid(SOLID_NOT);
	tracebox(origin, PLAYER_MINS, PLAYER_MAXS, origin, MOVE_NOMONSTERS, world);
	if (trace_startsolid == 0) {
		trigger.solid = SOLID_BSP;
		tracebox(origin, PLAYER_MINS, PLAYER_MAXS, origin, MOVE_NOMONSTERS, world);
		trigger.solid = SOLID_NOT;
		touched = trace_startsolid;
	}
	Walls_Solid(SOLID_BSP);
	return touched;
}

// ezQuake's tracebox and FTE's skip a brush entity that a move does not reach,
// as the server does. They differ from the server's only for a move that starts
// inside of a brush entity, in which of the solids it starts in they report.
void Trace(vector start, vector mins, vector maxs, vector end)
{
	tracebox(start, mins, maxs, end, MOVE_NOMONSTERS, world);
}
