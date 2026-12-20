/* controller/input.h  Owner: D (H8). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H8, section 6 */
#ifndef CONTROLLER_INPUT_H
#define CONTROLLER_INPUT_H
#include <stdint.h>
void    input_init(void);            /* 0.5 s center calibration at power-on */
int8_t  input_throttle(void);
int8_t  input_steer(void);
uint8_t input_item_presses(void);
void    input_task(void);

#endif
