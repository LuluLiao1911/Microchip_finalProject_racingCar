/* test/rfid/main.c  Terminal test for the H3 RFID reader (car/rfid.c, car/zones.c); corresponds to test/rfid in the manual.
 * Owner: C. Hardware: own H1 + RF-C1 (RC522 on J7) + a USB-to-TTL adapter. UART 9600 8N1, runs on a single key press:
 *   v print the RC522 version (verification 1)
 *   u read a card once; print the UID, the zone and a line that can be pasted into zones.c (verifications 2, 7)
 *   d read 10 times in a row and print how many reads succeeded (read-distance table of verification 3)
 *   c turn continuous mode on/off: call rfid_poll() every RFID_POLL_MS and print ZONE xxx when a zone is just entered (verifications 4, 5, 7)
 *   m print the longest rfid_poll() run time in continuous mode, separately for no card / card present (verification 6), then reset it
 *   ? help
 */
#include "system.h"
#include "pins.h"
#include "protocol.h"
#include "../../car/rfid.h"
#include "../../car/zones.h"

uint8_t rfid_read_raw(uint8_t uid[4]);  /* internal function of car/rfid.c, only for tests, not in rfid.h */

#define LED_HALF_MS     500
#define READ_TIMES      10      /* manual H3, verifications 2 and 3: 10 times per card / per distance */
#define UID_LEN         4
#define TMR0_START      6       /* CLAUDE.md section 5: TMR0L += 6 on every interrupt, 250 counts = 1 ms */
#define TMR0_TICK_US    4       /* 32 MHz / 4 / prescaler 32 = 250 kHz -> 4 us */
#define US_PER_MS       1000u
#define VER_A           0x91
#define VER_B           0x92
#define VER_CLONE       0x82    /* compatible chip (not original NXP); tested on 2026-12-12, reads cards normally */

/* ordered by zone_t value (protocol v2: 0-7) */
static const char *const ZONE_NAME[] = { "NONE", "FINISH", "ITEMBOX", "TRAP", "CP1", "CP2", "CP3", "CP4" };
/* order of ZONE_CARDS (labels on the back of the cards), see car/zones.c */
static const char *const CARD_NAME[ZONE_CARD_COUNT] = {
    "F-1", "F-2", "F-3", "F-4", "CP1-1", "CP1-2", "CP1-3", "CP1-4", "CP2-1", "CP2-2", "CP2-3",
    "I-A", "I-B", "T-1"
};

static const char *zone_name(uint8_t z)
{
    return (z < sizeof ZONE_NAME / sizeof ZONE_NAME[0]) ? ZONE_NAME[z] : "?";
}

static uint8_t  cont_on;
static uint32_t t_poll;
static uint32_t max_us_nocard, max_us_card;
static uint8_t  unk_uid[UID_LEN];
static uint32_t unk_ms;
static uint8_t  unk_shown;

/* Time in microseconds: millis() + how far TMR0L has counted. Used to time rfid_poll() (tests only) */
static uint32_t now_us(void)
{
    uint32_t ms;
    uint8_t t;

    do {
        ms = millis();
        t = TMR0L;
    } while (ms != millis());
    return ms * US_PER_MS + (uint32_t)(uint8_t)(t - TMR0_START) * TMR0_TICK_US;
}

static int8_t find_card(const uint8_t uid[UID_LEN])
{
    uint8_t i, j;

    for (i = 0; i < ZONE_CARD_COUNT; i++) {
        for (j = 0; j < UID_LEN && ZONE_CARDS[i].uid[j] == uid[j]; j++) {
        }
        if (j == UID_LEN) {
            return (int8_t)i;
        }
    }
    return -1;
}

static void print_uid(const uint8_t uid[UID_LEN])
{
    dbg_printf("%02X%02X%02X%02X", uid[0], uid[1], uid[2], uid[3]);
}

static uint8_t ver_ok(uint8_t v)
{
    return (uint8_t)(v == VER_A || v == VER_B || v == VER_CLONE);
}

static void cmd_version(void)
{
    uint8_t v = rfid_version();

    dbg_printf("RC522 VER=0x%02X %s\n", v, ver_ok(v) ? "OK" : "FAIL (check J7 wiring)");
}

static void cmd_read_once(void)
{
    uint8_t uid[UID_LEN];
    int8_t k;

    if (!rfid_read_raw(uid)) {
        dbg_printf("NO CARD\n");
        return;
    }
    k = find_card(uid);
    if (k < 0) {
        dbg_printf("UNKNOWN UID=");
        print_uid(uid);
        dbg_printf("\n  { {0x%02X, 0x%02X, 0x%02X, 0x%02X}, ZONE_ },\n", uid[0], uid[1], uid[2], uid[3]);
        return;
    }
    dbg_printf("UID=");
    print_uid(uid);
    dbg_printf(" ZONE=%s CARD=%s\n", zone_name(ZONE_CARDS[k].zone), CARD_NAME[k]);
}

static void cmd_read_n(void)
{
    uint8_t uid[UID_LEN], i, hits = 0;

    for (i = 0; i < READ_TIMES; i++) {
        hits = (uint8_t)(hits + rfid_read_raw(uid));
    }
    dbg_printf("READ %u/%u\n", (unsigned)hits, (unsigned)READ_TIMES);
}

static void cmd_max(void)
{
    dbg_printf("POLL MAX nocard=%lu us (<=6000) card=%lu us (<=8000)\n",
               (unsigned long)max_us_nocard, (unsigned long)max_us_card);
    max_us_nocard = max_us_card = 0;
}

/* Cards not in the table: the same card held in place is only printed once */
static void report_unknown(const uint8_t uid[UID_LEN], uint32_t now)
{
    uint8_t same = unk_shown && unk_uid[0] == uid[0] && unk_uid[1] == uid[1] &&
                   unk_uid[2] == uid[2] && unk_uid[3] == uid[3];

    if (!same || (uint32_t)(now - unk_ms) >= ZONE_DEBOUNCE_MS) {
        dbg_printf("UNKNOWN UID=");
        print_uid(uid);
        dbg_printf(" -> ZONE_NONE\n");
    }
    unk_uid[0] = uid[0];
    unk_uid[1] = uid[1];
    unk_uid[2] = uid[2];
    unk_uid[3] = uid[3];
    unk_ms = now;
    unk_shown = 1;
}

static void cont_step(uint32_t now)
{
    uint8_t uid[UID_LEN];
    uint32_t t0, dt;
    zone_t z;

    if (!cont_on || (uint32_t)(now - t_poll) < RFID_POLL_MS) {
        return;
    }
    t_poll += RFID_POLL_MS;
    t0 = now_us();
    z = rfid_poll();
    dt = now_us() - t0;

    if (rfid_last_uid(uid)) {
        if (dt > max_us_card) {
            max_us_card = dt;
        }
        if (find_card(uid) < 0) {
            report_unknown(uid, now);
        }
    } else if (dt > max_us_nocard) {
        max_us_nocard = dt;
    }
    if (z != ZONE_NONE) {
        dbg_printf("ZONE %s t=%lu\n", zone_name((uint8_t)z), (unsigned long)now);
    }
}

static void cmd_help(void)
{
    dbg_printf("v version  u read  d read x10  c continuous on/off  m max time\n");
}

int main(void)
{
    uint32_t now, t_led;
    int16_t c;
    uint8_t v;

    system_init();
    rfid_init();
    v = rfid_version();
    dbg_printf("RFID SELFTEST NODE=%u VER=0x%02X %s\n", (unsigned)NODE_ID, v,
               ver_ok(v) ? "OK" : "FAIL");
    cmd_help();
    t_led = millis();

    for (;;) {
        c = dbg_getc();
        switch (c) {
        case -1:
            break;
        case 'v': case 'V':
            cmd_version();
            break;
        case 'u': case 'U':
            cmd_read_once();
            break;
        case 'd': case 'D':
            cmd_read_n();
            break;
        case 'c': case 'C':
            cont_on = (uint8_t)!cont_on;
            t_poll = millis();
            max_us_nocard = max_us_card = 0;
            dbg_printf("CONTINUOUS %s\n", cont_on ? "ON" : "OFF");
            break;
        case 'm': case 'M':
            cmd_max();
            break;
        case '\r': case '\n': case ' ':
            break;
        default:
            cmd_help();
            break;
        }
        now = millis();
        cont_step(now);
        if ((uint32_t)(now - t_led) >= LED_HALF_MS) {
            t_led += LED_HALF_MS;
            PIN_LED_STATUS = !PIN_LED_STATUS;
        }
    }
}
