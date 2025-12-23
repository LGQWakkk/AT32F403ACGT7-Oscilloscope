#include "serial.h"
// 20251222 Wakkk

static uint8_t debugTxBuffer[DEBUG_UART_TX_BUFFER_SIZE];

void slog(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf((char*)debugTxBuffer, sizeof(debugTxBuffer), fmt, args);
    va_end(args);
    debugUartTx(debugTxBuffer, strlen((char*)debugTxBuffer));
}

void slogDma(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf((char*)debugTxBuffer, sizeof(debugTxBuffer), fmt, args);
    va_end(args);
    debugUartTxDma(debugTxBuffer, strlen((char*)debugTxBuffer));
}

void debugUartTx(uint8_t *buffer, uint32_t len)
{
    for(uint32_t i = 0; i < len; i++){
        while(usart_flag_get(DEBUG_UART, USART_TDBE_FLAG) == RESET);
        usart_data_transmit(DEBUG_UART, debugTxBuffer[i]);
    }
}

void debugUartTxDma(uint8_t *buffer, uint16_t len)
{
	dma_channel_enable(DEBUG_UART_TX_DMA_CHANNEL, FALSE);
    wk_dma_channel_config(DEBUG_UART_TX_DMA_CHANNEL, (uint32_t)&DEBUG_UART->dt, (uint32_t)buffer, len);
    dma_channel_enable(DEBUG_UART_TX_DMA_CHANNEL, TRUE);
}
