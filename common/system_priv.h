/* common/system_priv.h  Internal declarations shared by system.c and isr.c; other modules must not include this */
#ifndef SYSTEM_PRIV_H
#define SYSTEM_PRIV_H
#include <stdint.h>

#define TMR0_PRELOAD    6               /* 256 - 250 counts * 4 us = 1 ms */

#define UART_TX_SIZE    64              /* must be a power of 2 */
#define UART_RX_SIZE    16              /* must be a power of 2 */

/* head and tail are free-running counters (no modulo); & (SIZE - 1) is only applied when they are used;
 * transmit: main loop writes head, interrupt writes tail; receive: interrupt writes head, main loop writes tail */
extern volatile uint32_t g_ms;
extern volatile uint8_t  g_tx_buf[UART_TX_SIZE], g_tx_head, g_tx_tail;
extern volatile uint8_t  g_rx_buf[UART_RX_SIZE], g_rx_head, g_rx_tail;

#endif
