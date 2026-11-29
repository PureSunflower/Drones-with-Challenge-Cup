#include "bench_node.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t ping[] = {0xA5, 0x5A, 1, 2, 0, 1, 0x34, 0x12, 0x21, 0xC3};
static const uint8_t pong[] = {0xA5, 0x5A, 1, 3, 1, 0, 0x34, 0x12, 0xF4, 0x28};
static const uint8_t heartbeat[] = {0xA5, 0x5A, 1, 1, 1, 0, 1, 0, 0x64, 0xA4};

typedef struct {
    unsigned count;
    bool fail;
    uint8_t bytes[FRAME_SIZE];
} Capture;

static bool capture(void *context, const uint8_t *bytes, size_t length)
{
    Capture *output = context;
    assert(length == FRAME_SIZE);
    memcpy(output->bytes, bytes, length);
    ++output->count;
    return !output->fail;
}

static void test_codec(void)
{
    const uint8_t reference[] = "123456789";
    assert(frame_crc(reference, sizeof reference - 1) == 0x29B1);
    Frame decoded;
    assert(frame_decode(ping, &decoded));
    assert(decoded.kind == FRAME_PING && decoded.source == 0 &&
           decoded.destination == 1 && decoded.sequence == 0x1234);
    uint8_t encoded[FRAME_SIZE];
    frame_encode(&decoded, encoded);
    assert(memcmp(encoded, ping, sizeof ping) == 0);
    encoded[9] ^= 1;
    assert(!frame_decode(encoded, &decoded));
}

static void test_receive(void)
{
    Capture output = {0};
    BenchNode node;
    assert(bench_node_init(&node, 1, 1000, 0, capture, &output));

    /* Noise and a truncated message before the valid request. */
    const uint8_t noise[] = {0x77, 0xA5, 0xA5, 0x5A, 1};
    bench_node_receive(&node, noise, sizeof noise);
    bench_node_receive(&node, ping, 4);
    assert(output.count == 0);
    bench_node_receive(&node, &ping[4], sizeof ping - 4);
    assert(output.count == 1 && memcmp(output.bytes, pong, sizeof pong) == 0);

    uint8_t invalid[FRAME_SIZE];
    memcpy(invalid, ping, sizeof invalid);
    invalid[9] ^= 1;
    bench_node_receive(&node, invalid, sizeof invalid);
    const Frame wrong_destination = {FRAME_PING, HOST_ID, 2, 10};
    frame_encode(&wrong_destination, invalid);
    bench_node_receive(&node, invalid, sizeof invalid);
    const Frame wrong_source = {FRAME_PING, 2, 1, 10};
    frame_encode(&wrong_source, invalid);
    bench_node_receive(&node, invalid, sizeof invalid);
    bench_node_receive(&node, pong, sizeof pong);
    assert(output.count == 1);

    uint8_t pair[2 * FRAME_SIZE];
    memcpy(pair, ping, sizeof ping);
    memcpy(&pair[FRAME_SIZE], ping, sizeof ping);
    bench_node_receive(&node, pair, sizeof pair);
    assert(output.count == 3);
}

static void test_tick(void)
{
    Capture output = {0};
    BenchNode node;
    assert(!bench_node_init(&node, 0, 1000, 0, capture, &output));
    assert(bench_node_init(&node, 1, 1000, UINT32_MAX - 999u, capture, &output));
    bench_node_tick(&node, UINT32_MAX);
    assert(output.count == 0);
    bench_node_tick(&node, 0);
    assert(output.count == 1 && memcmp(output.bytes, heartbeat, sizeof heartbeat) == 0);
    bench_node_tick(&node, 0);
    assert(output.count == 1);
    output.fail = true;
    node.sequence = UINT16_MAX;
    bench_node_tick(&node, 1000);
    assert(output.count == 2 && node.tx_failures == 1 && node.sequence == 0);
}

int main(void)
{
    test_codec();
    test_receive();
    test_tick();
    puts("PASS: codec, stream recovery, request/reply, heartbeat, wraparound and TX failure");
    return 0;
}
