/* common/pins.h  The single source of truth for pins (P1)
 * Owner: A (S1). Pin changes must follow the P2 process, and the manual's "standard connectors" and J connector descriptions must be updated too.
 * Usage: write outputs through PIN_xxx (LAT) and read inputs through PIN_xxx (PORT); directions are all set in system_init() (same on all five nodes).
 */
#ifndef PINS_H
#define PINS_H
#include <xc.h>

/* ---- All nodes ---- */
#define PIN_LED_STATUS      LATAbits.LATA5      /* RA5, DIP 7, status LED */
#define PIN_NRF_CSN         LATDbits.LATD1      /* RD1, DIP 20, J2-6 */
#define PIN_NRF_CE          LATCbits.LATC0      /* RC0, DIP 15, J2-7 */
#define PIN_NRF_IRQ         PORTBbits.RB4       /* RB4, DIP 37, J2-8, RB change interrupt (TTL input), active low */
#define PIN_RFID_SS         LATDbits.LATD0      /* RD0, DIP 19, J2-9; held high on non-car nodes */
#define PIN_SPI_SCK         LATCbits.LATC3      /* RC3, DIP 18, J2-3, driven by the MSSP, do not write directly */
#define PIN_SPI_MOSI        LATCbits.LATC5      /* RC5, DIP 24, J2-4, driven by the MSSP */
#define PIN_SPI_MOSI_PIN5   LATAbits.LATA3      /* RA3, DIP 5, only used by H1-C of car 2 (software SPI, see system.c) */
#define PIN_SPI_MISO        PORTCbits.RC4       /* RC4, DIP 23, J2-5, input */
#define PIN_UART_TX         LATCbits.LATC6      /* RC6, DIP 25, J6-2, driven by the EUSART */
#define PIN_UART_RX         PORTCbits.RC7       /* RC7, DIP 26, J6-3, input */

/* ---- J3: car (TB6612FNG motor driver) ---- */
#define PIN_AIN1            LATDbits.LATD2      /* J3-3 */
#define PIN_AIN2            LATDbits.LATD3      /* J3-4 */
#define PIN_BIN1            LATDbits.LATD4      /* J3-5 */
#define PIN_BIN2            LATDbits.LATD5      /* J3-6 */
#define PIN_STBY            LATDbits.LATD6      /* J3-7 */
#define PIN_PWMA            LATCbits.LATC2      /* RC2/CCP1, DIP 17, J3-9, PWM is set up by drive.c */
#define PIN_PWMB            LATCbits.LATC1      /* RC1/CCP2, DIP 16, J3-10 */

/* ---- J3: referee (LCD1602, 4-bit) ---- */
#define PIN_LCD_RS          LATDbits.LATD2      /* J3-3 */
#define PIN_LCD_E           LATDbits.LATD3      /* J3-4 */
#define PIN_LCD_D4          LATDbits.LATD4      /* J3-5 */
#define PIN_LCD_D5          LATDbits.LATD5      /* J3-6 */
#define PIN_LCD_D6          LATDbits.LATD6      /* J3-7 */
#define PIN_LCD_D7          LATDbits.LATD7      /* J3-8 */

/* ---- J4: inputs (internal pull-ups, pressed = 0) ---- */
#define PIN_IN1             PORTBbits.RB1       /* J4-6, INT1 */
#define PIN_IN2             PORTBbits.RB2       /* J4-7, INT2 */
#define PIN_IN3             PORTBbits.RB3       /* J4-8 */
#define ADC_CH_AN0          0                   /* J4-3: handset joystick VRx (axis mapping is decided by input.c) */
#define ADC_CH_AN1          1                   /* J4-4: handset joystick VRy */
#define ADC_CH_AN2          2                   /* J4-5: car battery voltage divider */

/* ---- J5: outputs ---- */
#define PIN_OUT1            LATEbits.LATE0      /* J5-3: car/handset RGB red; referee red light 1 */
#define PIN_OUT2            LATEbits.LATE1      /* J5-4: RGB green; red light 2 */
#define PIN_OUT3            LATEbits.LATE2      /* J5-5: RGB blue; red light 3 */
#define PIN_OUT4            LATBbits.LATB0      /* J5-6: handset buzzer (through an S8050); referee green light; not connected on the car */

/* ---- Wiring check: the 27 signal pins on J2-J6, used by the pin scan in test/core ----
 * X(name, LAT bit, TRIS bit, kind); for pins of kind PINKIND_SPI or PINKIND_UART, that module must be turned off before scanning.
 * The LAT bits of input pins are only used to drive them temporarily. When adding or changing pins, update this table together with the PIN_xxx above.
 */
#define PINKIND_IO          0
#define PINKIND_SPI         1
#define PINKIND_UART        2
#define PIN_SCAN_LIST(X) \
    X("J2-3 SCK RC3",     PIN_SPI_SCK,       TRISCbits.TRISC3, PINKIND_SPI)  \
    X("J2-4 MOSI RC5",    PIN_SPI_MOSI,      TRISCbits.TRISC5, PINKIND_SPI)  \
    X("J2-5 MISO RC4",    LATCbits.LATC4,    TRISCbits.TRISC4, PINKIND_SPI)  \
    X("J2-6 CSN RD1",     PIN_NRF_CSN,       TRISDbits.TRISD1, PINKIND_IO)   \
    X("J2-7 CE RC0",      PIN_NRF_CE,        TRISCbits.TRISC0, PINKIND_IO)   \
    X("J2-8 IRQ RB4",     LATBbits.LATB4,    TRISBbits.TRISB4, PINKIND_IO)   \
    X("J2-9 RFID_SS RD0", PIN_RFID_SS,       TRISDbits.TRISD0, PINKIND_IO)   \
    X("J3-3 RD2",         PIN_AIN1,          TRISDbits.TRISD2, PINKIND_IO)   \
    X("J3-4 RD3",         PIN_AIN2,          TRISDbits.TRISD3, PINKIND_IO)   \
    X("J3-5 RD4",         PIN_BIN1,          TRISDbits.TRISD4, PINKIND_IO)   \
    X("J3-6 RD5",         PIN_BIN2,          TRISDbits.TRISD5, PINKIND_IO)   \
    X("J3-7 RD6",         PIN_STBY,          TRISDbits.TRISD6, PINKIND_IO)   \
    X("J3-8 RD7",         PIN_LCD_D7,        TRISDbits.TRISD7, PINKIND_IO)   \
    X("J3-9 CCP1 RC2",    PIN_PWMA,          TRISCbits.TRISC2, PINKIND_IO)   \
    X("J3-10 CCP2 RC1",   PIN_PWMB,          TRISCbits.TRISC1, PINKIND_IO)   \
    X("J4-3 AN0 RA0",     LATAbits.LATA0,    TRISAbits.TRISA0, PINKIND_IO)   \
    X("J4-4 AN1 RA1",     LATAbits.LATA1,    TRISAbits.TRISA1, PINKIND_IO)   \
    X("J4-5 AN2 RA2",     LATAbits.LATA2,    TRISAbits.TRISA2, PINKIND_IO)   \
    X("J4-6 IN1 RB1",     LATBbits.LATB1,    TRISBbits.TRISB1, PINKIND_IO)   \
    X("J4-7 IN2 RB2",     LATBbits.LATB2,    TRISBbits.TRISB2, PINKIND_IO)   \
    X("J4-8 IN3 RB3",     LATBbits.LATB3,    TRISBbits.TRISB3, PINKIND_IO)   \
    X("J5-3 OUT1 RE0",    PIN_OUT1,          TRISEbits.TRISE0, PINKIND_IO)   \
    X("J5-4 OUT2 RE1",    PIN_OUT2,          TRISEbits.TRISE1, PINKIND_IO)   \
    X("J5-5 OUT3 RE2",    PIN_OUT3,          TRISEbits.TRISE2, PINKIND_IO)   \
    X("J5-6 OUT4 RB0",    PIN_OUT4,          TRISBbits.TRISB0, PINKIND_IO)   \
    X("J6-2 TX RC6",      PIN_UART_TX,       TRISCbits.TRISC6, PINKIND_UART) \
    X("J6-3 RX RC7",      LATCbits.LATC7,    TRISCbits.TRISC7, PINKIND_UART)

#endif
