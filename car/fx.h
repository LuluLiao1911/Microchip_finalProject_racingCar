/* car/fx.h  負責人：B（H6）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H6 第 6 節 */
#ifndef CAR_FX_H
#define CAR_FX_H
#include <stdint.h>
void fx_init(void);
void fx_show(uint8_t color, uint8_t blink_hz);   /* color 用 COLOR_* */
void fx_beep(uint8_t times);
void fx_task(void);

#endif
