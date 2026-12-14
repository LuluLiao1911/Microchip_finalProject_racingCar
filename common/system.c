/* common/system.c  時脈、腳位預設、Timer0、UART、ADC、SPI（負責人：A，S1）
 * 五個節點的腳位方向相同；各節點用不到的腳位保持輸出低電位。
 */
#include "system.h"
#include "system_priv.h"
#include "pins.h"
#include "protocol.h"

#define UART_SPBRG      832             /* BRG16=1、BRGH=1：32 MHz / (4 × 833) ≈ 9600 */
#define ADC_MAX_CH      2

/* 車 2 的核心板 H1-C 第 24 腳（RC5）損壞，MOSI 改用第 5 腳（RA3）和軟體 SPI。
 * NODE_ID=2 自動使用第 5 腳，其他節點用第 24 腳的硬體 SPI。
 * 用其他核心板當車 2 時，專案加 MOSI_PIN5=0。 */
#ifndef MOSI_PIN5
#if NODE_ID == NODE_CAR2
#define MOSI_PIN5       1
#else
#define MOSI_PIN5       0
#endif
#endif
#define SOFT_SPI_HALF_US 4              /* 軟體 SPI 每半個 SCK 多等的 µs：電平轉換板上升較慢 */

volatile uint8_t g_tx_buf[UART_TX_SIZE], g_tx_head, g_tx_tail;
volatile uint8_t g_rx_buf[UART_RX_SIZE], g_rx_head, g_rx_tail;

void system_init(void)
{
    uint8_t dummy;

    INTCONbits.GIE = 0;

    OSCCON = 0x70;                      /* IRCF=111：8 MHz，內部振盪器 */
    OSCTUNEbits.PLLEN = 1;              /* × 4 = 32 MHz */
    __delay_ms(5);                      /* 等 PLL 鎖定 */

    ADCON1 = 0x0C;                      /* 只有 AN0–AN2 是類比 */
    CMCON  = 0x07;                      /* 比較器關閉，RA 腳全部當數位 */

    LATA = 0; LATB = 0; LATC = 0; LATD = 0; LATE = 0;
    PIN_NRF_CSN = 1;                    /* 先拉高，再開 SPI */
    PIN_RFID_SS = 1;
#if MOSI_PIN5
    TRISA = 0xD7;                       /* RA5 狀態燈、RA3 MOSI 輸出，其餘輸入 */
#else
    TRISA = 0xDF;                       /* RA5 狀態燈輸出，其餘輸入（AN0–AN2 類比） */
#endif
    TRISB = 0x1E;                       /* RB1–RB4 輸入；RB0、RB5–RB7 輸出 */
#if MOSI_PIN5
    TRISC = 0xF0;                       /* RC4 MISO、RC5（損壞不用）、RC6 TX、RC7 RX 輸入，其餘輸出 */
#else
    TRISC = 0xD0;                       /* RC4 MISO、RC6 TX、RC7 RX 輸入，其餘輸出 */
#endif
    TRISD = 0x00;
    TRISE = 0x00;

    ADCON0 = 0x01;                      /* AN0、ADC 開啟 */
    ADCON2 = 0x92;                      /* 右對齊、4 Tad、Fosc/32 */

    BAUDCON = 0x08;                     /* BRG16 */
    TXSTA   = 0x24;                     /* TXEN、BRGH */
    RCSTA   = 0x90;                     /* SPEN、CREN */
    SPBRGH  = (uint8_t)(UART_SPBRG >> 8);
    SPBRG   = (uint8_t)(UART_SPBRG & 0xFF);

#if MOSI_PIN5
    SSPCON1 = 0x00;                     /* 關閉硬體 SPI，RC3、RC4 當一般腳 */
#else
    SSPSTAT = 0x40;                     /* SPI mode 0 */
    SSPCON1 = 0x22;                     /* 啟用，Fosc/64 = 500 kHz */
#endif

    RCONbits.IPEN = 0;
    INTCON2 = 0x00;                     /* RBPU=0 開上拉；INT0/1/2 下降緣 */
    INTCON3 = 0x18;                     /* INT1IE、INT2IE */

    TMR0L = TMR0_PRELOAD;
    T0CON = 0xC4;                       /* 開啟、8 位元、內部時脈、預除 1:32 */

    dummy = PORTB;                      /* 結束 RB 變化的不一致狀態再清旗標 */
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

    INTCON = 0xE8;                      /* GIE、PEIE、TMR0IE、RBIE */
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
        __delay_us(5);                  /* 換通道後讓取樣電容先充電 */
    }
    ADCON0 = (uint8_t)(ctl | 0x02);     /* GO */
    while (ADCON0bits.GO) {
    }
    return (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);
}

#if MOSI_PIN5
uint8_t spi_xfer(uint8_t b)             /* 軟體 SPI：mode 0、高位元先送 */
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
        return;                         /* 放不下就整包丟掉，不送半包 */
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

void putch(char c)                      /* XC8 的 printf 由這裡輸出 */
{
    if (c == '\n') {
        dbg_putc('\r');
    }
    dbg_putc(c);
}
