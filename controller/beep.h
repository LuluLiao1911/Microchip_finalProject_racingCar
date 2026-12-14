/* Handset buzzer on OUT4 (J5-6), driven through an S8050. */
#ifndef CONTROLLER_BEEP_H
#define CONTROLLER_BEEP_H
#include <stdint.h>
#include "protocol.h"

void beep_init(void);
void beep_start(uint8_t times);
void beep_on_status(const car_status_t *s);   /* call for every valid car status */
void beep_task(void);

#endif
