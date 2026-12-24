#include "nfsu2_ws_frame.h"

static void put_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static void put_be64(uint8_t *p, uint64_t v)
{
    unsigned i;
    for (i = 0; i < 8; ++i)
        p[i] = (uint8_t)(v >> (56u - 8u * i));
}

static uint16_t get_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint64_t get_be64(const uint8_t *p)
{
    uint64_t v = 0;
    unsigned i;
    for (i = 0; i < 8; ++i)
        v = (v << 8) | p[i];
    return v;
}

static int valid_opcode(uint8_t opcode)
{
    return opcode == 0 || opcode == 1 || opcode == 2 ||
           opcode == 8 || opcode == 9 || opcode == 10;
}

int nfsu2_ws_frame_encode(uint8_t *out, size_t out_cap,
                          uint8_t opcode, int fin,
                          const uint8_t *payload, size_t payload_len,
                          const uint8_t mask_key[4], int masked)
{
    size_t hlen, total, i;
    uint8_t b1;

    if (!out || (!payload && payload_len) || !valid_opcode(opcode) ||
        payload_len > NFSU2_WS_MAX_PAYLOAD)
        return -1;
    if (masked && !mask_key)
        return -1;
    if (opcode >= 8 && (!fin || payload_len > 125))
        return -1;

    hlen = 2 + (payload_len < 126 ? 0 : payload_len <= 65535 ? 2 : 8) +
           (masked ? 4 : 0);
    total = hlen + payload_len;
    if (out_cap < total)
        return -1;

    b1 = (uint8_t)(opcode | (fin ? 0x80 : 0));
    out[0] = b1;
    if (payload_len < 126) {
        out[1] = (uint8_t)((masked ? 0x80 : 0) | payload_len);
    } else if (payload_len <= 65535) {
        out[1] = (uint8_t)((masked ? 0x80 : 0) | 126);
        put_be16(out + 2, (uint16_t)payload_len);
    } else {
        out[1] = (uint8_t)((masked ? 0x80 : 0) | 127);
        put_be64(out + 2, (uint64_t)payload_len);
    }

    {
        size_t pos = 2 + (payload_len < 126 ? 0 : payload_len <= 65535 ? 2 : 8);
        if (masked) {
            for (i = 0; i < 4; ++i)
                out[pos + i] = mask_key[i];
            pos += 4;
        }
        for (i = 0; i < payload_len; ++i)
            out[pos + i] = masked ? (uint8_t)(payload[i] ^ mask_key[i & 3]) : payload[i];
    }
    return (int)total;
}

int nfsu2_ws_frame_decode(const uint8_t *input, size_t input_len,
                          uint8_t *payload_out, size_t payload_cap,
                          nfsu2_ws_frame_view *view)
{
    uint8_t b0, b1, opcode, masked;
    uint64_t len64;
    size_t pos = 2, payload_len, i;
    const uint8_t *mask = NULL;

    if (!input || !view || input_len < 2)
        return -1;

    b0 = input[0];
    b1 = input[1];
    opcode = b0 & 0x0f;
    masked = (uint8_t)(b1 >> 7);

    if ((b0 & 0x70) != 0 || !valid_opcode(opcode))
        return -1;

    len64 = b1 & 0x7f;
    if (len64 == 126) {
        if (input_len < pos + 2) return -1;
        len64 = get_be16(input + pos);
        pos += 2;
        if (len64 < 126) return -1; /* non-minimal encoding */
    } else if (len64 == 127) {
        if (input_len < pos + 8) return -1;
        len64 = get_be64(input + pos);
        pos += 8;
        if ((len64 >> 63) || len64 <= 65535) return -1;
    }

    if (len64 > NFSU2_WS_MAX_PAYLOAD)
        return -1;
    payload_len = (size_t)len64;

    if (opcode >= 8 && (!(b0 & 0x80) || payload_len > 125))
        return -1;
    if (masked) {
        if (input_len < pos + 4) return -1;
        mask = input + pos;
        pos += 4;
    }
    if (input_len < pos + payload_len || payload_cap < payload_len ||
        (!payload_out && payload_len))
        return -1;

    for (i = 0; i < payload_len; ++i)
        payload_out[i] = masked ? (uint8_t)(input[pos + i] ^ mask[i & 3]) : input[pos + i];

    view->opcode = opcode;
    view->fin = (uint8_t)((b0 >> 7) & 1);
    view->payload_len = payload_len;
    view->consumed = pos + payload_len;
    return 0;
}
