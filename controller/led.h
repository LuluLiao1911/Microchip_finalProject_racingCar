/* controller/led.h  負責人：D（H8）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H8 第 6 節 */
#ifndef CONTROLLER_LED_H
#define CONTROLLER_LED_H
#include <stdint.h>
void led_init(void);
void led_show(uint8_t color, uint8_t blink_hz);
void led_task(void);

#endif
