#ifndef DRONES_BENCH_NODE_H
#define DRONES_BENCH_NODE_H

#include "frame.h"

typedef bool (*BenchSend)(void *context, const uint8_t *bytes, size_t length);

typedef struct {
    FrameParser parser;
    BenchSend send;
    void *context;
    uint32_t heartbeat_ms;
    uint32_t last_heartbeat_ms;
    uint32_t tx_failures;
    uint16_t sequence;
    uint8_t id;
} BenchNode;

bool bench_node_init(BenchNode *node, uint8_t id, uint32_t heartbeat_ms,
                     uint32_t now_ms, BenchSend send, void *context);
void bench_node_tick(BenchNode *node, uint32_t now_ms);
void bench_node_receive(BenchNode *node, const uint8_t *bytes, size_t length);

#endif
