/* car/effects.h  負責人：C（S4）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 S4 第 6 節 */
#ifndef CAR_EFFECTS_H
#define CAR_EFFECTS_H
#include <stdint.h>
void    effects_start(uint8_t fx);   /* FXF_BOOST / FXF_SPIN / FXF_CHAOS；同一種重複會重新計時；
                                        傳 0 = 清除全部效果（只給 game_reset() 用） */
void    effects_apply(int8_t *throttle, int8_t *steer, uint8_t *pwm_cap);
uint8_t effects_flags(void);
void    effects_task(void);

#endif
