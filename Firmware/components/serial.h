#pragma once
// 20251222 Wakkk
#include "system.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define DEBUG_UART_TX_BUFFER_SIZE 128
#define DEBUG_UART_RX_BUFFER_SIZE 128
#define DEBUG_UART USART1
#define DEBUG_UART_TX_DMA_CHANNEL DMA1_CHANNEL4

void slog(const char *fmt, ...);
void slogDma(const char *fmt, ...);
void debugUartTx(uint8_t *buffer, uint32_t len);
void debugUartTxDma(uint8_t *buffer, uint16_t len);
