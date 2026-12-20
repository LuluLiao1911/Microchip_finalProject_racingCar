/* common/isr.c  The only interrupt function in the whole project (owner: A, S1)
 * It may only set flags, accumulate counters and move UART buffer data; it never calls functions of other modules (P4).
 */
#include "system.h"
#include "system_priv.h"
#include "pins.h"

volatile uint32_t g_ms;
volatile uint8_t  g_nrf_irq, g_in1_edge, g_in2_edge;
volatile uint32_t g_in1_ms, g_in2_ms;

void __interrupt() isr(void)
{
    if (INTCONbits.TMR0IF) {
        TMR0L += TMR0_PRELOAD;
        INTCONbits.TMR0IF = 0;
        g_ms++;
    }
    if (INTCONbits.RBIF) {
        uint8_t irq = PIN_NRF_IRQ;          /* PORTB must be read to end the mismatch condition */
        INTCONbits.RBIF = 0;
        if (!irq) {
            g_nrf_irq = 1;
        }
    }
    if (INTCON3bits.INT1IF) {
        INTCON3bits.INT1IF = 0;
        g_in1_edge = 1;
        g_in1_ms = g_ms;
    }
    if (INTCON3bits.INT2IF) {
        INTCON3bits.INT2IF = 0;
        g_in2_edge = 1;
        g_in2_ms = g_ms;
    }
    if (PIR1bits.RCIF) {
        uint8_t c = RCREG;
        uint8_t head = g_rx_head;
        if (RCSTAbits.OERR) {
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
        }
        if ((uint8_t)(head - g_rx_tail) < UART_RX_SIZE) {
            g_rx_buf[head & (UART_RX_SIZE - 1)] = c;
            g_rx_head = (uint8_t)(head + 1);
        }
    }
    if (PIE1bits.TXIE && PIR1bits.TXIF) {
        uint8_t tail = g_tx_tail;
        if (tail != g_tx_head) {
            TXREG = g_tx_buf[tail & (UART_TX_SIZE - 1)];
            g_tx_tail = (uint8_t)(tail + 1);
        } else {
            PIE1bits.TXIE = 0;
        }
    }
}
