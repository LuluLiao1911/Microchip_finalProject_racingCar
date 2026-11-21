/* common/config_bits.c  設定位元只寫在這裡（負責人：A，S1） */
#include <xc.h>

#pragma config OSC = INTIO67, FCMEN = OFF, IESO = OFF
#pragma config PWRT = ON, BOREN = SBORDIS, BORV = 1
#pragma config WDT = OFF
#pragma config MCLRE = ON, PBADEN = OFF, CCP2MX = PORTC
#pragma config LVP = OFF, XINST = OFF, STVREN = ON
