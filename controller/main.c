/* S5 controller firmware for both handsets. */
#include <string.h>
#include "system.h"
#include "protocol.h"
#include "nrf24.h"
#include "input.h"
#include "led.h"
#include "beep.h"

#if NODE_ID == NODE_CTRL1
#define CTRL_NUMBER 1u
#define CTRL_CHANNEL RF_CH_CAR1
#elif NODE_ID == NODE_CTRL2
#define CTRL_NUMBER 2u
#define CTRL_CHANNEL RF_CH_CAR2
#else
#error "Build controller/main.c with NODE_CTRL1 or NODE_CTRL2"
#endif

#define LINK_BLINK_HZ 4u
#define FAST_BLINK_HZ 8u
#define REPORT_MS 1000u
/* Space the three diagnostic lines apart for the 64-byte UART queue. */
#define TX_SAMPLE_MS  250u
#define ACK_SAMPLE_MS 500u

static const uint8_t ctrl_addr[RF_ADDR_LEN] = RF_ADDR_CTRL_INIT;
static ctrl_pkt_t packet;
static car_status_t status;
static uint8_t next_seq, linked;
static uint32_t last_ok;
static uint16_t sent, acknowledged, valid_status;

static void send_controls(void)
{
    /* nrf_send copies the received payload before reporting its length. */
    uint8_t ack[32], len = 0;
    packet.type = PKT_CTRL;
    packet.seq = next_seq++;
    packet.throttle = input_throttle();
    packet.steer = input_steer();
    packet.item_presses = input_item_presses();
    sent++;
    if (nrf_send(&packet, sizeof packet, ack, &len) == NRF_OK) {
        acknowledged++;
        if (len == sizeof status && ack[0] == PKT_CAR_STATUS) {
            memcpy(&status, ack, sizeof status);
            last_ok = millis();
            linked = 1;
            valid_status++;
            beep_on_status(&status);
        }
    }
}

static void update_led(uint32_t now)
{
    if ((uint32_t)(now - last_ok) >= CTRL_LINK_TIMEOUT_MS) {
        linked = 0;
    }
    if (!linked || (status.fx_flags & FXF_LINK_LOST)) {
        led_show(COLOR_WHITE, LINK_BLINK_HZ);
    } else if (status.fx_flags & FXF_SPIN) {
        led_show(COLOR_RED, FAST_BLINK_HZ);
    } else if (status.fx_flags & FXF_CHAOS) {
        led_show(COLOR_PURPLE, LINK_BLINK_HZ);
    } else if (status.fx_flags & FXF_BOOST) {
        led_show(COLOR_GREEN, FAST_BLINK_HZ);
    } else if (status.item != ITEM_NONE) {
        led_show(ITEM_COLOR(status.item), 0);
    } else if (status.race_state == RACE_COUNTDOWN) {
        led_show(COLOR_RED, 0);
    } else if (status.race_state == RACE_RUNNING) {
        led_show(COLOR_OFF, 0);
    } else {
        led_show(COLOR_BLUE, 0);
    }
}

int main(void)
{
    system_init();
    input_init();
    led_init();
    beep_init();
    nrf_init_ptx(CTRL_CHANNEL, ctrl_addr);
    uint8_t rf_ok = nrf_read_reg(NRF_REG_CONFIG) == NRF_CFG_PTX &&
                    nrf_read_reg(NRF_REG_RF_CH) == CTRL_CHANNEL;
    dbg_printf("CTRL%u SELFTEST RF=%s CH=%u\n", CTRL_NUMBER,
               rf_ok ? "OK" : "FAIL", (unsigned)CTRL_CHANNEL);

    uint32_t window = millis(), last_tx = window;
    uint8_t tx_logged = 0, ack_logged = 0;
    for (;;) {
        input_task();
        uint32_t now = millis();
        if ((uint32_t)(now - last_tx) >= CTRL_TX_PERIOD_MS) {
            last_tx = now;
            send_controls();
            now = millis();
        }
        update_led(now);
        led_task();
        beep_task();

        uint32_t elapsed = now - window;
        if (elapsed >= REPORT_MS) {
            dbg_printf("TX/s=%u ACK=%u VALID=%u\n", sent, acknowledged, valid_status);
            sent = acknowledged = valid_status = 0;
            window += REPORT_MS;
            tx_logged = ack_logged = 0;
        } else if (!tx_logged && elapsed >= TX_SAMPLE_MS) {
            dbg_printf("TX type=%02X seq=%u T=%d S=%d presses=%u\n",
                       (unsigned)packet.type, (unsigned)packet.seq, (int)packet.throttle,
                       (int)packet.steer, (unsigned)packet.item_presses);
            tx_logged = 1;
        } else if (!ack_logged && linked && elapsed >= ACK_SAMPLE_MS) {
            dbg_printf("STATUS type=%02X item=%u fx=%02X lap=%u state=%u\n",
                       (unsigned)status.type, (unsigned)status.item, (unsigned)status.fx_flags,
                       (unsigned)status.lap, (unsigned)status.race_state);
            ack_logged = 1;
        }
    }
}
