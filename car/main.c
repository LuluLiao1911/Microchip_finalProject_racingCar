#include "system.h"
#include "protocol.h"
#include "drive.h"
#include "battery.h"
#include "fx.h"

#if !UART_STUB
#include "nrf24.h"
#include <string.h>
#if !FREE_DRIVE
#error Wireless bench mode requires FREE_DRIVE=1
#endif
#endif

static int8_t throttle, steer;
static uint8_t state;
static uint32_t last_ctrl, last_sample, loop_max;
static uint16_t mv;
static uint8_t old_color = 255, old_rate;

#if UART_STUB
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

#else
static uint8_t radio_ok, connected;
static uint16_t received;
static uint32_t report_time;

static void queue_status(void)
{
    car_status_t status = {PKT_CAR_STATUS, ITEM_NONE, 0, 0, RACE_RUNNING};
    if (!connected) status.fx_flags = FXF_LINK_LOST;
    nrf_set_ack(RF_PIPE_CTRL, &status, sizeof status);
}

static void receive_controls(uint32_t now)
{
    uint8_t pipe, data[32];
    /* Bound each pass even if the radio is unplugged or the FIFO stays busy. */
    for (uint8_t i = 0; i < 3 && nrf_available(&pipe); ++i) {
        uint8_t length = nrf_read(data);
        if (pipe != RF_PIPE_CTRL) continue;
        if (length == sizeof(ctrl_pkt_t) && data[0] == PKT_CTRL) {
            ctrl_pkt_t packet;
            memcpy(&packet, data, sizeof packet);
            if (packet.throttle >= -100 && packet.throttle <= 100 &&
                packet.steer >= -100 && packet.steer <= 100) {
                throttle = packet.throttle;
                steer = packet.steer;
                last_ctrl = now;
                connected = 1;
                ++received;
            }
        }
        queue_status();
    }
    if (g_nrf_irq) nrf_clear_irq();
}
#endif

int main(void)
{
    system_init();
    drive_init();
    battery_init();
    fx_init();
    mv = battery_mv();
    uint32_t previous = millis();
#if UART_STUB
    dbg_printf("CAR%d SELFTEST RF=STUB RFID=NONE VBAT=%u mV\n",
               NODE_ID, (unsigned)mv);
#else
    state = RACE_RUNNING;
    uint8_t channel = NODE_ID == NODE_CAR1 ? RF_CH_CAR1 : RF_CH_CAR2;
    nrf_init_prx(channel);
    radio_ok = nrf_read_reg(NRF_REG_CONFIG) == NRF_CFG_PRX &&
               nrf_read_reg(NRF_REG_RF_CH) == channel;
    if (radio_ok) queue_status();
    dbg_printf("CAR%d RF=%s CH=%u VBAT=%u mV\n", NODE_ID,
               radio_ok ? "OK" : "FAIL", (unsigned)channel, (unsigned)mv);
    previous = report_time = millis();
#endif
    last_ctrl = last_sample = previous;
    uint8_t driving = 0;
    for (;;) {
        uint32_t now = millis();
        uint32_t elapsed = now - previous;
        previous = now;
        if (elapsed > loop_max) loop_max = elapsed;
#if UART_STUB
        input(dbg_getc(), now);
#else
        if (radio_ok) receive_controls(now);
        if (now - last_ctrl >= CAR_CTRL_TIMEOUT_MS) {
            connected = 0;
            throttle = steer = 0;
        }
        if (now - report_time >= 1000u) {
            dbg_printf("RX=%u T=%d S=%d VBAT=%u MAX=%lu\n", (unsigned)received,
                       (int)throttle, (int)steer, (unsigned)mv, (unsigned long)loop_max);
            received = 0;
            report_time = now;
        }
#endif
        if (now - last_sample >= CTRL_TX_PERIOD_MS) {
            last_sample = now;
            mv = battery_mv();
#if UART_STUB
            if (sending) last_ctrl = now;
#endif
        }
#if UART_STUB
        if (timed_run && now - run_start >= 2000u) {
            motion(0, 0);
            drive_stop();
        }
        uint8_t lost = now - last_ctrl >= CAR_CTRL_TIMEOUT_MS;
#else
        uint8_t lost = !connected;
#endif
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
            // RACE_IDLE 或 RACE_FINISHED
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
