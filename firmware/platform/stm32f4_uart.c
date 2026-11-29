#include "stm32f4_uart.h"

static bool uart_send(void *context, const uint8_t *bytes, size_t length)
{
    Stm32Bench *bench = context;
    return HAL_UART_Transmit(bench->uart, bytes, (uint16_t)length,
                             bench->tx_timeout_ms) == HAL_OK;
}

bool stm32_bench_init(Stm32Bench *bench, UART_HandleTypeDef *uart, uint8_t node_id,
                      uint32_t heartbeat_ms, uint32_t tx_timeout_ms)
{
    if (uart == NULL || tx_timeout_ms == 0u || tx_timeout_ms == HAL_MAX_DELAY) {
        return false;
    }
    *bench = (Stm32Bench){.uart = uart, .tx_timeout_ms = tx_timeout_ms};
    return bench_node_init(&bench->node, node_id, heartbeat_ms,
                           HAL_GetTick(), uart_send, bench);
}

void stm32_bench_poll(Stm32Bench *bench)
{
    for (unsigned int count = 0; count < FRAME_SIZE; ++count) {
        uint8_t byte;
        HAL_StatusTypeDef result = HAL_UART_Receive(bench->uart, &byte, 1, 0);
        if (result != HAL_OK) {
            if (result != HAL_TIMEOUT && result != HAL_BUSY) {
                ++bench->rx_errors;
                bench->node.parser.used = 0;
            }
            break;
        }
        bench_node_receive(&bench->node, &byte, 1);
    }
    bench_node_tick(&bench->node, HAL_GetTick());
}
