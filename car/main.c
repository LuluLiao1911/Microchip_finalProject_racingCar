/* S3：車 1、車 2 共用。NODE_ID 由各自的 MPLAB X configuration 設定。 */
#include <string.h>
#include "../common/system.h"
#include "../common/protocol.h"
#include "battery.h"
#include "drive.h"
#include "effects.h"
#include "fx.h"
#include "game.h"
#include "rfid.h"

#ifndef UART_STUB
#define UART_STUB 0
#endif
#ifndef FREE_DRIVE
#define FREE_DRIVE 0
#endif
#if NODE_ID != NODE_CAR1 && NODE_ID != NODE_CAR2
#error "S3 requires NODE_ID=1 or NODE_ID=2"
#endif

#if !UART_STUB
#include "../common/nrf24.h"
#define CAR_RF_CHANNEL (NODE_ID == NODE_CAR1 ? RF_CH_CAR1 : RF_CH_CAR2)
#define NRF_RF_CH_REGISTER 0x05u
#define NRF_MAX_PAYLOAD 32u
#endif

typedef struct {
    ctrl_pkt_t ctrl;
    uint8_t have_ctrl;
    uint8_t have_ref;
    uint8_t race_id;
    uint8_t race_state;
    uint8_t last_fx;
    uint32_t last_ctrl_ms;
    uint32_t last_ref_ms;
    uint32_t last_update_ms;
} car_state_t;

static car_state_t car;

static uint8_t ctrl_is_lost(uint32_t now)
{
    return !car.have_ctrl ||
           (uint32_t)(now - car.last_ctrl_ms) >= CAR_CTRL_TIMEOUT_MS;
}

static uint8_t race_state(uint32_t now)
{
#if FREE_DRIVE
    (void)now;
    return RACE_RUNNING;
#else
    if (!car.have_ref || (uint32_t)(now - car.last_ref_ms) >= CAR_REF_TIMEOUT_MS) {
        return RACE_IDLE;
    }
    return car.race_state;
#endif
}

static void on_ctrl(const ctrl_pkt_t *pkt, uint32_t now)
{
    if (pkt->item_presses != car.ctrl.item_presses) {
        game_on_item_button();
    }
    car.ctrl = *pkt;
    car.have_ctrl = 1;
    car.last_ctrl_ms = now;
}

static void on_ref(const ref_cmd_t *pkt, uint32_t now)
{
    uint8_t new_race = pkt->race_id != car.race_id;
    if (new_race) {
        game_reset();
        car.last_fx = 0;
    }
#if FREE_DRIVE
    if (new_race) {
#else
    if (pkt->race_state == RACE_RUNNING &&
        (new_race || car.race_state != RACE_RUNNING)) {
#endif
        game_on_race_start();
    }
    car.race_id = pkt->race_id;
    car.race_state = pkt->race_state;
    car.have_ref = 1;
    car.last_ref_ms = now;
    game_on_attack(pkt->attack_seq, pkt->attack_item);
}

#if !UART_STUB
static void ack_ctrl(uint32_t now)
{
    car_status_t status = {
        PKT_CAR_STATUS, (uint8_t)game_item(),
        game_fx_flags() | (ctrl_is_lost(now) ? FXF_LINK_LOST : 0),
        game_lap(), race_state(now)
    };
    nrf_set_ack(RF_PIPE_CTRL, &status, sizeof status);
}

static void ack_ref(void)
{
    car_report_t report = {
        PKT_CAR_REPORT, car.race_id, game_lap(), game_attacks_sent(),
        game_last_attack(), (uint8_t)game_item()
    };
    nrf_set_ack(RF_PIPE_REF, &report, sizeof report);
}

static void receive_packets(void)
{
    uint8_t pipe;
    uint8_t buf[NRF_MAX_PAYLOAD];

    if (!g_nrf_irq) {
        return;
    }
    do {
        while (nrf_available(&pipe)) {
            uint8_t len = nrf_read(buf);
            uint32_t now = millis();
            if (pipe == RF_PIPE_CTRL && len == sizeof(ctrl_pkt_t) && buf[0] == PKT_CTRL) {
                ctrl_pkt_t pkt;
                memcpy(&pkt, buf, sizeof pkt);
                if (pkt.throttle >= -100 && pkt.throttle <= 100 &&
                    pkt.steer >= -100 && pkt.steer <= 100) {
                    on_ctrl(&pkt, now);
                    ack_ctrl(now);
                }
            } else if (pipe == RF_PIPE_REF && len == sizeof(ref_cmd_t) && buf[0] == PKT_REF_CMD) {
                ref_cmd_t pkt;
                memcpy(&pkt, buf, sizeof pkt);
                if (pkt.race_state <= RACE_FINISHED) {
                    on_ref(&pkt, now);
                    ack_ref();
                }
            }
        }
        nrf_clear_irq();
        /* 清 IRQ 前若剛到一包，RX FIFO 仍須讀完。 */
    } while (nrf_available(&pipe));
}
#else
#define UART_REF_PERIOD_MS (2u * REF_POLL_PERIOD_MS)
#define UART_AXIS 60

static ctrl_pkt_t uart_ctrl;
static ref_cmd_t uart_ref;
static uint8_t uart_ctrl_on;
static uint32_t uart_last_ctrl_ms, uart_last_ref_ms;
static uint32_t loop_max_ms;

static void uart_init(uint32_t now)
{
    uart_ctrl = (ctrl_pkt_t){ .type = PKT_CTRL };
    uart_ref = (ref_cmd_t){ .type = PKT_REF_CMD };
    uart_ctrl_on = 0;
    uart_last_ctrl_ms = now - CTRL_TX_PERIOD_MS;
    uart_last_ref_ms = now - UART_REF_PERIOD_MS;
    loop_max_ms = 0;
}

static void uart_receive(uint32_t now)
{
    int16_t key = dbg_getc();
    switch (key) {
        case 'w':
        case 's':
        case 'a':
        case 'd':
        case ' ':
            uart_ctrl.throttle = key == 'w' ? UART_AXIS : key == 's' ? -UART_AXIS : 0;
            uart_ctrl.steer = key == 'd' ? UART_AXIS : key == 'a' ? -UART_AXIS : 0;
            uart_ctrl_on = 1;
            break;
        case 'q': uart_ctrl_on = 0; break;
        case 'i': ++uart_ctrl.item_presses; break;
        case '0': uart_ref.race_state = RACE_IDLE; break;
        case '1': uart_ref.race_state = RACE_COUNTDOWN; uart_ref.countdown = 3; break;
        case '2': uart_ref.race_state = RACE_RUNNING; break;
        case '3': uart_ref.race_state = RACE_FINISHED; break;
        case 'n':
            ++uart_ref.race_id;
            uart_ref.attack_seq = 0;
            uart_ref.attack_item = ITEM_NONE;
            break;
        case 'b':
        case 'c':
            uart_ref.attack_seq = uart_ref.attack_seq == 255 ? 1 : uart_ref.attack_seq + 1u;
            uart_ref.attack_item = key == 'b' ? ITEM_BANANA : ITEM_CHAOS;
            break;
        case 'm': dbg_printf("LOOP_MAX=%lu ms\n", (unsigned long)loop_max_ms); break;
        default: break;
    }
    if (uart_ref.race_state != RACE_COUNTDOWN) {
        uart_ref.countdown = 0;
    }
    if ((uint32_t)(now - uart_last_ref_ms) >= UART_REF_PERIOD_MS) {
        uart_last_ref_ms = now;
        on_ref(&uart_ref, now);
    }
    if (uart_ctrl_on && (uint32_t)(now - uart_last_ctrl_ms) >= CTRL_TX_PERIOD_MS) {
        uart_last_ctrl_ms = now;
        ++uart_ctrl.seq;
        on_ctrl(&uart_ctrl, now);
    }
}
#endif

static void show_status(uint8_t state, uint8_t lost)
{
    uint8_t flags = game_fx_flags();
    uint8_t new_fx = flags & (uint8_t)~car.last_fx;
    uint8_t new_item = game_new_item_event();
    item_t item = game_item();
    car.last_fx = flags;

    if (lost) {
        fx_show(COLOR_WHITE, 4);
    } else if (flags & FXF_SPIN) {
        fx_show(COLOR_RED, 8);
        if (new_fx & FXF_SPIN) {
            fx_beep(3);
        }
    } else if (flags & FXF_CHAOS) {
        fx_show(COLOR_PURPLE, 4);
        if (new_fx & FXF_CHAOS) {
            fx_beep(3);
        }
    } else if (flags & FXF_BOOST) {
        fx_show(COLOR_GREEN, 8);
        if (new_fx & FXF_BOOST) {
            fx_beep(1);
        }
    } else if (item != ITEM_NONE) {
        fx_show(ITEM_COLOR(item), 0);
        if (new_item) {
            fx_beep(1);
        }
    } else if (state == RACE_COUNTDOWN) {
        fx_show(COLOR_RED, 0);
    } else {
        fx_show(state == RACE_RUNNING ? COLOR_OFF : COLOR_BLUE, 0);
    }
}

static void update_periodic(uint8_t state, uint8_t lost)
{
    if (state == RACE_RUNNING) {
        zone_t zone = rfid_poll();
        if (zone != ZONE_NONE) {
            game_on_zone(zone);
        }
    }

    uint16_t mv = battery_mv();
    if (state == RACE_RUNNING && !lost) {
        if (mv == 0) {
            drive_stop();
        } else {
            int8_t throttle = car.ctrl.throttle;
            int8_t steer = car.ctrl.steer;
            uint8_t cap = PWM_CAP_NORMAL;
            effects_apply(&throttle, &steer, &cap);
            uint32_t compensated = (uint32_t)cap * VBAT_REF_MV / mv;
            drive_set_cap(compensated > 100 ? 100 : (uint8_t)compensated);
            drive_set(throttle, steer);
        }
    }
    show_status(state, lost);
}

static void selftest(void)
{
#if DEBUG
#if UART_STUB
    const char *rf = "STUB";
#else
    const char *rf = nrf_read_reg(NRF_RF_CH_REGISTER) == CAR_RF_CHANNEL ? "OK" : "FAIL";
#endif
    uint8_t version = rfid_version();
    uint16_t decivolts = (battery_mv() + 50u) / 100u;
    /* 合成一行：printf 的輸出由 S1 的除錯 UART 負責。 */
    if (version == 0x91 || version == 0x92) {
        dbg_printf("CAR%u SELFTEST RF=%s RFID=0x%02X VBAT=%u.%uV\n",
                   (unsigned)NODE_ID, rf, (unsigned)version,
                   (unsigned)(decivolts / 10u), (unsigned)(decivolts % 10u));
    } else {
        dbg_printf("CAR%u SELFTEST RF=%s RFID=NONE VBAT=%u.%uV\n",
                   (unsigned)NODE_ID, rf,
                   (unsigned)(decivolts / 10u), (unsigned)(decivolts % 10u));
    }
#endif
}

static void car_init(void)
{
    system_init();
    car = (car_state_t){0};
    drive_init();
    battery_init();
    fx_init();
    rfid_init();
    game_reset();
#if FREE_DRIVE
    game_on_race_start();
#endif
#if UART_STUB
    uart_init(millis());
#else
    nrf_init_prx(CAR_RF_CHANNEL);
    ack_ctrl(millis());
    ack_ref();
#endif
    selftest();
    car.last_update_ms = millis() - RFID_POLL_MS;
}

static void car_task(void)
{
#if UART_STUB
    uint32_t loop_start_ms = millis();
    uart_receive(loop_start_ms);
#else
    receive_packets();
#endif
    uint32_t now = millis();
    uint8_t state = race_state(now);
    uint8_t lost = ctrl_is_lost(now);
    if (state != RACE_RUNNING || lost) {
        drive_stop();
    }

    game_task();
    if ((uint32_t)(now - car.last_update_ms) >= RFID_POLL_MS) {
        car.last_update_ms = now;
        update_periodic(state, lost);
    }
    drive_task();
    fx_task();
#if UART_STUB
    uint32_t loop_ms = millis() - loop_start_ms;
    if (loop_ms > loop_max_ms) {
        loop_max_ms = loop_ms;
    }
#endif
}

void main(void)
{
    car_init();
    for (;;) {
        car_task();
    }
}
