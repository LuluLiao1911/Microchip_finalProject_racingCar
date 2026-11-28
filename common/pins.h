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
/* SPI：SCK RC3（J2-3）、MOSI RC5（J2-4）、MISO RC4（J2-5）；UART：TX RC6（J6-2）、RX RC7（J6-3） */

/* ---- J3：車（馬達 TB6612FNG） ---- */
#define PIN_AIN1            LATDbits.LATD2      /* J3-3 */
#define PIN_AIN2            LATDbits.LATD3      /* J3-4 */
#define PIN_BIN1            LATDbits.LATD4      /* J3-5 */
#define PIN_BIN2            LATDbits.LATD5      /* J3-6 */
#define PIN_STBY            LATDbits.LATD6      /* J3-7 */
/* PWMA = RC2/CCP1（J3-9），PWMB = RC1/CCP2（J3-10），由 drive.c 設定 */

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
#define PIN_OUT4            LATBbits.LATB0      /* J5-6：車 蜂鳴器（經 S8050）；裁判台 綠燈 */

#endif
