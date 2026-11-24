/* H5：TB6612FNG 左右輪控制。Timer2 為 CCP1、CCP2 共用。 */
#include "drive.h"
#include "../common/pins.h"
#include "../common/system.h"

#define DRIVE_UPDATE_MS 10u
#define PWM_PERIOD_REG 199u
#define PWM_PERIOD_COUNTS (4u * (PWM_PERIOD_REG + 1u))

static int8_t target_left, target_right;
static int8_t speed_left, speed_right;
static uint8_t pwm_cap;
static uint32_t last_update_ms;

static int8_t limit_speed(int16_t value)
{
    if (value > 100) {
        return 100;
    }
    if (value < -100) {
        return -100;
    }
    return (int8_t)value;
}

static int8_t ramp(int8_t current, int8_t target)
{
    /* 換向時保留一個 0% 更新週期，即使剩下的差值小於一步。 */
    if ((current > 0 && target < 0) || (current < 0 && target > 0)) {
        target = 0;
    }

    int16_t difference = (int16_t)target - current;
    if (difference > DRIVE_RAMP_PER_10MS) {
        return (int8_t)(current + DRIVE_RAMP_PER_10MS);
    }
    if (difference < -DRIVE_RAMP_PER_10MS) {
        return (int8_t)(current - DRIVE_RAMP_PER_10MS);
    }
    return target;
}

static uint16_t pwm_counts(int8_t speed, int8_t trim)
{
    if (speed == 0 || pwm_cap == 0) {
        return 0;
    }

    int16_t magnitude = speed < 0 ? -speed : speed;
    int16_t pct = (magnitude * pwm_cap) / 100 + trim;
    if (pct < DRIVE_MIN_PWM) {
        pct = DRIVE_MIN_PWM;
    }
    /* 電壓補償上限優先於起轉下限和左右輪校正。 */
    if (pct > pwm_cap) {
        pct = pwm_cap;
    }
    return (uint16_t)pct * (PWM_PERIOD_COUNTS / 100u);
}

static void apply_outputs(void)
{
    uint16_t left = pwm_counts(speed_left, DRIVE_TRIM_L);
    uint16_t right = pwm_counts(speed_right, DRIVE_TRIM_R);

    CCPR1L = (uint8_t)(left >> 2);
    CCP1CONbits.DC1B = left & 3u;
    CCPR2L = (uint8_t)(right >> 2);
    CCP2CONbits.DC2B = right & 3u;

    PIN_AIN1 = left != 0 && speed_left > 0;
    PIN_AIN2 = left != 0 && speed_left < 0;
    PIN_BIN1 = right != 0 && speed_right > 0;
    PIN_BIN2 = right != 0 && speed_right < 0;
}

void drive_init(void)
{
    /* 方向腳的 TRIS 由 system_init 依節點設定。 */
    PIN_STBY = 0;
    TRISCbits.TRISC2 = 1;
    TRISCbits.TRISC1 = 1;
    pwm_cap = 100;

    /* Fosc = 32 MHz，Timer2 預除 1:4，兩路 PWM 為 10 kHz。 */
    T2CON = 0;
    TMR2 = 0;
    PR2 = PWM_PERIOD_REG;
    CCP1CON = 0x0c; /* 單輸出 PWM */
    CCP2CON = 0x0c;
    drive_stop();
    T2CON = 0x05; /* TMR2ON + T2CKPS 1:4 */
    TRISCbits.TRISC2 = 0;
    TRISCbits.TRISC1 = 0;
    PIN_STBY = 1;
}

void drive_set(int8_t throttle, int8_t steer)
{
    if (throttle >= -DRIVE_DEADZONE && throttle <= DRIVE_DEADZONE) {
        throttle = 0;
    }
    if (steer >= -DRIVE_DEADZONE && steer <= DRIVE_DEADZONE) {
        steer = 0;
    }
    target_left = limit_speed((int16_t)throttle + steer);
    target_right = limit_speed((int16_t)throttle - steer);
}

void drive_set_cap(uint8_t pct)
{
    pwm_cap = pct > 100 ? 100 : pct;
}

void drive_stop(void)
{
    target_left = 0;
    target_right = 0;
    speed_left = 0;
    speed_right = 0;
    last_update_ms = millis();
    apply_outputs();
}

void drive_task(void)
{
    uint32_t now = millis();
    if ((uint32_t)(now - last_update_ms) >= DRIVE_UPDATE_MS) {
        last_update_ms = now;
        speed_left = ramp(speed_left, target_left);
        speed_right = ramp(speed_right, target_right);
        apply_outputs();
    }
}
