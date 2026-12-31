#pragma once

// FTE's qclib, for the files that talk to its VM.

extern "C" {
#include <progslib.h>
typedef unsigned char pbyte;
#include <pr_comp.h>
}

inline constexpr int NUM_BUILTINS = 100;
extern builtin_t builtins[NUM_BUILTINS];
