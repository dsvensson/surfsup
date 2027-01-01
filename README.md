# surfsup

Surfing for QuakeWorld: a small mod for ezQuake that lets you slide along the ramps of surf maps, with a run timer, a
HUD of speed and time, and ramps that sing. Your client moves you exactly as the server will, so a high ping should
not change how it feels.

It plays `surf_mondrian`, `surf_radiosity` and `surf_utopia`. The maps are not included.

## Get it

Client and server must be a recent [snapshot of ezQuake](https://builds.quakeworld.nu/ezquake/snapshots/): the client
`20270101-175400` or later by the name of its file, the server of 2026-12-29 or later. No release had what the mod uses
when this was written. FTE can be the client too, on an ezQuake server; its own server does not load the mod.

Each [build on GitHub](https://github.com/dsvensson/surfsup/actions/workflows/build.yml) has a `surfsup` folder for
Windows x64, Linux x64 and Linux arm64 under its artifacts, to unpack where your Quake is. GitHub asks for a login to
download one and keeps them for 90 days. Only the Windows build has been played so far. The Linux ones need the C++
library of GCC 13, which Ubuntu 24.04 and Debian 13 have.

Or build it, with CMake 3.25, a compiler for C and C++23, and git:

    cmake -S . -B build
    cmake --build build --config Release
    cmake --install build --config Release --prefix C:/quake/surfsup

## Play

    ezquake -basedir C:/quake +gamedir surfsup +map surf_utopia

is all there is to it, and the same options start a dedicated server, `ezquakesv`. The folder's `server.cfg` sets the
two cvars that the mod needs, `sv_progtype 1` and `sv_bigcoords 1`. A client that is connected must `disconnect`
before `gamedir surfsup`.

`kill` restarts a run. With `sv_cheats 1` there are also `cmd setpos x y z [pitch yaw]` and `cmd getpos`.

## On screen

The HUD takes the place of the engine's and has no words. At the top is the horizontal speed, over a bar that is full
at 3,500 units a second and marks the highest of the last seconds. Below is the clock: amber in the start zone, white
in a run, green after it. What stands under it in digits of the same size belongs to the run, a split in amber or, at
the end, the difference to the best run in green or red; the smaller time in grey is that best.

Sliding on a ramp has a sound, higher and louder the faster, in steps of a pentatonic scale over two octaves.
`cl_surf_sound` scales its volume, 1 by default, and 0 turns it off.

## Good to know

- With the engine's HUD its scoreboard is gone too, on Tab as after a death. `show_fps` and `show_speed` still work,
  but the speed is the one that the engine would predict, not the mod's.
- Players pass through each other.
- You hear your own slide only.
- Spectators and demos get the engine's own view, without the HUD.
- With `cl_pext_csqc 0` the client does without the mod's half. It still plays, but ramps feel wrong.
- An FTE client is close to the server, not exact: about one move in a hundred is put right, by less than a tenth of
  a unit.
- The physics are fixed: `sv_gravity` and the like change nothing, and neither do the `pm_*` cvars.

How it works, how it was tested and where it differs from the stock engine is in [DESIGN.md](DESIGN.md).
