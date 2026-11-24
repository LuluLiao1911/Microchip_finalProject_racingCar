#ifndef TEST_S3_XC_H
#define TEST_S3_XC_H

/* 桌面測試以 -Itest/s3/host 選到這個標頭。XC8 建置使用裝置套件的 xc.h。 */
#ifdef __XC8
#error "The S3 desktop xc.h was selected. Remove test/s3/host from the XC8 include path."
#endif

#include <stdint.h>

/* 用一般 C 結構和變數代表 B 模組會讀寫的 PIC 暫存器，方便測試讀回數值。 */
typedef struct { uint8_t LATD2, LATD3, LATD4, LATD5, LATD6; } latd_t; /* 左右輪方向與 STBY */
typedef struct { uint8_t LATE0, LATE1, LATE2; } late_t;              /* RGB 燈腳位 */
typedef struct { uint8_t LATB0; } latb_t;                            /* 蜂鳴器腳位 */
typedef struct { uint8_t TRISC1, TRISC2; } trisc_t;                  /* CCP2、CCP1 腳位方向 */
typedef struct { uint8_t DC1B; } ccp1con_t;                          /* 左輪 PWM 的低 2 位 */
typedef struct { uint8_t DC2B; } ccp2con_t;                          /* 右輪 PWM 的低 2 位 */

/* extern 宣告共用變數，實際儲存空間由 test_car.c 提供。 */
extern latd_t LATDbits;
extern late_t LATEbits;
extern latb_t LATBbits;
extern trisc_t TRISCbits;
extern ccp1con_t CCP1CONbits;
extern ccp2con_t CCP2CONbits;
extern uint8_t T2CON, TMR2, PR2, CCP1CON, CCP2CON, CCPR1L, CCPR2L;
#endif
