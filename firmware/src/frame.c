#include "frame.h"

#include <string.h>

enum { SYNC_FIRST = 0xA5, SYNC_SECOND = 0x5A };

uint16_t frame_crc(const uint8_t *bytes, size_t length)
{
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)((uint16_t)bytes[i] << 8);
        for (unsigned bit = 0; bit < 8; ++bit) {
            uint16_t next = (uint16_t)(crc << 1);
            crc = (crc & 0x8000u) != 0u ? (uint16_t)(next ^ 0x1021u) : next;
        }
    }
    return crc;
}

static uint16_t read_le16(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

static void write_le16(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

void frame_encode(const Frame *frame, uint8_t bytes[FRAME_SIZE])
{
    bytes[0] = SYNC_FIRST;
    bytes[1] = SYNC_SECOND;
    bytes[2] = FRAME_VERSION;
    bytes[3] = (uint8_t)frame->kind;
    bytes[4] = frame->source;
    bytes[5] = frame->destination;
    write_le16(&bytes[6], frame->sequence);
    write_le16(&bytes[8], frame_crc(&bytes[2], 6));
}

bool frame_decode(const uint8_t bytes[FRAME_SIZE], Frame *frame)
{
    if (bytes[0] != SYNC_FIRST || bytes[1] != SYNC_SECOND ||
        bytes[2] != FRAME_VERSION || bytes[3] < FRAME_HEARTBEAT ||
        bytes[3] > FRAME_PONG || read_le16(&bytes[8]) != frame_crc(&bytes[2], 6)) {
        return false;
    }
    *frame = (Frame){(FrameKind)bytes[3], bytes[4], bytes[5], read_le16(&bytes[6])};
    return true;
}

bool frame_feed(FrameParser *parser, uint8_t byte, Frame *frame)
{
    if (parser->used == 0 && byte != SYNC_FIRST) {
        return false;
    }
    if (parser->used == 1 && byte != SYNC_SECOND) {
        parser->used = byte == SYNC_FIRST ? 1u : 0u;
        return false;
    }
    parser->bytes[parser->used++] = byte;
    if (parser->used < FRAME_SIZE) {
        return false;
    }
    if (frame_decode(parser->bytes, frame)) {
        parser->used = 0;
        return true;
    }

    /* A valid frame may begin inside a corrupted or truncated frame. */
    for (size_t start = 1; start + 1 < FRAME_SIZE; ++start) {
        if (parser->bytes[start] == SYNC_FIRST && parser->bytes[start + 1] == SYNC_SECOND) {
            parser->used = FRAME_SIZE - start;
            memmove(parser->bytes, &parser->bytes[start], parser->used);
            return false;
        }
    }
    parser->used = byte == SYNC_FIRST ? 1u : 0u;
    if (parser->used != 0u) {
        parser->bytes[0] = byte;
    }
    return false;
}
