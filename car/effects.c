/* car/effects.c  Owner: C (S4) -- item effects: boost, spin, chaos
 * Spec: manual S4, sections 6 and 7. Never touches hardware; only uses millis() for timing and only changes the control values passed in by the caller.
 *
 *   FXF_BOOST  FX_BOOST_MS  *pwm_cap = PWM_CAP_BOOST (can be active together with chaos)
 *   FXF_SPIN   FX_SPIN_MS   throttle = 0, steer = +100, overrides the other effects
 *   FXF_CHAOS  FX_CHAOS_MS  steer = -steer
 */
#include "effects.h"
#include "drive.h"
#include "../common/protocol.h"
#include "../common/system.h"

#define FX_COUNT    3
#define STEER_SPIN  100     /* manual S4: steer = +100 (full right) while spinning, same as the range limit in ctrl_pkt_t */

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
            g_t0[i] = now;          /* same effect triggered again -> restart its timer from now */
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
        return;                     /* spin overrides chaos and boost */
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
