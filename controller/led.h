/* controller/led.h  Owner: D (H8). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H8, section 6 */
#ifndef CONTROLLER_LED_H
#define CONTROLLER_LED_H
#include <stdint.h>
void led_init(void);
void led_show(uint8_t color, uint8_t blink_hz);
void led_task(void);

#endif
