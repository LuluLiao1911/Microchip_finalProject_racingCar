/* common/config_bits.c  Configuration bits are only set here (owner: A, S1) */
#include <xc.h>

#pragma config OSC = INTIO67, FCMEN = OFF, IESO = OFF
#pragma config PWRT = ON, BOREN = SBORDIS, BORV = 1
#pragma config WDT = OFF
#pragma config MCLRE = ON, PBADEN = OFF, CCP2MX = PORTC
#pragma config LVP = OFF, XINST = OFF, STVREN = ON
