/* car/drive.h  Owner: B (H5). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H5, section 6 */
#ifndef CAR_DRIVE_H
#define CAR_DRIVE_H
#include <stdint.h>
#define DRIVE_DEADZONE       8
#define DRIVE_RAMP_PER_10MS  4
#define DRIVE_MIN_PWM        30   /* adjust after measurement */
#define DRIVE_TRIM_L         0
#define DRIVE_TRIM_R         0

void drive_init(void);
void drive_set(int8_t throttle, int8_t steer);   /* left = t + s, right = t - s */
void drive_set_cap(uint8_t pct);
void drive_stop(void);                           /* stop immediately and clear the ramp */
void drive_task(void);                           /* updates the PWM every 10 ms */

#endif
