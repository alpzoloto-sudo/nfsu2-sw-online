#include "../src/nfsu2_lan_frame.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    static const uint8_t payload[] = { 'N','2','F','R',1,1,0x12,0x34 };
    uint8_t frame[NFSU2_LAN_MAX_FRAME];
    nfsu2_lan_udp_view v;
    int n = nfsu2_lan_udp_encode(frame, sizeof frame,
        0x0a4d1234u, 0x0a4d5678u, 47210, 47210,
        payload, sizeof payload);

    assert(n == (int)(NFSU2_LAN_FRAME_HEADER_SIZE + sizeof payload));
    assert(frame[0] == 1 && frame[1] == 0 && frame[2] == 0 && frame[3] == 0);
    assert(frame[4] == 0x0a && frame[5] == 0x4d && frame[6] == 0x12 && frame[7] == 0x34);
    assert(frame[12] == (uint8_t)(47210 >> 8) && frame[13] == (uint8_t)47210);
    assert(nfsu2_lan_udp_decode(frame, (size_t)n, &v) == 0);
    assert(v.src_ip == 0x0a4d1234u && v.dst_ip == 0x0a4d5678u);
    assert(v.src_port == 47210 && v.dst_port == 47210);
    assert(v.payload_len == sizeof payload && memcmp(v.payload, payload, sizeof payload) == 0);
    assert(nfsu2_lan_udp_decode(frame, 15, &v) == -1);
    frame[1] = 1;
    assert(nfsu2_lan_udp_decode(frame, (size_t)n, &v) == -1);
    frame[1] = 0; frame[0] = 32;
    assert(nfsu2_lan_udp_decode(frame, (size_t)n, &v) == -1);
    assert(nfsu2_lan_udp_encode(frame, 16, 0, 0, 1, 1, payload, sizeof payload) == -1);
    puts("nfsu2_lan_frame: OK");
    return 0;
}
