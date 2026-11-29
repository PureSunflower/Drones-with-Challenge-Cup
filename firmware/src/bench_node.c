#include "bench_node.h"

bool bench_node_init(BenchNode *node, uint8_t id, uint32_t heartbeat_ms,
                     uint32_t now_ms, BenchSend send, void *context)
{
    if (id < 1u || id > 6u || heartbeat_ms == 0u || send == NULL) {
        return false;
    }
    *node = (BenchNode){.send = send, .context = context, .heartbeat_ms = heartbeat_ms,
                        .last_heartbeat_ms = now_ms, .id = id};
    return true;
}

static void send_frame(BenchNode *node, FrameKind kind, uint16_t sequence)
{
    const Frame frame = {kind, node->id, HOST_ID, sequence};
    uint8_t bytes[FRAME_SIZE];
    frame_encode(&frame, bytes);
    if (!node->send(node->context, bytes, sizeof bytes)) {
        ++node->tx_failures;
    }
}

void bench_node_tick(BenchNode *node, uint32_t now_ms)
{
    /* Unsigned subtraction handles the millisecond counter wrapping. */
    if ((uint32_t)(now_ms - node->last_heartbeat_ms) >= node->heartbeat_ms) {
        node->last_heartbeat_ms = now_ms;
        send_frame(node, FRAME_HEARTBEAT, ++node->sequence);
    }
}

void bench_node_receive(BenchNode *node, const uint8_t *bytes, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        Frame frame;
        if (frame_feed(&node->parser, bytes[i], &frame) && frame.kind == FRAME_PING &&
            frame.source == HOST_ID && frame.destination == node->id) {
            send_frame(node, FRAME_PONG, frame.sequence);
        }
    }
}
