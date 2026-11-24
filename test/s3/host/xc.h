#ifndef TEST_S3_XC_H
#define TEST_S3_XC_H
#include <stdint.h>

/* 僅提供 B 模組用到的暫存器名稱。桌面測試沒有 PIC 周邊時序。 */
typedef struct { uint8_t LATD2, LATD3, LATD4, LATD5, LATD6; } latd_t;
typedef struct { uint8_t LATE0, LATE1, LATE2; } late_t;
typedef struct { uint8_t LATB0; } latb_t;
typedef struct { uint8_t TRISC1, TRISC2; } trisc_t;
typedef struct { uint8_t DC1B; } ccp1con_t;
typedef struct { uint8_t DC2B; } ccp2con_t;

extern latd_t LATDbits;
extern late_t LATEbits;
extern latb_t LATBbits;
extern trisc_t TRISCbits;
extern ccp1con_t CCP1CONbits;
extern ccp2con_t CCP2CONbits;
extern uint8_t T2CON, TMR2, PR2, CCP1CON, CCP2CON, CCPR1L, CCPR2L;
#endif
