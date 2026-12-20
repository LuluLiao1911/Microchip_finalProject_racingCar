/* common/system.h  Common firmware API (owner: A, S1; spec: manual S1, section 6) */
#ifndef SYSTEM_H
#define SYSTEM_H
#include <stdint.h>
#include <stdio.h>

#define _XTAL_FREQ 32000000UL

#ifndef NODE_ID
#error "Define NODE_ID in the MPLAB X configuration (car1=1, car2=2, ctrl1=3, ctrl2=4, ref=5)"
#endif
#ifndef DEBUG
#define DEBUG 1
#endif

void     system_init(void);                          /* first line of every main() */
uint32_t millis(void);
uint16_t adc_read(uint8_t ch);                       /* ch 0-2 */
uint8_t  spi_xfer(uint8_t b);                        /* only call from the main loop (P4) */
void     uart_write(const uint8_t *buf, uint8_t n);  /* 64-byte transmit buffer, sent by the interrupt */
void     dbg_putc(char c);
int16_t  dbg_getc(void);                             /* returns -1 if there is no character */

#if DEBUG
#define dbg_printf(...) printf(__VA_ARGS__)
#else
#define dbg_printf(...) ((void)0)
#endif

/* Flags set by the ISR (only common/isr.c writes them) */
extern volatile uint8_t  g_nrf_irq, g_in1_edge, g_in2_edge;
extern volatile uint32_t g_in1_ms, g_in2_ms;

#endif
