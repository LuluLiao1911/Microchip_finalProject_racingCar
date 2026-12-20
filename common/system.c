/* common/system.c  Clock, pin defaults, Timer0, UART, ADC, SPI (owner: A, S1)
 * Pin directions are the same on all five nodes; pins a node does not use stay as low outputs.
 */
#include "system.h"
#include "system_priv.h"
#include "pins.h"
#include "protocol.h"

#define UART_SPBRG      832             /* BRG16=1, BRGH=1: 32 MHz / (4 * 833) ~= 9600 */
#define ADC_MAX_CH      2

/* Pin 24 (RC5) of H1-C, the core board of car 2, is damaged, so MOSI uses pin 5 (RA3) with software SPI instead.
 * NODE_ID=2 uses pin 5 automatically; the other nodes use hardware SPI on pin 24.
 * When using another core board as car 2, add MOSI_PIN5=0 to the project. */
#ifndef MOSI_PIN5
#if NODE_ID == NODE_CAR2
#define MOSI_PIN5       1
#else
#define MOSI_PIN5       0
#endif
#endif
#define SOFT_SPI_HALF_US 4              /* extra us to wait per half SCK in software SPI: the level shifter rises slowly */

volatile uint8_t g_tx_buf[UART_TX_SIZE], g_tx_head, g_tx_tail;
volatile uint8_t g_rx_buf[UART_RX_SIZE], g_rx_head, g_rx_tail;

void system_init(void)
{
    uint8_t dummy;

    INTCONbits.GIE = 0;

    OSCCON = 0x70;                      /* IRCF=111: 8 MHz, internal oscillator */
    OSCTUNEbits.PLLEN = 1;              /* x 4 = 32 MHz */
    __delay_ms(5);                      /* wait for the PLL to lock */

    ADCON1 = 0x0C;                      /* only AN0-AN2 are analog */
    CMCON  = 0x07;                      /* comparators off, all RA pins digital */

    LATA = 0; LATB = 0; LATC = 0; LATD = 0; LATE = 0;
    PIN_NRF_CSN = 1;                    /* drive high before enabling SPI */
    PIN_RFID_SS = 1;
#if MOSI_PIN5
    TRISA = 0xD7;                       /* RA5 status LED and RA3 MOSI are outputs, the rest are inputs */
#else
    TRISA = 0xDF;                       /* RA5 status LED is an output, the rest are inputs (AN0-AN2 analog) */
#endif
    TRISB = 0x1E;                       /* RB1-RB4 inputs; RB0 and RB5-RB7 outputs */
#if MOSI_PIN5
    TRISC = 0xF0;                       /* RC4 MISO, RC5 (damaged, unused), RC6 TX, RC7 RX inputs, the rest outputs */
#else
    TRISC = 0xD0;                       /* RC4 MISO, RC6 TX, RC7 RX inputs, the rest outputs */
#endif
    TRISD = 0x00;
    TRISE = 0x00;

    ADCON0 = 0x01;                      /* AN0, ADC on */
    ADCON2 = 0x92;                      /* right justified, 4 Tad, Fosc/32 */

    BAUDCON = 0x08;                     /* BRG16 */
    TXSTA   = 0x24;                     /* TXEN, BRGH */
    RCSTA   = 0x90;                     /* SPEN, CREN */
    SPBRGH  = (uint8_t)(UART_SPBRG >> 8);
    SPBRG   = (uint8_t)(UART_SPBRG & 0xFF);

#if MOSI_PIN5
    SSPCON1 = 0x00;                     /* hardware SPI off, RC3 and RC4 are ordinary pins */
#else
    SSPSTAT = 0x40;                     /* SPI mode 0 */
    SSPCON1 = 0x22;                     /* enabled, Fosc/64 = 500 kHz */
#endif

    RCONbits.IPEN = 0;
    INTCON2 = 0x00;                     /* RBPU=0 enables the pull-ups; INT0/1/2 on falling edge */
    INTCON3 = 0x18;                     /* INT1IE, INT2IE */

    TMR0L = TMR0_PRELOAD;
    T0CON = 0xC4;                       /* on, 8-bit, internal clock, 1:32 prescaler */

    dummy = PORTB;                      /* end the RB change mismatch condition before clearing the flag */
    (void)dummy;
    INTCONbits.RBIF = 0;
    INTCONbits.TMR0IF = 0;
    INTCON3bits.INT1IF = 0;
    INTCON3bits.INT2IF = 0;
    dummy = RCREG;
    dummy = RCREG;
    (void)dummy;
    PIE1bits.RCIE = 1;
    PIE1bits.TXIE = 0;

    INTCON = 0xE8;                      /* GIE, PEIE, TMR0IE, RBIE */
}

uint32_t millis(void)
{
    uint32_t t;
    uint8_t gie = INTCONbits.GIE;

    do {
        INTCONbits.GIE = 0;
    } while (INTCONbits.GIE);
    t = g_ms;
    if (gie) {
        INTCONbits.GIE = 1;
    }
    return t;
}

uint16_t adc_read(uint8_t ch)
{
    static uint8_t last_ch = 0xFF;
    uint8_t ctl;

    if (ch > ADC_MAX_CH) {
        return 0;
    }
    ctl = (uint8_t)((ch << 2) | 0x01);
    if (ch != last_ch) {
        ADCON0 = ctl;
        last_ch = ch;
        __delay_us(5);                  /* let the sampling capacitor charge after switching channels */
    }
    ADCON0 = (uint8_t)(ctl | 0x02);     /* GO */
    while (ADCON0bits.GO) {
    }
    return (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);
}

#if MOSI_PIN5
uint8_t spi_xfer(uint8_t b)             /* software SPI: mode 0, MSB first */
{
    uint8_t i;

    for (i = 0; i < 8; i++) {
        if (b & 0x80) {
            PIN_SPI_MOSI_PIN5 = 1;
        } else {
            PIN_SPI_MOSI_PIN5 = 0;
        }
        b = (uint8_t)(b << 1);
        __delay_us(SOFT_SPI_HALF_US);
        PIN_SPI_SCK = 1;
        __delay_us(SOFT_SPI_HALF_US);
        if (PIN_SPI_MISO) {
            b |= 1;
        }
        PIN_SPI_SCK = 0;
    }
    return b;
}
#else
uint8_t spi_xfer(uint8_t b)
{
    SSPBUF = b;
    while (!SSPSTATbits.BF) {
    }
    return SSPBUF;
}
#endif

void uart_write(const uint8_t *buf, uint8_t n)
{
    uint8_t head = g_tx_head;

    if (n == 0 || n > UART_TX_SIZE - (uint8_t)(head - g_tx_tail)) {
        return;                         /* if it does not fit, drop the whole packet; never send part of one */
    }
    while (n--) {
        g_tx_buf[head & (UART_TX_SIZE - 1)] = *buf++;
        head++;
    }
    g_tx_head = head;
    PIE1bits.TXIE = 1;
}

void dbg_putc(char c)
{
    uint8_t head = g_tx_head;

    if ((uint8_t)(head - g_tx_tail) >= UART_TX_SIZE) {
        return;
    }
    g_tx_buf[head & (UART_TX_SIZE - 1)] = (uint8_t)c;
    g_tx_head = (uint8_t)(head + 1);
    PIE1bits.TXIE = 1;
}

int16_t dbg_getc(void)
{
    uint8_t tail = g_rx_tail;
    uint8_t c;

    if (tail == g_rx_head) {
        return -1;
    }
    c = g_rx_buf[tail & (UART_RX_SIZE - 1)];
    g_rx_tail = (uint8_t)(tail + 1);
    return c;
}

void putch(char c)                      /* XC8's printf outputs through here */
{
    if (c == '\n') {
        dbg_putc('\r');
    }
    dbg_putc(c);
}
