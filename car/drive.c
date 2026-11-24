/* H5：TB6612FNG 左右輪控制。Timer2 為 CCP1、CCP2 共用。 */
#include "drive.h"
#include "../common/pins.h"
#include "../common/system.h"

#define DRIVE_UPDATE_MS 10u                      /* 斜坡的更新間隔（ms） */
#define PWM_PERIOD_REG 199u                      /* 寫入 Timer2 的週期暫存器 PR2 */
#define PWM_PERIOD_COUNTS (4u * (PWM_PERIOD_REG + 1u)) /* 100% PWM 對應 800 個計數 */

static int8_t target_left, target_right; /* 由油門與轉向混出的左右輪目標 */
static int8_t speed_left, speed_right;   /* 經斜坡限制後，本次套用的左右輪控制量 */
static uint8_t pwm_cap;                  /* 雙輪共同的 PWM 上限（百分比） */
static uint32_t last_update_ms;           /* 上一次更新 PWM 的時刻（ms） */

/* value 為左右輪的混合結果。先用較寬的型別接收，夾在 -100～100 後再轉回 8 位元。 */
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

/* 比較單輪的目前控制量與目標，回傳下一個 10 ms 週期要套用的控制量。 */
static int8_t ramp(int8_t current, int8_t target)
{
    /* 換向時保留一個 0% 更新週期，即使剩下的差值小於一步。 */
    if ((current > 0 && target < 0) || (current < 0 && target > 0)) {
        target = 0;
    }

    /* 正差往上加一步，負差往下減一步。一個步幅內可直接抵達目標。 */
    int16_t difference = (int16_t)target - current;
    if (difference > DRIVE_RAMP_PER_10MS) {
        return (int8_t)(current + DRIVE_RAMP_PER_10MS);
    }
    if (difference < -DRIVE_RAMP_PER_10MS) {
        return (int8_t)(current - DRIVE_RAMP_PER_10MS);
    }
    return target;
}

/* speed 的正負提供方向，trim 是單輪的 PWM 微調百分點。
 * 回傳該輪要寫入 CCP 的佔空比計數（0～800）。
 */
static uint16_t pwm_counts(int8_t speed, int8_t trim)
{
    if (speed == 0 || pwm_cap == 0) {
        return 0;
    }

    /* 用控制量的絕對值按上限縮放，再套用該輪微調與起轉下限。 */
    int16_t magnitude = speed < 0 ? -speed : speed;
    int16_t pct = (magnitude * pwm_cap) / 100 + trim;
    if (pct < DRIVE_MIN_PWM) {
        pct = DRIVE_MIN_PWM;
    }
    /* 電壓補償上限優先於起轉下限和左右輪校正。 */
    if (pct > pwm_cap) {
        pct = pwm_cap;
    }
    return (uint16_t)pct * (PWM_PERIOD_COUNTS / 100u); /* 每 1% 對應 8 個計數 */
}

/* 將兩輪控制量寫到 CCP1／CCP2 和 TB6612FNG 方向腳。 */
static void apply_outputs(void)
{
    uint16_t left = pwm_counts(speed_left, DRIVE_TRIM_L);
    uint16_t right = pwm_counts(speed_right, DRIVE_TRIM_R);

    /* 每路 PWM 的高 8 位寫入 CCPRxL，低 2 位寫入 DCxB。 */
    CCPR1L = (uint8_t)(left >> 2);
    CCP1CONbits.DC1B = left & 3u;
    CCPR2L = (uint8_t)(right >> 2);
    CCP2CONbits.DC2B = right & 3u;

    /* 有 PWM 時依控制量的正負選擇方向，PWM 為零時同一輪的兩個方向腳都拉低。 */
    PIN_AIN1 = left != 0 && speed_left > 0;
    PIN_AIN2 = left != 0 && speed_left < 0;
    PIN_BIN1 = right != 0 && speed_right > 0;
    PIN_BIN2 = right != 0 && speed_right < 0;
}

void drive_init(void)
{
    /* 設定期間先讓 TB6612FNG 待機，並讓 RC1、RC2 保持輸入。
     * 其餘方向腳的 TRIS 由 system_init 依節點設定。
     */
    PIN_STBY = 0;
    TRISCbits.TRISC2 = 1;
    TRISCbits.TRISC1 = 1;
    pwm_cap = 100;

    /* Fosc = 32 MHz，Timer2 預除 1:4，兩路 PWM 為 10 kHz。 */
    T2CON = 0;            /* 暫停 Timer2，先設定兩路 PWM */
    TMR2 = 0;             /* 從零開始計數 */
    PR2 = PWM_PERIOD_REG; /* 設定一個 PWM 週期的長度 */
    CCP1CON = 0x0c; /* 單輸出 PWM */
    CCP2CON = 0x0c;
    drive_stop();       /* 先讓兩輪輸出歸零，再啟用 Timer2 與驅動板 */
    T2CON = 0x05; /* TMR2ON + T2CKPS 1:4 */
    TRISCbits.TRISC2 = 0;
    TRISCbits.TRISC1 = 0;
    PIN_STBY = 1;
}

void drive_set(int8_t throttle, int8_t steer)
{
    /* 油門和轉向各自套用死區，忽略搖桿在零點附近的小幅抖動。 */
    if (throttle >= -DRIVE_DEADZONE && throttle <= DRIVE_DEADZONE) {
        throttle = 0;
    }
    if (steer >= -DRIVE_DEADZONE && steer <= DRIVE_DEADZONE) {
        steer = 0;
    }
    /* 正轉向提高左輪目標、降低右輪目標，因此車頭向右。 */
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
    last_update_ms = millis(); /* 停車時重新起算斜坡的更新間隔 */
    apply_outputs();
}

void drive_task(void)
{
    uint32_t now = millis();
    /* 使用無號時間差，讓 millis 跨過 32 位元上限時仍能判斷 10 ms 間隔。 */
    if ((uint32_t)(now - last_update_ms) >= DRIVE_UPDATE_MS) {
        last_update_ms = now;
        speed_left = ramp(speed_left, target_left);
        speed_right = ramp(speed_right, target_right);
        apply_outputs();
    }
}
