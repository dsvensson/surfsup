#pragma once

#include "server/qc.hpp"

// What shared/pmove.c asks for, answered by the engine's code about its map.
void Trace(vector start, vector mins, vector maxs, vector end);

// Makes tracebox, which is the same, pointcontents and makevectors known to the VM.
void add_world_builtins();

// Where the VM's program keeps what these return.
void bind_world_globals(const struct Vm &vm);
