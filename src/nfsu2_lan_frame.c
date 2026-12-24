#include "nfsu2_lan_frame.h"
#include <string.h>

static void put_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint16_t get_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t get_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

int nfsu2_lan_udp_encode(uint8_t *out, size_t out_cap,
                         uint32_t src_ip, uint32_t dst_ip,
                         uint16_t src_port, uint16_t dst_port,
                         const uint8_t *payload, size_t payload_len)
{
    size_t total = NFSU2_LAN_FRAME_HEADER_SIZE + payload_len;

    if (!out || (!payload && payload_len != 0) ||
        payload_len > NFSU2_LAN_MAX_DATAGRAM || out_cap < total)
        return -1;

    out[0] = NFSU2_LAN_KIND_UDP;
    out[1] = out[2] = out[3] = 0;
    put_be32(out + 4, src_ip);
    put_be32(out + 8, dst_ip);
    put_be16(out + 12, src_port);
    put_be16(out + 14, dst_port);
    if (payload_len)
        memcpy(out + NFSU2_LAN_FRAME_HEADER_SIZE, payload, payload_len);
    return (int)total;
}

int nfsu2_lan_udp_decode(const uint8_t *frame, size_t frame_len,
                         nfsu2_lan_udp_view *out)
{
    size_t payload_len;

    if (!frame || !out || frame_len < NFSU2_LAN_FRAME_HEADER_SIZE ||
        frame_len > NFSU2_LAN_MAX_FRAME || frame[0] != NFSU2_LAN_KIND_UDP ||
        frame[1] != 0 || frame[2] != 0 || frame[3] != 0)
        return -1;

    payload_len = frame_len - NFSU2_LAN_FRAME_HEADER_SIZE;
    out->src_ip = get_be32(frame + 4);
    out->dst_ip = get_be32(frame + 8);
    out->src_port = get_be16(frame + 12);
    out->dst_port = get_be16(frame + 14);
    out->payload = frame + NFSU2_LAN_FRAME_HEADER_SIZE;
    out->payload_len = payload_len;
    return 0;
}
