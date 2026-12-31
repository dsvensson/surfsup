# surfsup

A small QuakeWorld mod for ezQuake in which the mod moves the player, not the engine. The move is ezQuake's own with
`pm_surffix`, the slide move for surf maps that [PR #1037](https://github.com/QW-Group/ezquake-source/pull/1037)
proposes as an engine change; here the engine is unmodified. The server module receives every command through
`GAME_CLIENT_RUNCOMMAND`, and a csprogs runs the same source for the same commands, so that what the client shows is,
bit for bit, what the server will answer a round trip later. Around the move there is just enough of a game for
`surf_mondrian`, `surf_radiosity` and `surf_utopia`: pushes, teleporters, hurt floors, a run timer, a HUD with
speed and time, and ramps that sing.

## Build and run

You need CMake 3.25, a compiler for C and C++23, and two checkouts next to this one:

| | for | elsewhere |
|---|---|---|
| `../fteqw-clean` (FTEQW) | building fteqcc, and the QuakeC VM of the tests | `-DFTEQW_SOURCE_DIR=...` |
| `../ezquake-source` | the tests only, which need its commit `ca1fbbd9f` | `-DEZQUAKE_SOURCE_DIR=...` |

`-DFTEQCC=...`, or the environment variable, names a ready-made fteqcc instead; without an FTEQW checkout there are
then no tests. `-DQUAKE_MAPS_DIR=...` is where the tests find `surf_*.bsp`.

    cmake -S . -B build -DQUAKE_MAPS_DIR=C:/quake/qw/maps
    cmake --build build --config Release
    ctest --test-dir build -C Release
    cmake --install build --config Release --prefix C:/quake/surfsup

The last line puts `qwprogs.dll`, `csprogs.dat`, `server.cfg` and `sound/surf/` in the gamedir. The maps are not
included. Then

    ezquake -basedir C:/quake +gamedir surfsup +map surf_utopia

is all there is to it, and the same options start a dedicated server, `ezquakesv`. `server.cfg` sets the two cvars
that the mod needs, `sv_progtype 1` for a native module and `sv_bigcoords 1` for maps this large. A client that is
connected must `disconnect` before `gamedir surfsup`.

Client and server must be ezQuake with PR #1379, which `master` has since 2026-12-29 and no release had when this was
written.

Built and tested on Windows, with MSVC 19.52 and MinGW GCC 13.2, and on Linux x64 with GCC 13.3, where the tests pass
and `csprogs.dat` and the samples come out the same byte for byte, but where no server has loaded the module yet. It
needs the C++ library of GCC 13 there, which Ubuntu 24.04 and Debian 13 have.

`.github/workflows/build.yml` builds on GitHub for Windows x64, Linux x64 and Linux arm64, with FTEQW's `engine/qclib`
fetched at `f937b9d88`, and keeps a gamedir of each. The arm64 build passes its tests there and makes the same
`csprogs.dat` and samples, but nobody has run it, and nobody has tried macOS.

The HUD takes the place of the engine's and has no words. At the top is the horizontal speed, over a bar that is full
at 3,500 units a second and marks the highest of the last seconds. Below is the clock: amber in the start zone, white
in a run, green after it. What stands under it in digits of the same size belongs to the run, a split in amber or, at
the end, the difference to the best run in green or red; the smaller time in grey is that best.

Sliding on a ramp has a sound, higher and louder the faster, in steps of a pentatonic scale over two octaves.
`cl_surf_sound` scales its volume, 1 by default, and 0 turns it off.

`kill` restarts a run. With `sv_cheats 1` there are also `cmd setpos x y z [pitch yaw]` and `cmd getpos`.

## The source

In the order to read it:

| | |
|---|---|
| `shared/defs.h` | the dialect that all of `shared/` is written in, and why; constants and the two structs |
| `shared/pmove.c` | the player's move: `PM_Step` |
| `shared/game.c` | one command: the move's steps, triggers, health, the clock |
| `shared/wire.c` | what the server sends to a client, for both to compile |
| `server/qc.hpp` | what makes `shared/` compile as C++ |
| `server/shared.cpp` | `shared/` in the server module, on the server's trace |
| `server/main.cpp` | the module's entry points, and players |
| `server/world.cpp` | the map's entities |
| `server/mover.cpp` | buttons and doors |
| `server/send.cpp` | when to send what |
| `server/engine.hpp`, `server/game.hpp` | the engine's interface; the module's own declarations |
| `client/csprogs.src` | what the csprogs is made of |
| `client/world.c` | triggers and solid brushes as the server sent them, and the trace against them |
| `client/input.c` | commands as the server reads them |
| `client/predict.c` | the prediction |
| `client/hud.c` | speed and clock |
| `client/slide.c` | when and how the slide sounds |
| `client/debug.c` | what `cl_surf_debug` prints |
| `client/main.c` | the csprogs' entry points |
| `client/fteextensions.qc` | FTE's declarations of builtins and globals |
| `sound/slide.cpp` | the program that makes the slide's samples during the build |
| `cmake/` | building fteqcc, and a `.dat` with it |
| `.github/` | the builds on GitHub |
| `test/` | see below |

## How it is known to be right

**The move.** `pmove_diff` walks a map at random and makes every step three times from the same state: with ezQuake's
own `pmove.c`, with `shared/pmove.c` compiled as C++, and with the same file as bytecode in FTE's VM. All state must
agree to the bit. `ctest` runs it on each `surf_*.bsp`, 2,000,000 steps per map; on the three maps there is no
difference, with either compiler. It also gives whole commands, among random triggers, to C++ and bytecode alone.

The engine's code comes from the pinned commit with three patches applied in the build directory. `pm_surffix.patch`
is the PR's change to `pmove.c`. The other two are where a mod cannot do as the engine does, so each stands for a
difference from the stock engine that is real, and the test prints how much each one matters:

- `engine_float.patch`: two expressions, the overbounce of the slide move and the water speed's factor 0.7, are
  evaluated in float instead of double, since QuakeC has no double. In the runs above that changes 9,000 to 11,000 of
  the 2,000,000 steps, by at most 0.0005 units, but for a single step on `surf_utopia` where the last bit decides
  between two outcomes: there the origin is off by 1 unit and a flag differs.
- `engine_svtrace.patch`: brush entities are met as by the server's `SV_Trace` instead of the engine's
  `PM_PlayerTrace`. In the runs above that changes no step. Other seeds find places where it does: `--seed 10` two
  steps on `surf_radiosity`, by half a unit, and `--seed 13` 237 steps on `surf_mondrian`, in flags alone.

`dialect` tries each language construct that shared code uses in C++ and bytecode, and `csprogs` checks that the real
`csprogs.dat` holds none of what ezQuake's VM is known to run differently from FTE's.

**The prediction.** `set cl_surf_debug 1` in the client compares every state from the server with what was predicted
for that command, bit for bit, and prints a line a second: how many were confirmed, how many were wrong and by how far,
and how many steps of the move a frame took. A second line counts the frames on the ground, on a ramp and in the air,
and the grains of sound that the slide started. A field that differs is printed with both values.

Measured with scripted sessions of 45 to 65 seconds, two for each map: ramps, pushes to 3,800 units a second,
teleports, deaths, runs, and one of the two with keys pressed at random; `cl_maxfps 250`, `cl_independentPhysics 1`
and the latency settings below. Of 8,504 states 8,499 were as predicted, not counting those after a `setpos`. The
other five were health from the booth described under limits, with no error in position. A frame took 1.3 steps on
average. Without latency, at 77 frames a second, 25,831 of 25,833, the two again the booth's.

## Trying it under latency

    cl_delay_packet 150
    cl_delay_packet_deviation 5
    cl_c2spps 20

delay packets by 75 ms each way, with 5 ms of jitter, and send only one packet for up to three commands. These are the
most that ezQuake allows for the first two, and `cl_c2spps` goes from 10 to 72. They work with the client's built-in
server too. Moving should feel as it does without them, and nothing should be resynced: `cl_c2spps` never skips more
than two packets in a row, and each packet repeats the two commands before its own. The work per frame does not grow
with the latency either.

Real loss is another matter. When three or more commands in a row do not arrive the server makes up for them with a
repeated one, which no client can predict. The client then runs its commands again from the server's state and lets
the difference glide out over 100 ms.

Measured on `surf_utopia` with the settings above, packets dropped at random in both directions, for a minute of
random keys with a `setpos` every few seconds:

| loss | resynced, of about | median error | largest error |
|---|---|---|---|
| 1% | 10 of 1,450 | 0.05 units | 35 units |
| 5% | 25 of 1,350 | 0.14 units | 39 units |
| 10% | 45 of 1,200 | 0.4 units | 35 units |
| 5%, `cl_c2spps 0` | 3 of 4,100, all health from the booth | 0 | 0 |

`cl_c2spps 20` makes this worse, as one lost packet is then already three commands.

## Limits, and differences from the stock engine

- The two float expressions and the brush entity collisions described above.
- A trigger is touched as in Half-Life: the player has to reach into its brush, by the brush's clip hull, and not just
  into the box around it, which is all that QuakeWorld asks for. `surf_utopia` comes from Counter-Strike: Source and
  needs it: about half of the teleporters that catch who falls off are slanted or otherwise not a box, and the box of
  the one on the hill between the first two ramps takes in the air above it, where the way leads through. A player who
  is stuck in the world touches no brush, as the server's trace does not get that far.
  The start and finish zones that `surf_utopia` gets from its own triggers are the exception: those triggers are
  curtains around a room, and the zone is the room, their box.
- `pm_ktjump` is 1, as is the engine's default, and the other `pm_*` features are off; cvars do not change them, nor
  do `sv_gravity` and the like change the constants.
- Players pass through each other. In the engine they are solid, which no client can predict exactly.
- The engine gathers the brush entities within 256 units of the player before each step and moves through any other.
  Above about 5,000 units a second, at 50 ms a step, it can thus fly through one that the mod hits.
- Doors and buttons are solid where the server last had them, so standing on or running into one that moves is
  corrected, not predicted. Only `surf_utopia` has any, out of a player's reach but for the booth in its spawn room.
- That booth raises health from the server side; the client learns of it a round trip later, as one resync without any
  effect on the position.
- For a move that starts inside of a brush entity the client's trace may report another of the solids it starts in
  than the server's does.
- The engine keeps 64 commands. With more than that underway prediction stops until the server catches up.
- The server may shorten a command that comes too early (`sv_speedcheck`), which is then corrected. This is from
  reading the engine; it never happened in a test.
- Spectators and demos see the engine's own view, without the HUD, and with `cl_pext_csqc 0` a player has the engine's
  prediction. The server's half works the same then, but the engine does not know the surf move and predicts ramps
  wrong.
- With the engine's status bar its scoreboard is gone too, on Tab as after a death, and so are the elements of its
  newer HUD: `VF_DRAWENGINESBAR` is one switch for all of them. `show_speed` and `show_fps` still work, but the speed
  is that of the engine's own prediction, not the mod's.
- Only the player's own slide is heard, not that of others.
- Splits are shown and the view is turned by a teleporter when the client predicts it. What the server alone saw is in
  the next state, but does neither: a `setpos` right into a checkpoint or teleporter does this, and lost commands
  could. Nor is a turn taken back that the client predicted and the server then did not make. The best time is kept
  from the server's states only.
- The server stays within the 512 entities that old clients can take. `surf_utopia` uses 433 of them.
- The server announces itself as `Standby`, as there are no matches: ezQuake otherwise refuses to change
  `cl_delay_packet` while playing. It also stops the client's game clock at 0, and the serverinfo key stays when
  another mod is loaded.

What the prediction costs is a state for each command, 77 a second in this measurement. In kilobytes a second from the
server to one client, with the csprogs and, in parentheses, with `cl_pext_csqc 0`:

| | standing | walking |
|---|---|---|
| `surf_mondrian` | 6.1 (1.4) | 7.8 (3.2) |
| `surf_radiosity` | 6.1 (1.4) | 7.7 (3.1) |
| `surf_utopia` | 6.1 (1.4) | 11.4 (3.6) |

Walking costs more on `surf_utopia` because it led through the start zone, which sets off a button that takes 6 seconds
to go out and is sent as it goes.

The world is sent once, on connecting: some 21 KB pass in the first two seconds on `surf_utopia`, against 8 KB
without.

## Findings for the engine

What a csprogs cannot do in ezQuake shaped two parts of this one. `sound` ignores the pitch, and nothing changes the
volume or pitch of a sound that plays, so the slide is a stream of short overlapping grains, each started with what is
right at that moment. `R_BeginPolygon` and `loadfont` do nothing, and `drawcharacter` stretches a character of 8 by 8
pixels, so the digits of the HUD are `drawfill` rectangles, which keep their fractions and can thus lie on whole pixels
at any size of the console.

The following were noticed in ezquake-source at `ca1fbbd9f` (and, for the last, FTEQW at `f937b9d88`) while making
this; none is patched here.

- CSQC `tracebox` has no bounds check for brush entities: `CSQC_Trace_Ents` in `src/csqc_builtins.c` traces against
  the hull of each `SOLID_BSP` entity wherever that is, while the server skips those whose box the move does not
  touch. A clip hull can be solid in the open far outside its model, as that of `*11` in `surf_radiosity` is, and a
  csprogs then hits what is not there for the server. `Trace` in `client/world.c` works around it.
- `PM_TestPlayerPosition` in `src/pmovetst.c` has the same gap: `PM_PlayerTrace`, below it, skips brush entities away
  from the move, but the position test does not, so the two disagree in such a place.
- `OP_MUL_VF` and `OP_MUL_FV` in `src/pr_exec.c` read the scalar again for each component. When the result overwrites
  it, as in `v = v * v.x`, y and z are scaled by the new `v.x`. FTE's VM reads it once.
- fteqcc built by MinGW GCC 13.2 with `-O2` does not end: it stops in the middle of a source with `#pragma target`,
  and without one it writes its output but does not exit. With `-O1` it works, which is what `cmake/fteqcc.cmake`
  uses. The cause was not looked for further.

## Provenance and licence

`shared/pmove.c` is a port of ezQuake's `src/pmove.c`, and its slide move is that of PR #1037, which is also in
`test/pm_surffix.patch`. `server/engine.hpp` restates parts of ezQuake's `g_public.h` and `progdefs.h`.
`client/fteextensions.qc` was generated by FTEQW. ezQuake is licensed under the GPL, version 2 or later, and this is a
derived work under the same terms.
