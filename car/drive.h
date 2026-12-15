/* car/drive.h  負責人：B（H5）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H5 第 6 節 */
#ifndef CAR_DRIVE_H
#define CAR_DRIVE_H
#include <stdint.h>
#define DRIVE_DEADZONE       8
#define DRIVE_RAMP_PER_10MS  4
#define DRIVE_MIN_PWM        30   /* 實測後修改 */
#define DRIVE_TRIM_L         0
#define DRIVE_TRIM_R         0

void drive_init(void);
void drive_set(int8_t throttle, int8_t steer);   /* 左 = t + s、右 = t - s */
void drive_set_cap(uint8_t pct);
void drive_stop(void);                           /* 立刻停，清斜坡 */
void drive_task(void);                           /* 每 10 ms 更新 PWM */

#endif
