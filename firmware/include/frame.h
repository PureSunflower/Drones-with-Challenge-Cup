#ifndef DRONES_FRAME_H
#define DRONES_FRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FRAME_SIZE = 10, FRAME_VERSION = 1, HOST_ID = 0 };
typedef enum { FRAME_HEARTBEAT = 1, FRAME_PING = 2, FRAME_PONG = 3 } FrameKind;

typedef struct {
    FrameKind kind;
    uint8_t source;
    uint8_t destination;
    uint16_t sequence;
} Frame;

typedef struct {
    uint8_t bytes[FRAME_SIZE];
    size_t used;
} FrameParser;

uint16_t frame_crc(const uint8_t *bytes, size_t length);
void frame_encode(const Frame *frame, uint8_t bytes[FRAME_SIZE]);
bool frame_decode(const uint8_t bytes[FRAME_SIZE], Frame *frame);
bool frame_feed(FrameParser *parser, uint8_t byte, Frame *frame);

#endif
