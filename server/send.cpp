// Tells the clients that run the csprogs what they predict from. What is sent
// and how is in shared/wire.c; the server sees to it that every client gets
// all of it, and gets it again when a packet is lost.
//
// Walls and players have entities of their own for this: one that has
// SendEntity set is no longer shown to such a client.

#include "game.hpp"

static entity player_senders[MAX_CLIENTS + 1];
static std::vector<entity> mover_senders;
static int records;

float Wire(float f)
{
	write_float(f);
	return f;
}

float Wire_Byte(float f)
{
	write_byte(static_cast<int>(f));
	return f;
}

static void set_sent(entity e)
{
	set_ext_field(&entities[e], map_ext_field("pvsflags"), PVSF_IGNOREPVS); // the client may be ahead
	set_ext_field(&entities[e], map_ext_field("SendEntity"), 1);
}

static entity sender(entity of)
{
	const entity e = spawn();
	entities[e].classname = "sender";
	entities[e].sent = of;
	set_sent(e);
	return e;
}

// Before all others: the server fills a packet in the order of the entities.
void add_player_senders()
{
	for (entity player = 1; player <= MAX_CLIENTS; player++)
		player_senders[player] = sender(player);
}

void send_world(const std::vector<entity> &triggers, const std::vector<entity> &walls)
{
	records = 0;
	mover_senders.clear();
	for (entity e : triggers) {
		if (entities[e].trigger.kind != TRIGGER_NONE) {
			set_sent(e);
			records++;
		}
	}
	for (entity e : walls) {
		const entity s = sender(e);
		records++;
		if (entities[e].mover.speed != 0)
			mover_senders.push_back(s);
	}
}

// At the start of a frame: what moves is sent at the end, from where it has got to.
void send_movers()
{
	for (entity s : mover_senders)
		if (entities[entities[s].sent].v.velocity != vec(0, 0, 0))
			set_send_needed(s, static_cast<int>(WIRE_CHANGED), 0);
}

void send_player(entity player)
{
	set_send_needed(player_senders[player], static_cast<int>(WIRE_CHANGED), player);
}

static void wire_wall(const entvars_t &v)
{
	wire_record = {RECORD_WALL, v.absmin, v.absmax, v.origin, {}, v.modelindex};
}

// The flags are those of set_send_needed, or all when the client has nothing yet.
bool send(entity e, entity client, int flags)
{
	const entity sent = entities[e].sent;
	if (sent == world) {
		wire_record = entities[e].trigger;
	} else if (sent > MAX_CLIENTS) {
		wire_wall(entities[sent].v);
	} else if (sent == client) {
		const Entity &p = entities[client];
		wire_record.kind = RECORD_PLAYER;
		wire_player = static_cast<float>(flags & static_cast<int>(WIRE_WORLD));
		wire_frame = static_cast<float>(p.sequence);
		wire_breaks = static_cast<float>(p.breaks & 255);
		wire_state = p.state;
		set_spawn_point(client);
		wire_records = static_cast<float>(records);
	} else {
		return false;
	}
	Wire_Message();
	return true;
}
