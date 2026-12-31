// func_button and func_door: brushes that go out when used, wait and come back.
//
// The server moves them, with whoever stands on them or in their way, and
// calls think at nextthink by the mover's own clock, ltime, which stands still
// while it is blocked.

#include <algorithm>

#include "game.hpp"

enum { RESTING, LEAVING, OUT, RETURNING };

static void travel(entity e, vector to, int state)
{
	entvars_t &v = entities[e].v;
	const vector way = to - v.origin;
	const float seconds = std::max(sqrt(way * way) / entities[e].mover.speed, 0.03f); // Quake's least is 0.1
	v.velocity = way * (1 / seconds);
	v.nextthink = v.ltime + seconds;
	entities[e].mover.state = state;
	send_movers(); // its first step may be in the frame that has begun
}

static void arrive(entity e, vector at, int state)
{
	entities[e].v.velocity = {};
	setorigin(e, at); // exactly: the server's steps have brought it only close
	entities[e].mover.state = state;
}

static void wait_outside(entity e)
{
	entvars_t &v = entities[e].v;
	const float wait = entities[e].mover.wait;
	v.nextthink = wait < 0 ? 0 : v.ltime + wait; // below 0, for good
}

void mover_use(entity e)
{
	const Mover &m = entities[e].mover;
	if (m.state == OUT)
		wait_outside(e);
	else if (m.state != LEAVING)
		travel(e, m.outside, LEAVING);
}

void mover_think(entity e)
{
	const Mover &m = entities[e].mover;
	if (m.state == LEAVING) {
		arrive(e, m.outside, OUT);
		wait_outside(e);
		if (m.is_button)
			fire(entities[e].target);
	} else if (m.state == OUT) {
		travel(e, m.home, RETURNING);
	} else if (m.state == RETURNING) {
		arrive(e, m.home, RESTING);
	}
}

// The health is taken from the player's state, and the next command acts on it.
void mover_blocked(entity e, entity player)
{
	const Mover &m = entities[e].mover;
	if (m.is_button)
		return;
	entities[player].state.health -= m.damage;
	entities[player].breaks++;
	if (m.state == LEAVING && m.wait >= 0)
		travel(e, m.home, RETURNING);
	else if (m.state == RETURNING)
		travel(e, m.outside, LEAVING);
}
