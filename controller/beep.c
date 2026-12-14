/* Handset buzzer: beeps when the car reports a new item or a new effect. */
#include "beep.h"
#include "system.h"
#include "pins.h"

#define BEEP_PHASE_MS 100u      /* 100 ms on, 100 ms off */
#define BEEPS_HIT     3u        /* spin or chaos started */
#define BEEPS_ITEM    1u        /* new item, or boost started */

static uint8_t beeps_left, sounding;
static uint32_t phase_start;
static uint8_t have_status, old_item, old_fx;

void beep_init(void)
{
    beeps_left = 0;
    sounding = 0;
    have_status = 0;
    PIN_OUT4 = 0;
}

void beep_start(uint8_t times)
{
    beeps_left = times;
    sounding = times != 0;
    phase_start = millis();
    PIN_OUT4 = sounding;
}

void beep_on_status(const car_status_t *s)
{
    uint8_t started = (uint8_t)(s->fx_flags & (uint8_t)~old_fx);
    uint8_t got_item = s->item != ITEM_NONE && s->item != old_item;

    /* The first status after power-on is only the starting point. */
    if (have_status) {
        if (started & (FXF_SPIN | FXF_CHAOS)) {
            beep_start(BEEPS_HIT);
        } else if ((started & FXF_BOOST) || got_item) {
            beep_start(BEEPS_ITEM);
        }
    }
    have_status = 1;
    old_item = s->item;
    old_fx = s->fx_flags;
}

void beep_task(void)
{
    uint32_t now;

    if (!beeps_left) {
        return;
    }
    now = millis();
    if ((uint32_t)(now - phase_start) < BEEP_PHASE_MS) {
        return;
    }
    phase_start = now;
    if (sounding) {
        sounding = 0;
        beeps_left--;
    } else {
        sounding = 1;
    }
    PIN_OUT4 = sounding;
}
