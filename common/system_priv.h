/* common/system_priv.h  system.c 與 isr.c 的內部共用宣告，其他模組不要 include */
#ifndef SYSTEM_PRIV_H
#define SYSTEM_PRIV_H
#include <stdint.h>

#define TMR0_PRELOAD    6               /* 256 - 250 次 × 4 µs = 1 ms */

#define UART_TX_SIZE    64              /* 必須是 2 的次方 */
#define UART_RX_SIZE    16              /* 必須是 2 的次方 */

/* head、tail 是自由計數（不取餘數），用的時候才 & (SIZE - 1)；
 * 傳送：主迴圈寫 head、中斷寫 tail；接收：中斷寫 head、主迴圈寫 tail */
extern volatile uint32_t g_ms;
extern volatile uint8_t  g_tx_buf[UART_TX_SIZE], g_tx_head, g_tx_tail;
extern volatile uint8_t  g_rx_buf[UART_RX_SIZE], g_rx_head, g_rx_tail;

#endif
