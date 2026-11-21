/* common/system.h  共用韌體 API（負責人：A，S1，規格見手冊 S1 第 6 節） */
#ifndef SYSTEM_H
#define SYSTEM_H
#include <stdint.h>
#include <stdio.h>

#define _XTAL_FREQ 32000000UL

#ifndef NODE_ID
#error "請在 MPLAB X 的 configuration 定義 NODE_ID（car1=1、car2=2、ctrl1=3、ctrl2=4、ref=5）"
#endif
#ifndef DEBUG
#define DEBUG 1
#endif

void     system_init(void);                          /* 每個 main() 第一行 */
uint32_t millis(void);
uint16_t adc_read(uint8_t ch);                       /* ch 0–2 */
uint8_t  spi_xfer(uint8_t b);                        /* 只能在主迴圈呼叫（P4） */
void     uart_write(const uint8_t *buf, uint8_t n);  /* 64 bytes 傳送緩衝，由中斷送出 */
void     dbg_putc(char c);
int16_t  dbg_getc(void);                             /* 沒字回傳 -1 */

#if DEBUG
#define dbg_printf(...) printf(__VA_ARGS__)
#else
#define dbg_printf(...) ((void)0)
#endif

/* ISR 設的旗標（只有 common/isr.c 會寫） */
extern volatile uint8_t  g_nrf_irq, g_in1_edge, g_in2_edge;
extern volatile uint32_t g_in1_ms, g_in2_ms;

#endif
