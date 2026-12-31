// The world as the server has it: its triggers, and its solid brush entities.
// Each is an entity of the csprogs, which tracebox meets while it is solid.

// Both lists are in the order of the server's entities, and end in world.
static entity triggers, walls;
static float records;

.entity next, next_near;
.vector box_mins, box_maxs, v, a;
.float kind, f;

// The walls that touch near_mins..near_maxs, by next_near. No other is solid.
static entity near;
static vector near_mins, near_maxs;
static float near_known;

// far enough that a fast player gets there in a few steps only
const float NEAR = 256;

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
	self.box_mins = wire_record.mins;
	self.box_maxs = wire_record.maxs;
	self.solid = SOLID_BSP;
	setmodelindex(self, wire_record.model);
	setorigin(self, wire_record.origin);
	self.solid = SOLID_NOT; // until a trace is to meet it
	self.v = wire_record.v;
	self.a = wire_record.a;
	self.f = wire_record.f;
	if (isnew)
		records += 1;

	if (self.kind == RECORD_WALL) {
		near_known = FALSE;
		if (isnew)
			walls = World_Insert(walls, self);
	} else if (isnew) {
		triggers = World_Insert(triggers, self);
	}
}

void Touch_Triggers(void)
{
	for (entity t = triggers; t != world; t = t.next)
		Touch(t, t.kind, t.box_mins, t.box_maxs, t.v, t.a, t.f);
}

// The trigger is solid for this trace only, and Trace sees to the walls again.
// Being in the world is asked first, as tracebox goes on to the trigger then and
// the server's trace does not.
float Touch_Brush(entity trigger, vector origin)
{
	if (trigger.modelindex == 0)
		return TRUE;
	for (entity wall = near; wall != world; wall = wall.next_near)
		wall.solid = SOLID_NOT;
	tracebox(origin, PLAYER_MINS, PLAYER_MAXS, origin, MOVE_NOMONSTERS, world);
	if (trace_startsolid != 0)
		return FALSE;
	trigger.solid = SOLID_BSP;
	tracebox(origin, PLAYER_MINS, PLAYER_MAXS, origin, MOVE_NOMONSTERS, world);
	trigger.solid = SOLID_NOT;
	return trace_startsolid;
}

static float World_Overlap(entity wall, vector mins, vector maxs)
{
	vector wall_mins = wall.box_mins;
	vector wall_maxs = wall.box_maxs;
	return (mins.x <= wall_maxs.x) && (mins.y <= wall_maxs.y) && (mins.z <= wall_maxs.z)
		&& (maxs.x >= wall_mins.x) && (maxs.y >= wall_mins.y) && (maxs.z >= wall_mins.z);
}

static void World_Gather(vector mins, vector maxs)
{
	near = world;
	near_mins = mins;
	near_maxs = maxs;
	near_known = TRUE;
	entity last = world;
	for (entity wall = walls; wall != world; wall = wall.next) {
		wall.solid = SOLID_NOT;
		if (!World_Overlap(wall, mins, maxs))
			continue;
		if (last == world)
			near = wall;
		else
			last.next_near = wall;
		wall.next_near = world;
		last = wall;
	}
}

// The server skips a brush entity whose box the box of the whole move, one unit
// larger, does not touch. So does FTE's tracebox, but ezQuake's tests them all,
// and a clip hull can be solid in the open far outside of its model:
// surf_radiosity has one that is.
//
// Otherwise the two differ only for a move that starts inside of a brush entity,
// in which of the things that it starts in they report.
void Trace(vector start, vector mins, vector maxs, vector end)
{
	vector low = end;
	vector high = start;
	if (end.x > start.x) {
		low.x = start.x;
		high.x = end.x;
	}
	if (end.y > start.y) {
		low.y = start.y;
		high.y = end.y;
	}
	if (end.z > start.z) {
		low.z = start.z;
		high.z = end.z;
	}
	low = low + mins - '1 1 1';
	high = high + maxs + '1 1 1';

	// Looking at every wall is for once in a while only.
	if (!near_known || (low.x < near_mins.x) || (low.y < near_mins.y) || (low.z < near_mins.z)
		|| (high.x > near_maxs.x) || (high.y > near_maxs.y) || (high.z > near_maxs.z))
		World_Gather(low - [NEAR, NEAR, NEAR], high + [NEAR, NEAR, NEAR]);

	for (entity wall = near; wall != world; wall = wall.next_near)
		wall.solid = World_Overlap(wall, low, high) ? SOLID_BSP : SOLID_NOT;
	tracebox(start, mins, maxs, end, MOVE_NOMONSTERS, world);
}
