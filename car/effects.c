/* car/effects.c  負責人：C（S4）—— 道具效果：加速、打轉、混亂
 * 規格：手冊 S4 第 6、7 節。不碰硬體，只用 millis() 計時、只改呼叫者傳進來的控制值。
 *
 *   FXF_BOOST  FX_BOOST_MS  *pwm_cap = PWM_CAP_BOOST（可以和混亂同時存在）
 *   FXF_SPIN   FX_SPIN_MS   throttle = 0、steer = +100，蓋過其他效果
 *   FXF_CHAOS  FX_CHAOS_MS  steer = -steer
 */
#include "effects.h"
#include "drive.h"
#include "../common/protocol.h"
#include "../common/system.h"

#define FX_COUNT    3
#define STEER_SPIN  100     /* 手冊 S4：打轉時 steer = +100（右轉到底），和 ctrl_pkt_t 的範圍上限相同 */

static const uint8_t  FX_BIT[FX_COUNT] = { FXF_BOOST, FXF_SPIN, FXF_CHAOS };
static const uint16_t FX_DUR[FX_COUNT] = { FX_BOOST_MS, FX_SPIN_MS, FX_CHAOS_MS };

static uint8_t  g_flags;
static uint32_t g_t0[FX_COUNT];

void effects_start(uint8_t fx)
{
    uint32_t now = millis();
    uint8_t i;

    if (fx == 0) {
        g_flags = 0;
        return;
    }
    for (i = 0; i < FX_COUNT; i++) {
        if (fx & FX_BIT[i]) {
            g_flags |= FX_BIT[i];
            g_t0[i] = now;          /* 同一種重複觸發 → 從現在重新計時 */
        }
    }
}

void effects_task(void)
{
    uint32_t now;
    uint8_t i;

    if (g_flags == 0) {
        return;
    }
    now = millis();
    for (i = 0; i < FX_COUNT; i++) {
        if ((g_flags & FX_BIT[i]) && (uint32_t)(now - g_t0[i]) >= FX_DUR[i]) {
            g_flags &= (uint8_t)~FX_BIT[i];
        }
    }
}

void effects_apply(int8_t *throttle, int8_t *steer, uint8_t *pwm_cap)
{
    if (g_flags & FXF_SPIN) {
        *throttle = 0;
        *steer = STEER_SPIN;
        return;                     /* 打轉蓋過混亂與加速 */
    }
    if (g_flags & FXF_CHAOS) {
        *steer = (*steer == INT8_MIN) ? INT8_MAX : (int8_t)(-*steer);
    }
    if (g_flags & FXF_BOOST) {
        /* Keep neutral stick drift inside the drive deadzone before scaling. */
        int16_t t = *throttle;
        if (t >= -DRIVE_DEADZONE && t <= DRIVE_DEADZONE) {
            t = 0;
        } else {
            t = t * PWM_CAP_BOOST / PWM_CAP_NORMAL;
        }
        *throttle = (int8_t)(t > 100 ? 100 : t < -100 ? -100 : t);
        *pwm_cap = PWM_CAP_BOOST;
    }
}

uint8_t effects_flags(void)
{
    return g_flags;
}
