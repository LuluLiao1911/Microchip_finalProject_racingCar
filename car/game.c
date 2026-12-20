/* car/game.c  Owner: C (S4) -- game logic: lap counting (with checkpoints), traps, getting items, using items, being attacked
 * Spec: manual S4, sections 6-8, and CLAUDE.md section 8, "game rule implementation".
 * Calls no hardware functions (drive_*, fx_*, nrf_*, rfid_*); everything goes through return values handled by S3 (car/main.c).
 * The only exception is the random seed required by the manual, srand(TMR0L ^ millis()), which only reads and never writes.
 */
#include <stdlib.h>
#include <xc.h>
#include "game.h"
#include "effects.h"
#include "../common/system.h"

#define ITEM_KINDS  3       /* rand() % 3 + 1 -> ITEM_BOOST, ITEM_BANANA, ITEM_CHAOS */

static uint8_t  g_started;      /* laps and items only count after game_on_race_start() */
static uint8_t  g_lap;
static uint8_t  g_next_cp;      /* next checkpoint to pass; ZONE_CP1 + CHECKPOINT_COUNT means all passed (protocol v3: CP1, CP2) */
static uint8_t  g_item;         /* item_t */
static uint8_t  g_attacks_sent; /* only ever increases; only game_reset() clears it (P5) */
static uint8_t  g_last_attack;  /* ITEM_BANANA or ITEM_CHAOS; ITEM_NONE if nothing has been thrown yet */
static uint8_t  g_last_seq;     /* last applied attack_seq; 0 = not attacked yet in this race */
static uint8_t  g_new_item;     /* just got an item, waiting for S3 to read it */
static uint8_t  g_cp_passed;    /* running count of checkpoints passed in order; only game_reset() clears it (P5) */
static uint32_t g_t_lap;        /* time of the race start or of the last counted lap */
static uint32_t g_t_item;       /* time the last item was received */

void game_reset(void)
{
    g_started = 0;
    g_lap = 0;
    g_next_cp = ZONE_CP1;
    g_item = ITEM_NONE;
    g_attacks_sent = 0;
    g_last_attack = ITEM_NONE;
    g_last_seq = 0;
    g_new_item = 0;
    g_cp_passed = 0;
    effects_start(0);           /* clear all effects */
}

void game_on_race_start(void)
{
    uint32_t now = millis();

    srand((unsigned)(TMR0L ^ (uint16_t)now));
    g_started = 1;
    g_next_cp = ZONE_CP1;
    g_t_lap = now;              /* the start position is behind the finish gate; crossing it without passing the checkpoints in order never counts anyway */
    g_t_item = now - ITEM_COOLDOWN_MS;   /* the first item box after the start gives an item right away */
}

/* Draw one item (shared by item boxes and lap completion), Issue #38:
 * - No item if less than ITEM_COOLDOWN_MS since the last one (even if it has already been used).
 * - Empty-handed -> one of the three at random.
 * - Already holding an item -> swap to one of the other two, so the item value always changes; only then does the handset beep and the light change color. */
static void give_item(uint32_t now)
{
    if ((uint32_t)(now - g_t_item) < ITEM_COOLDOWN_MS) {
        return;
    }
    if (g_item == ITEM_NONE) {
        g_item = (uint8_t)(rand() % ITEM_KINDS + 1);
    } else {
        g_item = (uint8_t)((g_item + (uint8_t)(rand() % 2)) % ITEM_KINDS + 1u);   /* 1->2/3, 2->3/1, 3->1/2 */
    }
    g_t_item = now;
    g_new_item = 1;
}

void game_on_zone(zone_t z)
{
    uint32_t now;

    if (!g_started) {
        return;
    }
    now = millis();
    if (z == ZONE_FINISH) {
        /* Count a lap only if all checkpoints were passed in order and the lap took >= LAP_MIN_MS; otherwise ignore it (reversing back over the finish does not count either) */
        if (g_lap < RACE_LAPS && g_next_cp == ZONE_CP1 + CHECKPOINT_COUNT &&
            (uint32_t)(now - g_t_lap) >= LAP_MIN_MS) {
            g_lap++;
            g_t_lap = now;
            g_next_cp = ZONE_CP1;
            /* Issue #38: crossing the finish on laps 1 and 2 gives an item, swapped for a different one if already holding one; the last lap ends the race, so no item */
            if (g_lap < RACE_LAPS) {
                give_item(now);
            }
        }
    } else if (z >= ZONE_CP1 && z < ZONE_CP1 + CHECKPOINT_COUNT) {
        if (z == g_next_cp) {   /* wrong order is ignored; the car must go back and pass the missed one */
            g_next_cp++;
            g_cp_passed++;      /* the handset beeps twice when it sees this change */
        }
    } else if (z == ZONE_TRAP) {
        effects_start(FXF_SPIN);    /* spins for FX_SPIN_MS, same as a banana */
    } else if (z == ZONE_ITEMBOX) {
        give_item(now);             /* Issue #38: an item already held is swapped too */
    }
}

void game_on_item_button(void)
{
    switch (g_item) {
    case ITEM_BOOST:
        effects_start(FXF_BOOST);
        break;
    case ITEM_BANANA:
    case ITEM_CHAOS:
        g_attacks_sent++;       /* the referee attacks the opponent when it sees this value "change" */
        g_last_attack = g_item;
        break;
    default:
        return;                 /* the button does nothing without an item */
    }
    g_item = ITEM_NONE;
}

void game_on_attack(uint8_t seq, uint8_t item)
{
    if (seq == 0 || seq == g_last_seq) {    /* P5: compare with "not equal"; seq goes back to 1 after 255 */
        return;
    }
    g_last_seq = seq;
    if (item == ITEM_BANANA) {
        effects_start(FXF_SPIN);
    } else if (item == ITEM_CHAOS) {
        effects_start(FXF_CHAOS);
    }
    /* the held item is kept when hit */
}

void game_task(void)
{
    effects_task();
}

uint8_t game_lap(void)
{
    return g_lap;
}

/* Next checkpoint to pass (ZONE_CP1.., or ZONE_CP1 + CHECKPOINT_COUNT when all are passed).
 * Only for status printing in test/game and car/main.c; not in game.h (not a public API). */
uint8_t game_next_cp(void)
{
    return g_next_cp;
}

item_t game_item(void)
{
    return (item_t)g_item;
}

uint8_t game_attacks_sent(void)
{
    return g_attacks_sent;
}

uint8_t game_last_attack(void)
{
    return g_last_attack;
}

uint8_t game_fx_flags(void)
{
    return effects_flags();     /* FXF_LINK_LOST is added by S3 itself */
}

uint8_t game_cp_passed(void)
{
    return g_cp_passed;
}

uint8_t game_new_item_event(void)
{
    uint8_t e = g_new_item;

    g_new_item = 0;
    return e;
}
