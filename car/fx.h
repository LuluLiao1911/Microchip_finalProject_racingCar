/* car/fx.h  負責人：B（H6）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H6 第 6 節 */
#ifndef CAR_FX_H
#define CAR_FX_H
#include <stdint.h>

/* 初始化車燈和蜂鳴器為關閉。 */
void fx_init(void);

/* color 使用協定的 COLOR_*。blink_hz 為每秒閃爍次數，0 代表恆亮。 */
void fx_show(uint8_t color, uint8_t blink_hz);

/* times 為提示音次數，0 會停止。每次響 100 ms，兩聲相隔 100 ms。 */
void fx_beep(uint8_t times);

/* 主迴圈呼叫，依目前時間寫入 RGB 車燈與蜂鳴器輸出。 */
void fx_task(void);

#endif
