#pragma once

// Makes tracebox, pointcontents and makevectors known to the VM. Natively they
// are what server/qc.hpp declares; both ask the engine's code about its map.
void add_world_builtins();

// Where the VM's program keeps what these return.
void bind_world_globals(const struct Vm &vm);
