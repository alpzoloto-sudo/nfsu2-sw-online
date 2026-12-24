#ifndef NFSU2_WS_FRAME_H
#define NFSU2_WS_FRAME_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NFSU2_WS_MAX_PAYLOAD 65535u
#define NFSU2_WS_MAX_FRAME (NFSU2_WS_MAX_PAYLOAD + 14u)

typedef struct nfsu2_ws_frame_view {
    uint8_t opcode;
    uint8_t fin;
    size_t payload_len;
    size_t consumed;
} nfsu2_ws_frame_view;

/*
 * Encode one RFC 6455 frame. Client-to-server frames MUST be masked:
 * pass mask_key (4 bytes) and masked=1. For server frames pass masked=0.
 * Returns encoded size, or -1 on invalid input/capacity.
 */
int nfsu2_ws_frame_encode(uint8_t *out, size_t out_cap,
                          uint8_t opcode, int fin,
                          const uint8_t *payload, size_t payload_len,
                          const uint8_t mask_key[4], int masked);

/*
 * Decode one complete frame into payload_out. Supports masked and unmasked
 * input. Returns 0 on success, -1 on malformed/incomplete/oversized input.
 * view->consumed permits callers to process additional frames in the buffer.
 */
int nfsu2_ws_frame_decode(const uint8_t *input, size_t input_len,
                          uint8_t *payload_out, size_t payload_cap,
                          nfsu2_ws_frame_view *view);

#ifdef __cplusplus
}
#endif
#endif
