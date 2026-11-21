/* controller/input.h  負責人：D（H8）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H8 第 6 節 */
#ifndef CONTROLLER_INPUT_H
#define CONTROLLER_INPUT_H
#include <stdint.h>
void    input_init(void);            /* 開機 0.5 秒中心校正 */
int8_t  input_throttle(void);
int8_t  input_steer(void);
uint8_t input_item_presses(void);
void    input_task(void);

#endif
