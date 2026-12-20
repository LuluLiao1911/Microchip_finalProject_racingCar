/* car/main.c - S3 car main program: handset and referee radio, RFID, game logic, motors, lights.
 *
 * UART_STUB=1  : bench test of one car with UART keys instead of the radio (first half of this file).
 * UART_STUB=0  : the real car program (second half).
 *   FREE_DRIVE=1 : no referee needed, always RUNNING. UART keys: i = new race,
 *                  b = hit by banana, c = hit by chaos.
 *   FREE_DRIVE=0 : the referee controls the race.
 *   Both         : m = print max loop time and max rfid_poll() time, then clear them.
 * The demo build uses UART_STUB=0 and FREE_DRIVE=0.
 */
#include "system.h"
#include "protocol.h"
#include "drive.h"
#include "battery.h"
#include "fx.h"

#ifndef UART_STUB
#define UART_STUB 0
#endif
#ifndef FREE_DRIVE
#define FREE_DRIVE 0
#endif

#if UART_STUB
/* ======================== bench test without radio ======================== */
static int8_t throttle, steer;
static uint8_t state;
static uint32_t last_ctrl, last_sample, loop_max;
static uint16_t mv;
static uint8_t old_color = 255, old_rate;

static uint8_t sending = 1, timed_run;
static uint32_t run_start;

static void motion(int8_t t, int8_t s)
{
    sending = 1;
    timed_run = 0;
    throttle = t;
    steer = s;
}

static void input(int16_t key, uint32_t now)
{
    switch (key) {
    case '0': case '1': case '2': case '3':
        state = (uint8_t)(key - (int)'0');
        motion(0, 0);
        break;
    case 'w': motion(40, 0); break;
    case 's': motion(-40, 0); break;
    case 'a': motion(20, -20); break;
    case 'd': motion(20, 20); break;
    case ' ': motion(0, 0); drive_stop(); break;
    case 'q': sending = 0; timed_run = 0; break;
    case 't':
        if (state == RACE_RUNNING) {
            motion(100, 0);
            timed_run = 1;
            run_start = now;
        }
        break;
    case 'm': dbg_printf("MAX_LOOP=%lu ms VBAT=%u mV\n",
                         (unsigned long)loop_max, (unsigned)mv); break;
    }
}


int main(void)
{
    system_init();
    drive_init();
    battery_init();
    fx_init();
    mv = battery_mv();
    uint32_t previous = millis();
    dbg_printf("CAR%d SELFTEST RF=STUB RFID=NONE VBAT=%u mV\n",
               NODE_ID, (unsigned)mv);
    last_ctrl = last_sample = previous;
    uint8_t driving = 0;
    for (;;) {
        uint32_t now = millis();
        uint32_t elapsed = now - previous;
        previous = now;
        if (elapsed > loop_max) loop_max = elapsed;
        input(dbg_getc(), now);
        if (now - last_sample >= CTRL_TX_PERIOD_MS) {
            last_sample = now;
            mv = battery_mv();
            if (sending) last_ctrl = now;
        }
        if (timed_run && now - run_start >= 2000u) {
            motion(0, 0);
            drive_stop();
        }
        uint8_t lost = now - last_ctrl >= CAR_CTRL_TIMEOUT_MS;
        uint8_t enable = state == RACE_RUNNING && !lost && mv >= 6800u;
        if (enable) {
            uint32_t cap = (uint32_t)PWM_CAP_NORMAL * VBAT_REF_MV / mv;
            drive_set_cap((uint8_t)(cap > 100u ? 100u : cap));
            drive_set(throttle, steer);
        } else if (driving) {
            drive_stop();
            if (lost) dbg_printf("CTRL LOST dt=%lu ms\n", (unsigned long)(now-last_ctrl));
        }
        driving = enable;
        uint8_t color;
        uint8_t rate = 0;

        if (lost) {
            color = COLOR_WHITE;
            rate = 4;
        }
        else if (state == RACE_COUNTDOWN) {
            color = COLOR_RED;
        }
        else if (state == RACE_RUNNING) {
            color = COLOR_OFF;
        }
        else {
            // RACE_IDLE or RACE_FINISHED
            color = COLOR_BLUE;
        }

        if (color != old_color || rate != old_rate) {
            fx_show(color, rate);
            old_color = color;
            old_rate = rate;
        }
        drive_task();
        fx_task();
    }
}

#else
/* ============================ real car program ============================ */
#include "nrf24.h"
#include "rfid.h"
#include "game.h"
#include "effects.h"
#include <string.h>

#if NODE_ID != NODE_CAR1 && NODE_ID != NODE_CAR2
#error "NODE_ID must be 1 (car 1) or 2 (car 2)"
#endif
#if NODE_ID == NODE_CAR1
#define CAR_CHANNEL     RF_CH_CAR1
#else
#define CAR_CHANNEL     RF_CH_CAR2
#endif

#define RX_BURST        3u      /* nRF RX FIFO depth */
#define VBAT_LOW_MV     6800u   /* motors stay off below this */
#define REPORT_MS       2000u
#define LOG_GAP_MS      80u     /* one line must leave the 64-byte UART buffer before the next */

extern uint8_t game_next_cp(void);      /* test helper in game.c, not in game.h */

static int8_t   throttle, steer;
static uint8_t  connected, presses_seen;
static uint8_t  state = RACE_IDLE, race_id, race_started;
static uint8_t  radio_ok, rfid_ok, driving;
static uint32_t last_ctrl, last_ref;
static uint16_t mv;

/* diagnostics */
static uint16_t rx_ctrl, rx_ref;
static uint8_t  loop_max, rfid_max, event, last_zone;
static uint16_t lost_ms;        /* handset silence when the link was declared lost; 0 = nothing to print */
static uint32_t log_time;

static const char *const ZONE_NAME[]  = { "-", "FINISH", "ITEMBOX", "TRAP", "CP1", "CP2", "CP3", "CP4" };
static const char *const STATE_NAME[] = { "IDLE", "COUNT", "RUN", "END" };

/* ---- radio ---- */
static void queue_status(uint8_t pickup) /* pipe 1: car -> handset */
{
    car_status_t s;

    s.type = PKT_CAR_STATUS;
    /* Report a fresh pickup once even if this packet also used it. */
    s.item = pickup != ITEM_NONE ? pickup : (uint8_t)game_item();
    s.fx_flags = game_fx_flags();
    if (!connected) {
        s.fx_flags |= FXF_LINK_LOST;
    }
    s.lap = game_lap();
    s.race_state = state;
    s.cp_passed = game_cp_passed();
    nrf_set_ack(RF_PIPE_CTRL, &s, sizeof s);
}

static void queue_report(void)          /* pipe 2: car -> referee */
{
    car_report_t r;

    r.type = PKT_CAR_REPORT;
    r.race_id = race_id;
    r.lap = game_lap();
    r.attacks_sent = game_attacks_sent();
    r.last_attack = game_last_attack();
    r.item = (uint8_t)game_item();
    nrf_set_ack(RF_PIPE_REF, &r, sizeof r);
}

static void set_state(uint8_t s)
{
    if (s == state) {
        return;
    }
    state = s;
    event = 1;
    /* Once per race: a short referee dropout must not clear the checkpoints. */
    if (s == RACE_RUNNING && !race_started) {
        race_started = 1;
        game_on_race_start();
    }
}

static uint8_t on_ctrl(const ctrl_pkt_t *p, uint32_t now)
{
    uint8_t pickup = ITEM_NONE;
    if (p->throttle < -100 || p->throttle > 100 || p->steer < -100 || p->steer > 100) {
        return ITEM_NONE;
    }
    /* Read and clear the pickup event before the button can consume the item. */
    if (game_new_item_event()) {
        pickup = (uint8_t)game_item();
    }
    throttle = p->throttle;
    steer = p->steer;
    last_ctrl = now;
    rx_ctrl++;
    if (!connected) {                   /* first packet after (re)connect: only take the baseline */
        connected = 1;
        presses_seen = p->item_presses;
    } else if (p->item_presses != presses_seen) {
        presses_seen = p->item_presses;
        if (state == RACE_RUNNING) {
            game_on_item_button();
        }
    }
    return pickup;
}

static void on_ref(const ref_cmd_t *p, uint32_t now)
{
    if (p->race_state > RACE_FINISHED) {
        return;
    }
    last_ref = now;
    rx_ref++;
#if !FREE_DRIVE
    if (p->race_id != race_id) {
        race_id = p->race_id;
        race_started = 0;
        game_reset();
    }
    set_state(p->race_state);
    game_on_attack(p->attack_seq, p->attack_item);
#endif
}

static void radio_task(uint32_t now)
{
    uint8_t pipe, len, i, data[32];
    ctrl_pkt_t ctrl;
    ref_cmd_t ref;

    for (i = 0; i < RX_BURST && nrf_available(&pipe); i++) {
        len = nrf_read(data);
        if (pipe == RF_PIPE_CTRL) {
            uint8_t pickup = ITEM_NONE;
            if (len == sizeof ctrl && data[0] == PKT_CTRL) {
                memcpy(&ctrl, data, sizeof ctrl);
                pickup = on_ctrl(&ctrl, now);
            }
            queue_status(pickup);
        } else if (pipe == RF_PIPE_REF) {
            if (len == sizeof ref && data[0] == PKT_REF_CMD) {
                memcpy(&ref, data, sizeof ref);
                on_ref(&ref, now);
            }
            queue_report();
        }
    }
    if (g_nrf_irq) {
        nrf_clear_irq();
    }
}

/* ---- motors, light ---- */
static void motor_update(void)
{
    int8_t t = throttle, s = steer;
    uint8_t cap = PWM_CAP_NORMAL;
    uint32_t scaled;

    if (state != RACE_RUNNING || !connected || mv < VBAT_LOW_MV) {
        if (driving) {
            drive_stop();
            driving = 0;
        }
        return;
    }
    effects_apply(&t, &s, &cap);
    scaled = (uint32_t)cap * VBAT_REF_MV / mv;
    drive_set_cap((uint8_t)(scaled > 100u ? 100u : scaled));
    drive_set(t, s);
    driving = 1;
}

static void light_update(void)          /* priority: CLAUDE.md section 9 */
{
    static uint8_t old_color = 0xFF, old_hz;
    uint8_t fx = game_fx_flags(), color, hz = 0;

    if (!connected)                      { color = COLOR_WHITE;  hz = 4; }
    else if (fx & FXF_SPIN)              { color = COLOR_RED;    hz = 8; }
    else if (fx & FXF_CHAOS)             { color = COLOR_PURPLE; hz = 4; }
    else if (fx & FXF_BOOST)             { color = COLOR_GREEN;  hz = 8; }
    else if (game_item() != ITEM_NONE)   { color = ITEM_COLOR(game_item()); }
    else if (state == RACE_COUNTDOWN)    { color = COLOR_RED; }
    else if (state == RACE_RUNNING)      { color = COLOR_OFF; }
    else                                 { color = COLOR_BLUE; }

    if (color != old_color || hz != old_hz) {
        old_color = color;
        old_hz = hz;
        fx_show(color, hz);
    }
}

/* Log a line when the item or an effect changes. The buzzer is on the handset (controller/beep.c). */
static void event_update(void)
{
    static uint8_t old_fx, old_item;
    uint8_t fx = game_fx_flags(), item = (uint8_t)game_item();

    if (fx != old_fx || item != old_item) {
        event = 1;
    }
    old_fx = fx;
    old_item = item;
}

/* ---- UART ---- */
#if FREE_DRIVE
static void new_race(void)              /* restart without a referee */
{
    game_reset();
    race_started = 0;
    state = RACE_IDLE;
    set_state(RACE_RUNNING);
}
#endif

static void key_task(uint32_t now)
{
#if FREE_DRIVE
    static uint8_t fake_seq;
#endif

    switch (dbg_getc()) {
#if FREE_DRIVE
    case 'i':
        new_race();
        break;
    case 'b':
        if (++fake_seq == 0) fake_seq = 1;
        game_on_attack(fake_seq, ITEM_BANANA);
        break;
    case 'c':
        if (++fake_seq == 0) fake_seq = 1;
        game_on_attack(fake_seq, ITEM_CHAOS);
        break;
#endif
    case 'm':
        dbg_printf("MAX_LOOP=%u ms RFID=%u ms\n", (unsigned)loop_max, (unsigned)rfid_max);
        loop_max = rfid_max = 0;
        log_time = now;
        break;
    default:
        break;
    }
}

static void log_task(uint32_t now)
{
    static uint32_t t_report;

    if ((uint32_t)(now - log_time) < LOG_GAP_MS) {
        return;
    }
    if (lost_ms != 0) {
        log_time = now;
        dbg_printf("CTRL LOST dt=%u ms\n", (unsigned)lost_ms);
        lost_ms = 0;
    } else if (event) {
        event = 0;
        log_time = now;
        dbg_printf("%s %s LAP=%u NEXT=%u ITEM=%u FX=%02X ATK=%u\n", STATE_NAME[state],
                   ZONE_NAME[last_zone], (unsigned)game_lap(),
                   (unsigned)(game_next_cp() - ZONE_CP1 + 1), (unsigned)game_item(),
                   (unsigned)game_fx_flags(), (unsigned)game_attacks_sent());
        last_zone = ZONE_NONE;
    } else if ((uint32_t)(now - t_report) >= REPORT_MS) {
        t_report = now;
        log_time = now;
        dbg_printf("RX=%u REF=%u T=%d S=%d V=%u%s\n", (unsigned)rx_ctrl, (unsigned)rx_ref,
                   (int)throttle, (int)steer, (unsigned)mv, mv < VBAT_LOW_MV ? " LOW BATTERY" : "");
        rx_ctrl = rx_ref = 0;
    }
}

int main(void)
{
    uint32_t now, previous, t_tick, t0;
    uint8_t dt, version;
    zone_t z;

    system_init();
    drive_init();
    battery_init();
    fx_init();
    rfid_init();
    game_reset();
    nrf_init_prx(CAR_CHANNEL);

    mv = battery_mv();
    version = rfid_version();
    rfid_ok = (uint8_t)(version != 0x00 && version != 0xFF);    /* 0x91, 0x92, or clone 0x82 */
    radio_ok = (uint8_t)(nrf_read_reg(NRF_REG_CONFIG) == NRF_CFG_PRX &&
                         nrf_read_reg(NRF_REG_RF_CH) == CAR_CHANNEL);
    if (radio_ok) {
        queue_status(ITEM_NONE);
        queue_report();
    }
    dbg_printf("CAR%u SELFTEST RF=%s RFID=", (unsigned)NODE_ID, radio_ok ? "OK" : "FAIL");
    if (rfid_ok) {
        dbg_printf("0x%02X", (unsigned)version);
    } else {
        dbg_printf("NONE");
    }
    dbg_printf(" VBAT=%u.%uV\n", (unsigned)(mv / 1000u), (unsigned)(mv % 1000u / 100u));

    now = millis();
    previous = t_tick = last_ctrl = last_ref = log_time = now;
#if FREE_DRIVE
    new_race();
#endif

    for (;;) {
        now = millis();
        dt = (uint8_t)((uint32_t)(now - previous) > 255u ? 255u : (now - previous));
        previous = now;
        if (dt > loop_max) {
            loop_max = dt;
        }

        key_task(now);
        if (radio_ok) {
            radio_task(now);
        }
        if (connected && (uint32_t)(now - last_ctrl) > CAR_CTRL_TIMEOUT_MS) {
            connected = 0;
            throttle = steer = 0;
            lost_ms = (uint16_t)(now - last_ctrl);
        }
#if !FREE_DRIVE
        if ((uint32_t)(now - last_ref) > CAR_REF_TIMEOUT_MS) {
            set_state(RACE_IDLE);
        }
#endif

        game_task();
        if ((uint32_t)(now - t_tick) >= RFID_POLL_MS) {
            t_tick = now;
            mv = battery_mv();
            if (rfid_ok && state == RACE_RUNNING) {
                t0 = millis();
                z = rfid_poll();
                dt = (uint8_t)(millis() - t0);
                if (dt > rfid_max) {
                    rfid_max = dt;
                }
                if (z != ZONE_NONE) {
                    last_zone = (uint8_t)z;
                    event = 1;
                    game_on_zone(z);
                }
            }
        }
        event_update();
        light_update();
        motor_update();
        drive_task();
        fx_task();
        log_task(now);
    }
}
#endif /* UART_STUB */
