/* car/drive.c - H5 Motor Driver (Owner B)
 * TODO: Complete H5 verification and submit a pull request.
 */
#include "drive.h"
#include "protocol.h"
/* Car 2 calibration:
 * Apply a constant -2% trim to the left wheel.
 * When driving straight, apply a cyclic 0%, -1%, -2%, -3% trim
 * to the right wheel (average: -1.5%).
 */
#define CAR2_LEFT_TRIM             (-2)
#define CAR2_STRAIGHT_RIGHT_TRIM   (0)
#define CAR2_STRAIGHT_TRIM_STEPS   4u

/* Steering sensitivity:
 * 100 = full steering range.
 * 80 = scale steering input from -100..+100 to -80..+80.
 */
#ifndef DRIVE_STEER_PCT
#define DRIVE_STEER_PCT            80
#endif
#include "system.h"
#include "pins.h"

static int left_goal, right_goal, left_level, right_level;
static uint8_t limit_pct;
static uint32_t last_step;
static int applied_left, applied_right;
static uint8_t slowing;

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

#ifdef H5_TEST
#define START_PWM 50
#define START_HOLD_MS 150u
typedef struct {
    uint8_t starting, holding;
    uint32_t since;
} WheelStart;
static WheelStart start_l, start_r;
static uint8_t assisted;

static int forward_step(int current, int target, WheelStart *wheel, uint32_t now)
{
    int launch = clamp(target < 30 ? 30 : START_PWM, limit_pct);
    if (current < 0) {
        wheel->starting = wheel->holding = 0;
        return approach(current, 0);
    }
    if (!current && target) wheel->starting = 1;
    if (wheel->starting) {
        if (current < launch) return approach(current, launch);
        if (!wheel->holding) {
            wheel->holding = 1;
            wheel->since = now;
        }
        if ((uint32_t)(now - wheel->since) < START_HOLD_MS) return launch;
        wheel->starting = wheel->holding = 0;
    }
    return approach(current, target);
}

void motor_test_forward(uint8_t pct)
{
    if (!assisted) {
        left_level = applied_left;
        right_level = applied_right;
        start_l = (WheelStart){0};
        start_r = (WheelStart){0};
    }
    assisted = 1;
    slowing = 0;
    left_goal = right_goal = clamp(pct, limit_pct);
}
#endif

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
    applied_left = left < 0 ? -(int)lp : (int)lp;
    applied_right = right < 0 ? -(int)rp : (int)rp;
    PIN_AIN1 = left < 0;
    PIN_AIN2 = left > 0;
    PIN_BIN1 = right < 0;
    PIN_BIN2 = right > 0;
    CCPR1L = (uint8_t)(l >> 2);
    CCP1CON = (uint8_t)(0x0C | ((l & 3u) << 4));
    CCPR2L = (uint8_t)(r >> 2);
    CCP2CON = (uint8_t)(0x0C | ((r & 3u) << 4));
}

void drive_stop(void)
{
#ifdef H5_TEST
    assisted = 0;
#endif
    PIN_STBY = 0;
    slowing = 0;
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
#ifdef H5_TEST
    assisted = 0;
#endif
    int t = throttle, s = steer;
    if (t >= -DRIVE_DEADZONE && t <= DRIVE_DEADZONE) t = 0;
    if (s >= -DRIVE_DEADZONE && s <= DRIVE_DEADZONE) s = 0;
    s = s * DRIVE_STEER_PCT / 100;
    if (!t && !s && !slowing) {
        /* Start deceleration from the actual applied duty,
         * including raw test mode and wheel trim adjustments.
         */
        left_level = applied_left;
        right_level = applied_right;
        last_step = millis();
    }
    slowing = !t && !s;    
    left_goal = clamp(t + s, 100);
    right_goal = clamp(t - s, 100);
}

void drive_task(void)
{
    uint32_t now = millis();
    if ((uint32_t)(now - last_step) < 10u) return;
    last_step = now;
#ifdef H5_TEST
    if (assisted) {
        left_level = forward_step(left_level, left_goal, &start_l, now);
        right_level = forward_step(right_level, right_goal, &start_r, now);
        output(left_level, right_level, (unsigned)(left_level < 0 ? -left_level : left_level),
               (unsigned)(right_level < 0 ? -right_level : right_level));
        PIN_STBY = left_level != 0 || right_level != 0;
        return;
    }
#endif
    left_level = approach(left_level, clamp(left_goal, limit_pct));
    right_level = approach(right_level, clamp(right_goal, limit_pct));
    if (slowing) {
        /* Allow the deceleration ramp to decrease below
         * the minimum PWM duty required to start the motors.
         */
        output(left_level, right_level,
               (unsigned)(left_level < 0 ? -left_level : left_level),
               (unsigned)(right_level < 0 ? -right_level : right_level));
    } else {
        int trim_l = DRIVE_TRIM_L;
        int trim_r = DRIVE_TRIM_R;
#if NODE_ID == NODE_CAR2
        /* Apply additional wheel calibration for Car 2.
         * The right-wheel trim cycles during straight driving.
         */
        trim_l += CAR2_LEFT_TRIM;
        static uint8_t trim_step;
        if (left_goal == right_goal && left_goal != 0 && left_level == right_level) {
            trim_step = (uint8_t)((trim_step + 1u) % CAR2_STRAIGHT_TRIM_STEPS);
            trim_r += CAR2_STRAIGHT_RIGHT_TRIM - (trim_step);
        }
#endif
        output(left_level, right_level, magnitude(left_level, trim_l),
               magnitude(right_level, trim_r));
    }
    PIN_STBY = left_level != 0 || right_level != 0;
}


#ifdef H5_TEST
/* Read the actual PWM duty cycle from the CCP1 registers.
 * Both wheels use the same duty cycle during the ramp test.
 */
unsigned motor_test_left_pct(void)
{
    return ((unsigned)CCPR1L * 4u + ((CCP1CON >> 4) & 3u)) / 8u;
}
int motor_test_left(void) { return applied_left; }
int motor_test_right(void) { return applied_right; }

int motor_test_ramp_level(void)
{
    return left_level;
}

/* Apply raw forward PWM duty to measure
 * the minimum motor starting threshold.
 */
void motor_test_raw(uint8_t pct)
{
    drive_stop();
    if (pct > limit_pct) pct = limit_pct;
    output(1, 1, pct, pct);
    PIN_STBY = pct != 0;
}
#endif
