/* car/drive.c  ????B?H5?
 * TODO???? H5 ?????? 3 ????? PR?
 */
#include "drive.h"
#include "system.h"
#include "pins.h"

static int left_goal, right_goal, left_level, right_level;
static uint8_t limit_pct;
static uint32_t last_step;

static int clamp(int value, int limit)
{
    if (value > limit) return limit;
    if (value < -limit) return -limit;
    return value;
}

static int approach(int current, int goal)
{
    if ((current > 0 && goal < 0) || (current < 0 && goal > 0))
        goal = 0;
    return current + clamp(goal - current, DRIVE_RAMP_PER_10MS);
}

static unsigned magnitude(int level, int trim)
{
    if (!level) return 0;
    int pct = (level < 0 ? -level : level) + trim;
    if (pct < DRIVE_MIN_PWM) pct = DRIVE_MIN_PWM;
    return (unsigned)(pct > limit_pct ? limit_pct : pct);
}

static void output(int left, int right, unsigned lp, unsigned rp)
{
    unsigned l = lp * 8u, r = rp * 8u;
    PIN_AIN1 = left > 0;
    PIN_AIN2 = left < 0;
    PIN_BIN1 = right > 0;
    PIN_BIN2 = right < 0;
    CCPR1L = (uint8_t)(l >> 2);
    CCP1CON = (uint8_t)(0x0C | ((l & 3u) << 4));
    CCPR2L = (uint8_t)(r >> 2);
    CCP2CON = (uint8_t)(0x0C | ((r & 3u) << 4));
}

void drive_stop(void)
{
    PIN_STBY = 0;
    left_goal = right_goal = left_level = right_level = 0;
    output(0, 0, 0, 0);
    last_step = millis();
}

void drive_init(void)
{
    PIN_STBY = 0;
    T2CON = 0;
    PR2 = 199;
    TMR2 = 0;
    limit_pct = 100;
    drive_stop();
    T2CON = 0x05; /* Timer2 on, prescale 1:4 */
}

void drive_set_cap(uint8_t pct)
{
    limit_pct = pct > 100 ? 100 : pct;
}

void drive_set(int8_t throttle, int8_t steer)
{
    int t = throttle, s = steer;
    if (t >= -DRIVE_DEADZONE && t <= DRIVE_DEADZONE) t = 0;
    if (s >= -DRIVE_DEADZONE && s <= DRIVE_DEADZONE) s = 0;
    left_goal = clamp(t + s, 100);
    right_goal = clamp(t - s, 100);
}

void drive_task(void)
{
    uint32_t now = millis();
    if ((uint32_t)(now - last_step) < 10u) return;
    last_step = now;
    left_level = approach(left_level, clamp(left_goal, limit_pct));
    right_level = approach(right_level, clamp(right_goal, limit_pct));
    output(left_level, right_level, magnitude(left_level, DRIVE_TRIM_L),
           magnitude(right_level, DRIVE_TRIM_R));
    PIN_STBY = left_level != 0 || right_level != 0;
}

#ifdef H5_TEST
/* Observe the actual PWM register; both wheels are equal in ramp test. */
unsigned motor_test_left_pct(void)
{
    return ((unsigned)CCPR1L * 4u + ((CCP1CON >> 4) & 3u)) / 8u;
}

int motor_test_ramp_level(void)
{
    return left_level;
}

/* Raw forward duty for measuring the starting threshold. */
void motor_test_raw(uint8_t pct)
{
    drive_stop();
    if (pct > limit_pct) pct = limit_pct;
    output(1, 1, pct, pct);
    PIN_STBY = pct != 0;
}
#endif
