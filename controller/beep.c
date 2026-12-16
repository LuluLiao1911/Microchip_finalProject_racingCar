/* Handset buzzer: beeps when the car reports a new item, a new effect, or a passed checkpoint. */
#include "beep.h"
#include "system.h"
#include "pins.h"

#define BEEP_PHASE_MS 100u      /* 100 ms on, 100 ms off */
#define BEEPS_HIT     3u        /* spin or chaos started */
#define BEEPS_ITEM    1u        /* new item, or boost started */
#define BEEPS_CP      2u        /* passed the next checkpoint in order */

/* Each queued pulse includes its trailing silent phase. */
static uint8_t beeps_left, sounding;
static uint32_t phase_start, last_status;
static uint8_t have_status, old_item, old_fx, old_cp;

void beep_init(void)
{
    beeps_left = 0;
    sounding = 0;
    have_status = 0;
    PIN_OUT4 = 0;
}

void beep_start(uint8_t times)
{
    if (!times) {
        beeps_left = sounding = 0;
        PIN_OUT4 = 0;
        return;
    }
    if (beeps_left) {
        uint16_t total = (uint16_t)beeps_left + times;
        beeps_left = (uint8_t)(total > UINT8_MAX ? UINT8_MAX : total);
        return;
    }
    beeps_left = times;
    sounding = 1;
    phase_start = millis();
    PIN_OUT4 = sounding;
}

void beep_on_status(const car_status_t *s)
{
    uint32_t now = millis();
    if (s->fx_flags & FXF_LINK_LOST) {
        have_status = 0;
        return;
    }

    if ((uint32_t)(now - last_status) >= CTRL_LINK_TIMEOUT_MS) {
        have_status = 0;
    }
    /* The first ACK after a gap was queued before it, so rebase on the first two. */
    if (have_status >= 2) {
        uint8_t started = (uint8_t)(s->fx_flags & (uint8_t)~old_fx);
        if (s->item != ITEM_NONE && s->item != old_item) {
            beep_start(BEEPS_ITEM);
        }
        if (started & FXF_BOOST) beep_start(BEEPS_ITEM);
        if (started & FXF_SPIN) beep_start(BEEPS_HIT);
        if (started & FXF_CHAOS) beep_start(BEEPS_HIT);
        /* 0 = new race (game_reset), not a checkpoint */
        if (s->cp_passed != old_cp && s->cp_passed != 0) beep_start(BEEPS_CP);
    }
    last_status = now;
    if (have_status < 2) {
        have_status++;
    }
    old_item = s->item;
    old_fx = s->fx_flags;
    old_cp = s->cp_passed;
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
    } else {
        beeps_left--;
        sounding = beeps_left != 0;
    }
    PIN_OUT4 = sounding;
}
