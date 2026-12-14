/* common/pins.h  腳位的唯一正本（P1）
 * 負責人：A（S1）。改腳位要走 P2 流程，並同步更新手冊「標準接頭」與 J 接頭說明。
 * 用法：寫輸出用 PIN_xxx（LAT），讀輸入用 PIN_xxx（PORT），方向在 system_init() 統一設定（五個節點相同）。
 */
#ifndef PINS_H
#define PINS_H
#include <xc.h>

/* ---- 全部節點 ---- */
#define PIN_LED_STATUS      LATAbits.LATA5      /* RA5，DIP 7，狀態燈 */
#define PIN_NRF_CSN         LATDbits.LATD1      /* RD1，DIP 20，J2-6 */
#define PIN_NRF_CE          LATCbits.LATC0      /* RC0，DIP 15，J2-7 */
#define PIN_NRF_IRQ         PORTBbits.RB4       /* RB4，DIP 37，J2-8，RB 變化中斷（TTL 輸入），低電位有效 */
#define PIN_RFID_SS         LATDbits.LATD0      /* RD0，DIP 19，J2-9；非車節點保持高電位 */
#define PIN_SPI_SCK         LATCbits.LATC3      /* RC3，DIP 18，J2-3，MSSP 驅動，不要直接寫 */
#define PIN_SPI_MOSI        LATCbits.LATC5      /* RC5，DIP 24，J2-4，MSSP 驅動 */
#define PIN_SPI_MOSI_PIN5   LATAbits.LATA3      /* RA3，DIP 5，只有車 2 的 H1-C 用（軟體 SPI，見 system.c） */
#define PIN_SPI_MISO        PORTCbits.RC4       /* RC4，DIP 23，J2-5，輸入 */
#define PIN_UART_TX         LATCbits.LATC6      /* RC6，DIP 25，J6-2，EUSART 驅動 */
#define PIN_UART_RX         PORTCbits.RC7       /* RC7，DIP 26，J6-3，輸入 */

/* ---- J3：車（馬達 TB6612FNG） ---- */
#define PIN_AIN1            LATDbits.LATD2      /* J3-3 */
#define PIN_AIN2            LATDbits.LATD3      /* J3-4 */
#define PIN_BIN1            LATDbits.LATD4      /* J3-5 */
#define PIN_BIN2            LATDbits.LATD5      /* J3-6 */
#define PIN_STBY            LATDbits.LATD6      /* J3-7 */
#define PIN_PWMA            LATCbits.LATC2      /* RC2/CCP1，DIP 17，J3-9，PWM 由 drive.c 設定 */
#define PIN_PWMB            LATCbits.LATC1      /* RC1/CCP2，DIP 16，J3-10 */

/* ---- J3：裁判台（LCD1602，4-bit） ---- */
#define PIN_LCD_RS          LATDbits.LATD2      /* J3-3 */
#define PIN_LCD_E           LATDbits.LATD3      /* J3-4 */
#define PIN_LCD_D4          LATDbits.LATD4      /* J3-5 */
#define PIN_LCD_D5          LATDbits.LATD5      /* J3-6 */
#define PIN_LCD_D6          LATDbits.LATD6      /* J3-7 */
#define PIN_LCD_D7          LATDbits.LATD7      /* J3-8 */

/* ---- J4：輸入（內部上拉，按下 = 0） ---- */
#define PIN_IN1             PORTBbits.RB1       /* J4-6，INT1 */
#define PIN_IN2             PORTBbits.RB2       /* J4-7，INT2 */
#define PIN_IN3             PORTBbits.RB3       /* J4-8 */
#define ADC_CH_AN0          0                   /* J4-3：手把搖桿 VRx（軸向對應由 input.c 決定） */
#define ADC_CH_AN1          1                   /* J4-4：手把搖桿 VRy */
#define ADC_CH_AN2          2                   /* J4-5：車的電池分壓 */

/* ---- J5：輸出 ---- */
#define PIN_OUT1            LATEbits.LATE0      /* J5-3：車/手把 RGB 紅；裁判台 紅燈 1 */
#define PIN_OUT2            LATEbits.LATE1      /* J5-4：RGB 綠；紅燈 2 */
#define PIN_OUT3            LATEbits.LATE2      /* J5-5：RGB 藍；紅燈 3 */
#define PIN_OUT4            LATBbits.LATB0      /* J5-6：手把 蜂鳴器（經 S8050）；裁判台 綠燈；車 不接 */

/* ---- 接線檢查：J2–J6 的 27 支訊號腳，test/core 的腳位掃描用 ----
 * X(名稱, LAT 位元, TRIS 位元, 種類)；種類 PINKIND_SPI、PINKIND_UART 的腳，掃描時要先關掉該模組。
 * 輸入腳的 LAT 位元只用來暫時輸出。加腳或改腳時，這張表要和上面的 PIN_xxx 一起改。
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
