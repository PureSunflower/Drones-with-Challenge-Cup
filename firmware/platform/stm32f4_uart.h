#ifndef DRONES_STM32F4_UART_H
#define DRONES_STM32F4_UART_H

#include "stm32f4xx_hal.h"
#include "bench_node.h"

typedef struct {
    UART_HandleTypeDef *uart;
    BenchNode node;
    uint32_t tx_timeout_ms;
    uint32_t rx_errors;
} Stm32Bench;

bool stm32_bench_init(Stm32Bench *bench, UART_HandleTypeDef *uart, uint8_t node_id,
                      uint32_t heartbeat_ms, uint32_t tx_timeout_ms);
void stm32_bench_poll(Stm32Bench *bench);

#endif
