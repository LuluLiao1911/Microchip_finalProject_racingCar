/* test/game/main.c  Terminal test for the S4 game logic (car/game.c, car/effects.c); corresponds to test/game in the manual.
 * Owner: C. UART 9600 8N1, runs on a single key press (no Enter needed):
 *   G start race   1-2 pass checkpoint CP1-CP2   F cross finish   X hit trap   I item box   U item button
 *   B hit by banana (seq+1)   C hit by chaos (seq+1)
 *   S resend the same seq 5 times   R new race   T statistics over 300 item pickups   P print current state   ? help
 * Prints FX xxx ON/OFF t=... when an effect starts/ends; on ON it also prints how effects_apply() changes the test input.
 * No car needed, only H1 + a USB-to-TTL adapter.
 */
#include <xc.h>
#include "system.h"
#include "pins.h"
#include "protocol.h"
#include "../../car/game.h"
#include "../../car/effects.h"

uint8_t game_next_cp(void);     /* internal function of car/game.c, only for tests, not in game.h */

/* The UART transmit buffer is only 64 bytes and drops characters when full. Before each print, wait until the previous text has been sent (the ISR turns off TXIE when done),
 * so each say() must be <= 64 characters. This blocks the main loop for tens of ms, so it is only for this test program. */
#define say(...)        do { while (PIE1bits.TXIE) { } dbg_printf(__VA_ARGS__); } while (0)

#define LED_HALF_MS     500
#define STATS_ROUNDS    300     /* manual S4, verification 5 */
#define STATS_REPORT    50      /* print progress every 50 rounds */
#define RESEND_TIMES    5       /* manual S4, verification 11 */
#define DEMO_THROTTLE   50      /* test input for effects_apply() */
#define DEMO_STEER      40

static const char *const ITEM_NAME[] = { "NONE", "BOOST", "BANANA", "CHAOS" };
static const uint8_t FX_BIT[] = { FXF_BOOST, FXF_SPIN, FXF_CHAOS };
static const char *const FX_NAME[] = { "BOOST", "SPIN", "CHAOS" };

static uint8_t  attack_seq;     /* simulates the referee's attack_seq: cycles through 1-255 */
static uint8_t  attack_item;
static uint8_t  fx_prev;
static uint32_t fx_t_on[3];

static uint8_t  stats_on, stats_quiet;
static uint16_t stats_round;
static uint16_t stats_count[4];
static uint32_t stats_t;

static const char *item_name(uint8_t i)
{
    return (i <= ITEM_CHAOS) ? ITEM_NAME[i] : "?";
}

static void print_state(void)
{
    uint8_t cp = game_next_cp();

    /* NEXT=CP1 or CP2 is the next checkpoint to pass; prints NEXT=FINISH when all are passed (protocol v3) */
    if (cp >= ZONE_CP1 + CHECKPOINT_COUNT) {
        say("NEXT=FINISH ");
    } else {
        say("NEXT=CP%u ", (unsigned)(cp - ZONE_CP1 + 1));
    }
    say("CPS=%u ", (unsigned)game_cp_passed());   /* v4: running count of checkpoints passed in order; the handset beeps twice when it changes */
    say("LAP=%u ITEM=%s ATTACKS_SENT=%u LAST=%s FX=%02X%s\n",
               (unsigned)game_lap(), item_name((uint8_t)game_item()), (unsigned)game_attacks_sent(),
               item_name(game_last_attack()), (unsigned)game_fx_flags(),
               game_lap() >= RACE_LAPS ? " FINISHED" : "");
}

static void print_apply(void)
{
    int8_t t = DEMO_THROTTLE, s = DEMO_STEER;
    uint8_t cap = PWM_CAP_NORMAL;

    effects_apply(&t, &s, &cap);
    say("  apply: t %d->%d  s %d->%d  cap %u->%u\n",
               DEMO_THROTTLE, t, DEMO_STEER, s, (unsigned)PWM_CAP_NORMAL, (unsigned)cap);
}

/* Check every main loop whether the effect flags changed, and print ON/OFF and the duration */
static void watch_fx(uint32_t now)
{
    uint8_t f = game_fx_flags();
    uint8_t changed = (uint8_t)(f ^ fx_prev);
    uint8_t i;

    if (changed == 0) {
        return;
    }
    for (i = 0; i < 3; i++) {
        if (!(changed & FX_BIT[i]) || stats_quiet) {
            continue;
        }
        if (f & FX_BIT[i]) {
            fx_t_on[i] = now;
            say("FX %s ON t=%lu\n", FX_NAME[i], (unsigned long)now);
            print_apply();
        } else {
            say("FX %s OFF t=%lu (%lu ms)\n", FX_NAME[i], (unsigned long)now,
                       (unsigned long)(uint32_t)(now - fx_t_on[i]));
            print_apply();
        }
    }
    fx_prev = f;
}

static void next_seq(void)
{
    attack_seq++;
    if (attack_seq == 0) {      /* goes back to 1 after 255 (0 means not attacked yet) */
        attack_seq = 1;
    }
}

static void cmd_zone(zone_t z)
{
    uint8_t before = (uint8_t)game_item();

    game_on_zone(z);
    if (z == ZONE_FINISH && game_new_item_event()) {    /* Issue #38: crossing the finish on laps 1 and 2 gives an item */
        say("LAP ITEM=%s (was %s)\n", item_name((uint8_t)game_item()), item_name(before));
    }
    if (z == ZONE_ITEMBOX) {
        if (game_new_item_event()) {
            say("ITEM=%s\n", item_name((uint8_t)game_item()));
        } else {
            say("ITEM=%s (no new item)\n", item_name(before));
        }
    } else {
        print_state();
    }
}

static void cmd_attack(uint8_t item)
{
    next_seq();
    attack_item = item;
    say("ATTACK seq=%u item=%s\n", (unsigned)attack_seq, item_name(item));
    game_on_attack(attack_seq, attack_item);
}

static void cmd_resend(void)
{
    uint8_t before = game_fx_flags();
    uint8_t i;

    if (attack_seq == 0) {
        say("send B or C first\n");
        return;
    }
    game_task();
    for (i = 0; i < RESEND_TIMES; i++) {
        game_on_attack(attack_seq, attack_item);
    }
    say("RESEND seq=%u x%u: %s\n", (unsigned)attack_seq, (unsigned)RESEND_TIMES,
               game_fx_flags() == before ? "no new effect" : "NEW EFFECT (FAIL)");
}

static void cmd_reset(void)
{
    game_reset();
    attack_seq = 0;
    stats_on = 0;
    stats_quiet = 0;
    say("RESET\n");
    print_state();
}

static void stats_start(void)
{
    uint8_t i;

    game_reset();
    game_on_race_start();
    for (i = 0; i < 4; i++) {
        stats_count[i] = 0;
    }
    stats_round = 0;
    stats_on = 1;
    stats_quiet = 1;
    stats_t = millis() - ITEM_COOLDOWN_MS;
    say("STATS %u rounds, %u ms each (about %u s)\n", (unsigned)STATS_ROUNDS,
               (unsigned)ITEM_COOLDOWN_MS, (unsigned)(STATS_ROUNDS * (ITEM_COOLDOWN_MS / 1000u)));
}

/* T: one round of "get item -> use it" every ITEM_COOLDOWN_MS, without blocking the main loop */
static void stats_step(uint32_t now)
{
    if (!stats_on || (uint32_t)(now - stats_t) < ITEM_COOLDOWN_MS) {
        return;
    }
    game_on_zone(ZONE_ITEMBOX);
    if (!game_new_item_event()) {
        return;                 /* cooldown is still 1 ms short: try again in the next loop */
    }
    stats_t = now;
    stats_count[game_item()]++;
    stats_round++;
    game_on_item_button();
    if (stats_round % STATS_REPORT == 0 && stats_round != 0) {
        say("  %u/%u\n", (unsigned)stats_round, (unsigned)STATS_ROUNDS);
    }
    if (stats_round >= STATS_ROUNDS) {
        stats_on = 0;
        say("STATS BOOST=%u BANANA=%u CHAOS=%u (each 85-115)\n",
                   stats_count[ITEM_BOOST], stats_count[ITEM_BANANA], stats_count[ITEM_CHAOS]);
        game_reset();
        game_task();
        fx_prev = game_fx_flags();
        stats_quiet = 0;
    }
}

static void cmd_help(void)
{
    say("G start  1-2 CP1-CP2  F finish  X trap  I itembox  U use\n");
    say("B banana  C chaos  S resend  R reset  T stats  P state\n");
}

static void run_key(char c)
{
    if (stats_on && c != 'R' && c != 'r') {
        say("stats running, R to stop\n");
        return;
    }
    switch (c) {
    case 'G': case 'g':
        game_on_race_start();
        say("RACE START t=%lu\n", (unsigned long)millis());
        break;
    case '1': case '2':
        cmd_zone((zone_t)(ZONE_CP1 + (c - '1')));
        break;
    case 'F': case 'f':
        cmd_zone(ZONE_FINISH);
        break;
    case 'X': case 'x':
        game_on_zone(ZONE_TRAP);
        game_task();
        watch_fx(millis());     /* print FX SPIN ON first, then the state */
        print_state();
        break;
    case 'I': case 'i':
        cmd_zone(ZONE_ITEMBOX);
        break;
    case 'U': case 'u':
        game_on_item_button();
        game_task();
        watch_fx(millis());     /* print FX ON first, then the state */
        print_state();
        break;
    case 'B': case 'b':
        cmd_attack(ITEM_BANANA);
        break;
    case 'C': case 'c':
        cmd_attack(ITEM_CHAOS);
        break;
    case 'S': case 's':
        cmd_resend();
        break;
    case 'R': case 'r':
        cmd_reset();
        break;
    case 'T': case 't':
        stats_start();
        break;
    case 'P': case 'p':
        print_state();
        break;
    case '\r': case '\n': case ' ':
        break;
    default:
        cmd_help();
        break;
    }
}

int main(void)
{
    uint32_t now, t_led;
    int16_t c;

    system_init();
    game_reset();
    say("GAME TEST NODE=%u LAP_MIN=%u COOLDOWN=%u\n",
        (unsigned)NODE_ID, (unsigned)LAP_MIN_MS, (unsigned)ITEM_COOLDOWN_MS);
    say("BOOST=%u SPIN=%u CHAOS=%u\n",
        (unsigned)FX_BOOST_MS, (unsigned)FX_SPIN_MS, (unsigned)FX_CHAOS_MS);
    cmd_help();
    t_led = millis();

    for (;;) {
        c = dbg_getc();
        if (c >= 0) {
            run_key((char)c);
        }
        game_task();
        now = millis();
        watch_fx(now);
        stats_step(now);
        if ((uint32_t)(now - t_led) >= LED_HALF_MS) {
            t_led += LED_HALF_MS;
            PIN_LED_STATUS = !PIN_LED_STATUS;
        }
    }
}
