#ifndef NFSU2_LAN_FRAME_H
#define NFSU2_LAN_FRAME_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NFSU2_LAN_KIND_UDP 1u
#define NFSU2_LAN_FRAME_HEADER_SIZE 16u
#define NFSU2_LAN_MAX_DATAGRAM 1472u
#define NFSU2_LAN_MAX_FRAME (NFSU2_LAN_FRAME_HEADER_SIZE + NFSU2_LAN_MAX_DATAGRAM)

typedef struct nfsu2_lan_udp_view {
    uint32_t src_ip;        /* host byte order: a.b.c.d = a<<24 | b<<16 | c<<8 | d */
    uint32_t dst_ip;        /* host byte order; 0xffffffff is broadcast */
    uint16_t src_port;      /* host byte order */
    uint16_t dst_port;      /* host byte order */
    const uint8_t *payload; /* points into the input frame */
    size_t payload_len;
} nfsu2_lan_udp_view;

/* Returns encoded frame length, or -1 for invalid arguments/capacity. */
int nfsu2_lan_udp_encode(uint8_t *out, size_t out_cap,
                         uint32_t src_ip, uint32_t dst_ip,
                         uint16_t src_port, uint16_t dst_port,
                         const uint8_t *payload, size_t payload_len);

/* Returns 0 on success, -1 for a malformed or unsupported frame. */
int nfsu2_lan_udp_decode(const uint8_t *frame, size_t frame_len,
                         nfsu2_lan_udp_view *out);

#ifdef __cplusplus
}
#endif
#endif
