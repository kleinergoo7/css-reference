# css-reference

A Counter-Strike: Source engine harness (Linux x86-64, C++) under correction
toward **verified behavioral parity with retail CS:S**.

Retail CS:S (the owned 64-bit Linux build) is the sole behavioral authority.
Every upstream enhancement in the fork this project started from was treated
as a divergence until proven retail-equal with binary or runtime evidence —
and most of them turned out not to be retail behavior, so they were removed
or reverted (see below). The goal is a trustworthy reference oracle:
observable behavior (execution order, float quantization, timing, RNG
consumption, state transitions, rendering) matching retail, established by
differential testing rather than by assumption.

Status (2026-12-12): verified baseline. Both client (ToGL) and dedicated
targets build with hash-verified installs; dedicated/listen/loopback smoke
tests pass; the main menu is pixel-verified against retail @1280×720; the DT
wire-format leaf paths are unit-tested against production code. Verification
is bounded (harness↔harness signon, menu scene) — full retail equivalence is
the ongoing program, tracked per-subsystem in the maintainer's parity matrix.
**Current focus is the client** (prediction/interpolation, DT receive path,
rendering/viewmodel/HUD/menus); server-side work is deferred. 64-bit only —
32-bit binaries are disregarded.

## What changed vs upstream css_enhanced

Upstream: [XutaxKamay/css_enhanced](https://github.com/XutaxKamay/css_enhanced),
itself a fork of [nillerusr/source-engine](https://github.com/nillerusr/source-engine)
—the waf build-system port this tree relies on. Thank you to both.

Reverted/removed to reach retail parity (each with retail binary evidence):

- **Precise float encoding / ZSTD**: restored retail quantized DT encoding
  (special-flag + NORMAL paths, baseline `HIGH_DEFAULT`); compression is
  Snappy-only, as in retail. `SUPPORTS_INT64` off (retail prop table has no
  Int64 slot; EHandle props are 21-bit ints).
- **TCP snapshot streaming** (`sv_send_snapshot_on_tcp` et al.): removed,
  baseline UDP snapshot/datagram sends restored.
- **Tick-sync usercmd fields + command queue** (`snapshot_tickcount`,
  `interpolated_amount_frac`, `USERCMD_FORCE…`): removed; baseline usercmd
  schema and `ProcessUsercmds` restored.
- **Time-based interpolation** (`cl_interpolation_amount`): replaced with
  retail ratio-based interpolation (`cl_interp`/`cl_interp_ratio`, VarMapping
  latch system).
- **Lag compensation overhaul**: replaced with the baseline system
  (`sv_unlag` as in retail).
- **Trigger/output prediction**: excised entirely (behavior-free stub recv
  classes remain only so DT matching works, as retail has no such tables
  beyond the baselines).
- **Dynamic game events**: reverted to schema (`.res`) serialization with
  baseline payloads (e.g. `bullet_impact{userid,x,y,z}`).
- **Barrett M82A1**: removed (no such weapon in retail).
- **Raised network limits / unlimited fps**: retail values restored
  (tick 0.015 s = 66.7 Hz, `fps_max` default 400 capped at 1000,
  `MAX_RATE` 1 MiB, frames-backup 64, 255-byte user messages, 11-bit wire
  length, `mat_picmip` bounds −10…4).
- **Mouse sampling reorder** (`CL_ExtraMovementUpdate`): reverted to baseline
  `ExtraMouseSample` semantics and host frame loop.
- **Demo format**: removed the enhanced `dem_usercmd_edictindex` token
  (restored baseline token numbering).
- Restored the baseline AnimTime/SimulationTime network mechanism
  (send/recv props + tick-relative proxies) that the fork had dropped.

Retained from upstream: the Linux/ToGL build, waf build system, and general
engine modernization needed to run on current toolchains.

## Building

Linux x86-64, GCC/Clang with SDL2/OpenAL/freetype/fontconfig/curl/zlib
development libraries (see the nillerusr wiki for the full list). ToGL
client (no DXVK required):

```bash
./waf configure --disable-warns -T release -o buildtogl --dxvk=false --use-togl=1 \
  --prefix "$PWD/out-togl/game"
./waf install -j"$(nproc)"
```

Dedicated server (configure in its own build dir — waf keeps one active
build dir per tree, so always configure the intended target immediately
before installing it, and rebuild client+dedicated together after shared
header changes):

```bash
./waf configure --disable-warns -T release -o build --dedicated \
  --prefix ./gamedata/css_enhanced/game
./waf install -j"$(nproc)"
```

Verify installed binaries match build outputs by sha256 before trusting a
build; timestamps alone are not proof (ccache can legitimately no-op).

## Running

Client (listen server):
```bash
LD_LIBRARY_PATH=$PWD/bin ./css_enhanced -game cstrike -insecure \
  -language english -multirun -windowed -w 1280 -h 720 \
  +hostport 27025 +tv_port 27033 +map de_dust2
```

Dedicated + client on one host: dedicated needs a PTY (console) and
`-insecure` with a stub Steam; connect the client via launch option using
the LAN IP, not 127.0.0.1 (Source routes loopback-IP replies to the
in-process queue):
`+connect <LAN-IP>:27016`. Ports: dedicated 27016, client hostport 27025,
HLTV 27033.

## Verification approach

- Retail binaries analyzed statically (radare2 disassembly/pseudo-C —
  reconstructions, never original source), cross-checked against the
  SDK2013-derived baseline where retail evidence is silent.
- Runtime differentials: event-driven smoke (dedicated/listen/loopback
  signon), pixel-diff visual loop vs retail, and production-code unit tests
  (DT encode/decode leaf contracts, ConVar default gate vs retail ctor scan).
- Claims are labeled by evidence (`[binary]`, `[runtime]`, `[shim]`,
  `[native]`) and classified verified (bounded) / divergent / unknown /
  blocked. No synthetic behavior, tuned constants, or placeholder
  functionality is presented as retail mechanism.

## Attribution & license

Based on [XutaxKamay/css_enhanced](https://github.com/XutaxKamay/css_enhanced),
forked from [nillerusr/source-engine](https://github.com/nillerusr/source-engine).
All upstream attribution, copyright, and license notices are preserved in
this tree. The engine code is subject to the Valve Source 1 SDK License —
see `LICENSE`. Counter-Strike: Source and Source are trademarks of Valve
Corporation; this is an independent interoperability/reference project and
is not affiliated with or endorsed by Valve.
