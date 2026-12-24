#include "../src/nfsu2_ws_frame.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void roundtrip(size_t n)
{
    uint8_t input[NFSU2_WS_MAX_PAYLOAD];
    uint8_t wire[NFSU2_WS_MAX_FRAME];
    uint8_t output[NFSU2_WS_MAX_PAYLOAD];
    const uint8_t mask[4] = {0x12, 0x34, 0x56, 0x78};
    nfsu2_ws_frame_view v;
    size_t i;
    int written;

    for (i = 0; i < n; ++i) input[i] = (uint8_t)(i * 17u + 3u);
    written = nfsu2_ws_frame_encode(wire, sizeof wire, 2, 1,
                                    input, n, mask, 1);
    assert(written > 0);
    assert(nfsu2_ws_frame_decode(wire, (size_t)written,
                                output, sizeof output, &v) == 0);
    assert(v.opcode == 2 && v.fin == 1 && v.payload_len == n);
    assert(v.consumed == (size_t)written);
    assert(memcmp(input, output, n) == 0);
}

int main(void)
{
    uint8_t wire[NFSU2_WS_MAX_FRAME], out[256];
    const uint8_t mask[4] = {1,2,3,4};
    const uint8_t text[] = "hello";
    nfsu2_ws_frame_view v;
    int n;

    roundtrip(0);
    roundtrip(5);
    roundtrip(125);
    roundtrip(126);
    roundtrip(1024);
    roundtrip(65535);

    /* Server-to-client, unmasked text frame. */
    n = nfsu2_ws_frame_encode(wire, sizeof wire, 1, 1,
                              text, 5, NULL, 0);
    assert(n == 7);
    assert(nfsu2_ws_frame_decode(wire, (size_t)n, out, sizeof out, &v) == 0);
    assert(v.opcode == 1 && memcmp(out, text, 5) == 0);

    /* Ping must be final and <=125 bytes. */
    assert(nfsu2_ws_frame_encode(wire, sizeof wire, 9, 1,
                                 text, 5, mask, 1) == 11);
    assert(nfsu2_ws_frame_encode(wire, sizeof wire, 9, 0,
                                 text, 5, mask, 1) == -1);

    /* Reject bad RSV, non-minimal length and truncated frames. */
    wire[0] = 0xC2; wire[1] = 0;
    assert(nfsu2_ws_frame_decode(wire, 2, out, sizeof out, &v) == -1);
    wire[0] = 0x82; wire[1] = 126; wire[2] = 0; wire[3] = 5;
    assert(nfsu2_ws_frame_decode(wire, 4, out, sizeof out, &v) == -1);
    assert(nfsu2_ws_frame_decode(wire, 1, out, sizeof out, &v) == -1);

    puts("nfsu2_ws_frame: OK");
    return 0;
}
