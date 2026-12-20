/* referee/main.c  Owner: A (S6), MPLAB X configuration: ref (NODE_ID=5)
 * Release build: DEBUG=0, REF_STUB=0 (UART connects to the DFPlayer; LCD, start lights and sound use the real drivers).
 * Testing at home: DEBUG=1, REF_STUB=1; LCD, lights and sound are printed to the terminal instead, and sending s from the terminal acts as the start button. */
#include <stdint.h>
#include <string.h>
#include "../common/system.h"
#include "../common/protocol.h"
#include "../common/pins.h"
#include "../common/nrf24.h"
#include "lcd.h"
#include "lights.h"
#include "audio.h"

#ifndef REF_STUB
#define REF_STUB 0
#endif
#if NODE_ID != NODE_REF
#error "referee/main.c only works with NODE_ID=5 (ref configuration)"
#endif
#if REF_STUB && !DEBUG
#error "REF_STUB=1 needs the terminal, so also set DEBUG=1"
#endif
#if !REF_STUB && DEBUG
#error "Release build needs DEBUG=0: the UART is connected to the DFPlayer"
#endif
#if RACE_LAPS > 9
#error "The LCD has only one digit for the lap count, so RACE_LAPS must not exceed 9"
#endif

#define LCD_REFRESH_MS  200u
#define LED_OK_MS       500u        /* status LED: 1 Hz blink if RF is OK, 4 Hz blink if the RF self-test failed */
#define LED_FAIL_MS     125u

static const uint8_t car_channel[2] = { RF_CH_CAR1, RF_CH_CAR2 };
/* red lights to turn on for countdown n (3, 2, 1); index 0 is unused */
static const uint8_t count_lights[4] = {
    0, LIGHT_RED1 | LIGHT_RED2 | LIGHT_RED3, LIGHT_RED1 | LIGHT_RED2, LIGHT_RED1
};

static uint8_t state, race_id, countdown, winner, lcd_force, lcd_pending, next_car;
static uint8_t lap[2], attack_seq[2], attack_item[2], last_seen[2], linked[2];
static uint8_t last_item[2];                        /* item in the last report; play SND_ITEM when it goes from none to some */
static uint8_t sent[2], acked[2];
static uint32_t last_ok[2], t_step, t_start, t_end, t_btn, t_poll, t_lcd;
static char rows[2][17];

/* ---- Display, lights, sound: the release build uses the drivers, the REF_STUB build prints to the terminal ---- */
#if !REF_STUB

static void ui_init(void) { lcd_init(); lights_init(); audio_init(); }
static void ui_lcd(uint8_t row, const char *s) { lcd_print_at(row, 0, s); }
static void ui_lights(uint8_t mask) { lights_set(mask); }
static void ui_sound(uint8_t snd) { audio_play(snd); }

#else

#define PEND_LIGHTS 0x01
#define PEND_ROW0   0x02
#define PEND_ROW1   0x04
#define PEND_STAT   0x08
#define QUEUE_ROOM  60u             /* the UART transmit buffer is 64 bytes; wait if the text is not expected to fit */
static char shadow[2][17];
static uint8_t dbg_pend, shown_mask, snd_q[4], snd_n;
static uint16_t backlog;
static uint32_t t_bl, t_stat;

static void ui_init(void) { }
static void ui_lcd(uint8_t row, const char *s)
{
    if (memcmp(shadow[row], s, 16) != 0) {
        memcpy(shadow[row], s, 16);
        dbg_pend |= (uint8_t)(PEND_ROW0 << row);
    }
}
static void ui_lights(uint8_t mask) { shown_mask = mask; dbg_pend |= PEND_LIGHTS; }
static void ui_sound(uint8_t snd) { if (snd_n < sizeof snd_q) { snd_q[snd_n++] = snd; } }

/* Print at most one line per loop; use the estimated free UART space to avoid losing characters when the buffer is full */
static void stub_task(uint32_t now)
{
    uint32_t el = now - t_bl;
    uint8_t i;

    t_bl = now;
    el -= el / 10u;                 /* 9600 baud ~= 0.96 byte/ms, use 0.9 to be safe */
    backlog = (el >= backlog) ? 0 : (uint16_t)(backlog - el);
    if ((uint32_t)(now - t_stat) >= 1000u) {
        t_stat += 1000u;
        dbg_pend |= PEND_STAT;
    }
    if ((dbg_pend & PEND_LIGHTS) && backlog + 20u <= QUEUE_ROOM) {
        dbg_pend &= (uint8_t)~PEND_LIGHTS;
        dbg_printf("LIGHT %s %s %s %s\n", (shown_mask & LIGHT_RED1) ? "R1" : "--",
                   (shown_mask & LIGHT_RED2) ? "R2" : "--", (shown_mask & LIGHT_RED3) ? "R3" : "--",
                   (shown_mask & LIGHT_GREEN) ? "GO" : "--");
        backlog += 20u;
    } else if (snd_n != 0 && backlog + 8u <= QUEUE_ROOM) {
        dbg_printf("SND %u\n", (unsigned)snd_q[0]);
        for (i = 1; i < snd_n; i++) {
            snd_q[i - 1] = snd_q[i];
        }
        snd_n--;
        backlog += 8u;
    } else if ((dbg_pend & (PEND_ROW0 | PEND_ROW1)) && backlog + 26u <= QUEUE_ROOM) {
        i = (dbg_pend & PEND_ROW0) ? 0u : 1u;
        dbg_pend &= (uint8_t)~(PEND_ROW0 << i);
        dbg_printf("LCD%u |%s|\n", (unsigned)i, shadow[i]);
        backlog += 26u;
    } else if ((dbg_pend & PEND_STAT) && backlog + 40u <= QUEUE_ROOM) {
        dbg_pend &= (uint8_t)~PEND_STAT;
        dbg_printf("STAT C1 tx=%u ok=%u C2 tx=%u ok=%u\n", (unsigned)sent[0], (unsigned)acked[0],
                   (unsigned)sent[1], (unsigned)acked[1]);
        sent[0] = sent[1] = acked[0] = acked[1] = 0;
        backlog += 40u;
    }
}

#endif

/* ---- LCD display (manual S6, section 5): always overwrite all 16 characters, never use lcd_clear() ---- */
static char digit(uint8_t v) { return (char)('0' + (v > 9u ? 9u : v)); }

static void put_text(char *row, uint8_t col, const char *s)
{
    while (*s && col < 16u) {
        row[col++] = *s++;
    }
}

static void put_time(char *row, uint8_t col, uint32_t ms)
{
    uint32_t s = ms / 1000u;

    if (s > 5999u) {
        s = 5999u;
    }
    row[col]     = digit((uint8_t)(s / 600u));
    row[col + 1] = digit((uint8_t)((s / 60u) % 10u));
    row[col + 2] = ':';
    row[col + 3] = digit((uint8_t)((s % 60u) / 10u));
    row[col + 4] = digit((uint8_t)(s % 10u));
}

static void build_rows(uint32_t now)
{
    uint8_t i, c;

    memset(rows[0], ' ', 16);
    memset(rows[1], ' ', 16);
    rows[0][16] = rows[1][16] = '\0';
    for (i = 0; i < 2u; i++) {
        c = (uint8_t)(i * 8u);
        rows[0][c] = 'C';
        rows[0][c + 1] = (char)('1' + i);
        if (linked[i]) {
            rows[0][c + 3] = 'L';
            rows[0][c + 4] = digit(lap[i]);
            rows[0][c + 5] = '/';
            rows[0][c + 6] = digit(RACE_LAPS);
        } else {
            rows[0][c + 3] = rows[0][c + 4] = '-';
        }
    }
    switch (state) {
    case RACE_IDLE:
        put_text(rows[1], 0, "PRESS START");
        break;
    case RACE_COUNTDOWN:
        rows[1][0] = digit(countdown);
        break;
    case RACE_RUNNING:
        put_text(rows[1], 0, "RACE ");
        put_time(rows[1], 5, (uint32_t)(now - t_start));
        break;
    default:
        put_text(rows[1], 0, "CAR? WINS!");
        rows[1][3] = (char)('1' + winner);
        put_time(rows[1], 11, (uint32_t)(t_end - t_start));
        break;
    }
}

/* ---- State transitions: lights and sound are triggered once, only at this moment ---- */
static void enter_idle(void)
{
    state = RACE_IDLE;
    countdown = 0;
    lap[0] = lap[1] = 0;
    ui_lights(0);
    lcd_force = 1;
}

static void enter_countdown(uint32_t now)
{
    uint8_t i;

    race_id++;
    for (i = 0; i < 2u; i++) {
        lap[i] = 0;
        attack_seq[i] = 0;
        attack_item[i] = ITEM_BANANA;
        last_seen[i] = 0;
        last_item[i] = ITEM_NONE;
    }
    state = RACE_COUNTDOWN;
    countdown = 3;
    t_step = now;
    ui_lights(count_lights[countdown]);
    ui_sound(SND_COUNTDOWN);
    lcd_force = 1;
}

static void enter_running(uint32_t now)
{
    state = RACE_RUNNING;
    t_start = now;
    ui_lights(LIGHT_GREEN);
    ui_sound(SND_GO);
    lcd_force = 1;
}

static void enter_finished(uint8_t car, uint32_t now)
{
    state = RACE_FINISHED;
    winner = car;
    t_end = now;
    ui_sound(SND_WIN);
    lcd_force = 1;
}

static void on_start_key(uint32_t now)
{
    if (state == RACE_IDLE) {
        enter_countdown(now);
    } else if (state == RACE_FINISHED) {
        enter_idle();
    }
}

static void countdown_task(uint32_t now)
{
    if (state != RACE_COUNTDOWN || (uint32_t)(now - t_step) < COUNTDOWN_STEP_MS) {
        return;
    }
    t_step += COUNTDOWN_STEP_MS;
    countdown--;
    if (countdown == 0) {
        enter_running(now);
    } else {
        ui_lights(count_lights[countdown]);
        ui_sound(SND_COUNTDOWN);
        lcd_force = 1;
    }
}

/* ---- Wireless: poll the two cars in turn, collect reports, forward attacks ---- */
static void poll_car(uint8_t i, uint32_t now)
{
    ref_cmd_t cmd;
    car_report_t rep;
    uint8_t ack[32], len = 0, other = (uint8_t)(i ^ 1u);

    cmd.type = PKT_REF_CMD;
    cmd.race_id = race_id;
    cmd.race_state = state;
    cmd.countdown = (state == RACE_COUNTDOWN) ? countdown : 0;
    cmd.attack_seq = attack_seq[i];
    cmd.attack_item = attack_item[i];
    nrf_set_channel(car_channel[i]);
    sent[i]++;
    if (nrf_send(&cmd, sizeof cmd, ack, &len) != NRF_OK || len != sizeof rep || ack[0] != PKT_CAR_REPORT) {
        return;
    }
    memcpy(&rep, ack, sizeof rep);
    acked[i]++;
    last_ok[i] = now;
    if (!linked[i]) {
        linked[i] = 1;
        lcd_force = 1;
    }
    if (rep.race_id != race_id) {                   /* report is not from this race: ignore both its laps and its attacks */
        return;
    }
    if ((state == RACE_COUNTDOWN || state == RACE_RUNNING) && lap[i] != rep.lap) {
        lap[i] = rep.lap;
        lcd_force = 1;
    }
    if (state == RACE_RUNNING && rep.item != ITEM_NONE && rep.item != last_item[i]) {
        ui_sound(SND_ITEM);                         /* got an item */
    }
    last_item[i] = rep.item;
    if (rep.attacks_sent != last_seen[i]) {         /* differs from last time: forward it to the opponent once */
        last_seen[i] = rep.attacks_sent;
        if (rep.last_attack == ITEM_BANANA || rep.last_attack == ITEM_CHAOS) {
            attack_seq[other] = (attack_seq[other] == 255u) ? 1u : (uint8_t)(attack_seq[other] + 1u);
            attack_item[other] = rep.last_attack;
        }
    }
    if (state == RACE_RUNNING && lap[i] >= RACE_LAPS) {
        enter_finished(i, now);
    }
}

void main(void)
{
    const uint8_t addr[RF_ADDR_LEN] = RF_ADDR_REF_INIT;
    uint8_t rf_ok, i, busy, led_on = 0;
    uint32_t now, t_led;

    system_init();
    ui_init();
    nrf_init_ptx(RF_CH_CAR1, addr);
    rf_ok = (uint8_t)(nrf_read_reg(NRF_REG_CONFIG) == NRF_CFG_PTX && nrf_read_reg(NRF_REG_RF_CH) == RF_CH_CAR1);
    dbg_printf("REF SELFTEST RF=%s\n", rf_ok ? "OK" : "FAIL");

    now = millis();
    t_btn = (uint32_t)(now - BTN_DEBOUNCE_MS);
    t_poll = t_lcd = t_led = now;
#if REF_STUB
    t_stat = t_bl = now;
    backlog = 22u;                                  /* the SELFTEST line just printed is still in the UART buffer */
#endif
    g_in1_edge = 0;
    enter_idle();

    while (1) {
        now = millis();
        busy = 0;

        if (g_in1_edge) {                           /* start button: debounced here */
            g_in1_edge = 0;
            if ((uint32_t)(now - t_btn) >= BTN_DEBOUNCE_MS) {
                t_btn = now;
                on_start_key(now);
            }
        }
#if REF_STUB
        {
            int16_t ch = dbg_getc();

            if (ch == 's' || ch == 'S') {
                on_start_key(now);
            }
        }
#endif
        countdown_task(now);

        if ((uint32_t)(now - t_poll) >= REF_POLL_PERIOD_MS) {
            t_poll += REF_POLL_PERIOD_MS;
            if ((uint32_t)(now - t_poll) >= REF_POLL_PERIOD_MS) {
                t_poll = now;                       /* more than one period behind: resynchronize */
            }
            poll_car(next_car, now);
            next_car ^= 1u;
            busy = 1;
        }
        for (i = 0; i < 2u; i++) {
            if (linked[i] && (uint32_t)(now - last_ok[i]) >= REF_LINK_TIMEOUT_MS) {
                linked[i] = 0;
                lcd_force = 1;
            }
        }

        if (!busy) {                                /* write at most one LCD line per loop (<= 2 ms) */
            if (lcd_force || (uint32_t)(now - t_lcd) >= LCD_REFRESH_MS) {
                lcd_force = 0;
                t_lcd = now;
                build_rows(now);
                lcd_pending = 3;
            }
            if (lcd_pending & 1u) {
                lcd_pending &= (uint8_t)~1u;
                ui_lcd(0, rows[0]);
            } else if (lcd_pending & 2u) {
                lcd_pending &= (uint8_t)~2u;
                ui_lcd(1, rows[1]);
            }
        }
#if REF_STUB
        stub_task(now);
#endif
        if ((uint32_t)(now - t_led) >= (rf_ok ? LED_OK_MS : LED_FAIL_MS)) {
            t_led = now;
            led_on ^= 1u;
            PIN_LED_STATUS = led_on;
        }
    }
}
