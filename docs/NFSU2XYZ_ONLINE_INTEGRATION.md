# NFSU2.xyz online integration — Switch Xbox recompilation

This document records the first implementation audit for the Switch port. It is
intentionally an engineering plan, not a claim that online play is already
working.

## Repository and branch

- Port: `antoxa2584x/nfsu2-sw`
- Working fork: `alpzoloto-sudo/nfsu2-sw-online`
- Work branch: `feature/nfsu2xyz-online`
- Upstream source to interoperate with: `th0mk/nfsu2-web`

## What the port currently does

- `src/main.c` calls `nfsu2_nic_init()` before the Xbox kernel and guest entry
  point are started.
- `src/nic.c` registers a 0x400-byte MMIO window at guest physical
  `0xFEF00000`. Reads and writes currently go to a byte array. This is only a
  register stub: it does not emulate a NIC, receive frames, or transmit packets.
- The Switch build links libnx, but the application currently has no
  NFSU2.xyz socket/session client.
- Generated lifted game code is deliberately not committed
  (`src/recomp/gen` is supplied by the user/build environment). Therefore the
  exact XNET import/thunk set and the game's call sites cannot be established
  from this repository snapshot alone.

## What NFSU2.xyz exposes

The `nfsu2-web` Rust server's roam wire format is a browser/game free-roam
datagram protocol, not an Xbox NIC register interface. Its packet framing is:

- magic `N2FR`
- version, message type, payload length, sender ID, sequence and flags
- message payload
- CRC32

The documented message family includes HELLO, PEERS, SNAP, BYE, MAPREQ/MAPD,
NEARREQ/NEARD, LOBBY/LOBBIES, RACEREP and RACERES.

The PC runtime's `runtime/online.c` is specifically written around the PC
SPEED2.EXE v1.2 NA executable and its memory/UI addresses. Those addresses
must not be copied into the Xbox recompilation.

## Required implementation sequence

1. **Identify the Xbox title's actual online API surface.** Build the game with
   the exact XBE and generated C; inspect lifted imports/thunks and trace calls
   from the Xbox XNET entry points. Determine whether the title uses XNET
   datagrams, XNet virtual LAN, or the MCPX NIC path for each online mode.
2. **Implement a host transport, not a fake NIC.** Add a small platform-neutral
   session/UDP interface, with a Switch implementation using libnx sockets
   and a desktop implementation for local tests. Keep socket work outside the
   guest's timing-critical thread.
3. **Bridge protocol semantics.** Implement NFSU2.xyz authentication/session
   setup and the documented N2FR framing only where it matches the selected
   game mode. Do not forward arbitrary Xbox Ethernet frames to the N2FR
   endpoint.
4. **Connect game state.** Map the Xbox game's player identity, car transform,
   map/zone and race state to NFSU2.xyz messages. Confirm structure layouts
   from the Xbox build before writing memory hooks.
5. **Add diagnostics and tests.** Unit-test packet framing, lengths, CRC,
   sequence handling, malformed packets, peer timeout and reconnect. Add
   server integration tests before enabling the feature in normal builds.

## Immediate blocker / required test input

The next decisive artifact is a build generated from the user's own
`default.xbe` (or at minimum the generated import/thunk listing and relevant
XNET call trace). The repository excludes generated code and game data, so
guessing function addresses or Xbox structure offsets would risk crashes and
could corrupt saves. No such addresses are hard-coded in this branch.

## Acceptance criteria

- Offline single-player and split-screen remain unchanged when online is off.
- Online can be disabled with a runtime setting.
- A Switch client can authenticate, discover a lobby, join/leave, and exchange
  position snapshots with an NFSU2.xyz PC/browser client.
- Loss of Wi-Fi or server connectivity returns cleanly to offline menus.
- Race matchmaking/results are a separate milestone after free-roam works.
