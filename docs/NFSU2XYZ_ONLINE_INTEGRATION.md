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


## Verified transport architecture (source inspection, 2026-12-24)

A deeper inspection of `runtime/web/roam_web.c`, `web/src/net/index.ts`,
`web/src/net/proto.ts`, `web/server-rs/crates/lan` and
`web/server-rs/tests/roam_switch.rs` corrects the initial transport plan:

- The browser does **not** send N2FR UDP directly to a public UDP host. It opens
  a WebSocket at `/lan` on the same origin as the NFSU2.xyz page
  (`wss://<site-host>/lan` on HTTPS).
- The WebSocket switch assigns a virtual address in `10.77.x.x`. The free-roam
  hub is a virtual host at `10.77.0.253:47210` (`NET_ROAM_HUB` /
  `ROAM_HUB_VIP`), not a publicly routable Internet address.
- The game sends ordinary N2FR UDP datagrams to that virtual hub. The browser
  wraps them in the switch's binary UDP frame: kind byte 1, source VIP,
  destination VIP, source and destination ports, then the UDP datagram.
- The switch returns framed datagrams over the WebSocket. The page restores
  the UDP datagram to the game's network endpoint.
- The first WebSocket control message is JSON hello with the player name and
  negotiated options (bundle/compact/delta etc.). The server returns a welcome
  containing the assigned VIP and a resume token. The browser implementation
  also handles reconnect/resume, pings, peer-list updates and packed frames.

This means a native Switch client needs **two layers**:

1. A WebSocket client for the NFSU2.xyz site's `/lan` endpoint, including TLS,
   control messages, binary frames, keepalive, welcome/VIP and reconnect.
2. A UDP virtual endpoint that presents normal send/receive semantics to the
   N2FR session core, translating to/from the switch's 16-byte frame header.

The existing MMIO NIC stub is unrelated to this WebSocket tunnel and should not
be treated as the transport. A direct UDP send to `10.77.0.253` will not work
from the Switch's ordinary Internet interface.

## Implementation order revised

1. **Done:** add the platform-neutral 16-byte virtual-LAN UDP frame encoder /
   decoder in `src/nfsu2_lan_frame.c` and its public header. It checks frame
   kind, reserved bytes, size limits and network byte order. A standalone test
   is in `tests/test_nfsu2_lan_frame.c`; it passed with GCC using
   `gcc -std=c11 -Wall -Wextra -Werror -Isrc src/nfsu2_lan_frame.c tests/test_nfsu2_lan_frame.c -o /tmp/test_nfsu2_lan_frame && /tmp/test_nfsu2_lan_frame`.
2. Implement the WebSocket `/lan` client and validate the hello -> welcome ->
   binary UDP -> receive path against the public service. Do not implement
   optional compact/delta bundles initially; use ordinary kind-1 frames first.
3. Integrate the portable N2FR session core behind a platform adapter, using
   the server's hub VIP and port only after the WebSocket welcome succeeds.
4. Only then connect Xbox game state. The current port still lacks a verified
   mapping from its Xbox executable's car state and online menu to the N2FR
   state/session API.
5. Keep the WebSocket and UDP worker isolated from the guest frame thread;
   on disconnect, stop sending and leave the game in offline mode.

## Current concrete blocker

The remaining transport work is implementation, not a missing TLS library:
libnx provides a client TLS service (`sslInitialize`, `sslCreateContext`,
`sslContextCreateConnection`, `sslConnectionSetSocketDescriptor`,
`sslConnectionSetHostName`, `sslConnectionDoHandshake`, and
`sslConnectionRead`/`Write`) over the BSD socket already initialized by
`src/switch_nx.c`. The port does not yet initialize SSL or implement RFC 6455
WebSocket framing. The public page's same-origin endpoint is
`wss://nfsu2.xyz/lan`. Keep peer-CA and hostname verification enabled; do not
work around certificate errors by disabling verification. The native client
can initially send a neutral player name and omit optional `id`/`claim`
fields; account-claim integration can be added separately.


## Work committed after the audit

- `src/nfsu2_lan_frame.h` / `.c`: portable UDP frame codec for the server's
  kind-1 16-byte virtual-LAN frame.
- `tests/test_nfsu2_lan_frame.c`: round-trip, endian, malformed-frame and
  output-capacity checks.
- `CMakeLists.txt`: includes the codec in the application build.

The isolated codec test passed locally with GCC (`-std=c11 -Wall -Wextra
-Werror`). This does **not** yet test the Switch build, TLS, WebSocket, the
server handshake, N2FR session, or in-game multiplayer.


## WebSocket frame codec committed (2026-12-24)

- `src/nfsu2_ws_frame.h` / `.c` implement standalone RFC 6455 frame
  encoding and decoding: text/binary/continuation/control opcodes, client
  masking, 7/16-bit lengths, network byte order, RSV/opcode validation,
  control-frame constraints, and bounded payload sizes.
- `tests/test_nfsu2_ws_frame.c` covers masked round-trips at 0, 5, 125, 126,
  1024 and 65535 bytes; unmasked server text frames; ping constraints; malformed
  and truncated frames.
- `CMakeLists.txt` includes the codec in the NRO build.
- `.github/workflows/nfsu2-network-tests.yml` builds both protocol codec tests
  with GCC warnings-as-errors and runs them on pushes / pull requests.

GitHub Actions run #1 completed successfully on 2026-12-24: both the virtual
LAN and WebSocket codec compile with GCC `-Wall -Wextra -Werror` and both test
executables pass. This is still only the frame layer: HTTP Upgrade handshake,
TLS connection, WebSocket control loop, server hello/welcome, and game
integration remain outstanding.

libnx's SSL service is documented in the current libnx API. Its default
verification policy includes both peer-CA and hostname verification; the
client must set the hostname before the handshake and must not disable either
check. See the libnx SSL API reference:
https://switchbrew.github.io/libnx/ssl_8h_source.html


## HTTP Upgrade handshake implementation (2026-12-24)

The branch now includes `src/nfsu2_ws_handshake.c/.h`:

- Builds the RFC 6455 GET Upgrade request for `/lan`, with caller-supplied
  16-byte nonce (the platform must fill it from a cryptographically secure RNG).
- Computes `Sec-WebSocket-Accept` using an internal SHA-1 + Base64 implementation.
- Validates HTTP/1.1 status 101, `Upgrade: websocket`,
  `Connection: upgrade` (including comma-separated tokens), and the exact
  accept digest. It rejects truncated headers, malformed lines, duplicate
  accept headers and non-101 responses.
- The module is platform-neutral and is compiled into the Switch target.
- `tests/test_nfsu2_ws_handshake.c` checks request construction, invalid
  host/capacity, and the RFC 6455 published handshake vector.

Security note: the nonce is not generated inside this portable module. The
Switch transport must use libnx's secure random source; do not use a fixed or
predictable nonce. This handshake validation is not TLS certificate
verification; libnx SSL peer-CA and hostname checks remain mandatory.
