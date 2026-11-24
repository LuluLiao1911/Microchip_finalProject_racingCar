#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "xc.h"
/* 同一份韌體入口。測試以假時鐘明確推進 car_task，而非執行無窮迴圈。 */
#define main pic_main
#include "../../../car/main.c"
#undef main

latd_t LATDbits;
late_t LATEbits;
latb_t LATBbits;
trisc_t TRISCbits;
ccp1con_t CCP1CONbits;
ccp2con_t CCP2CONbits;
uint8_t T2CON, TMR2, PR2, CCP1CON, CCP2CON, CCPR1L, CCPR2L;
volatile uint8_t g_nrf_irq;

static uint32_t now_ms;
static uint16_t analog;
static int16_t uart_key;
static uint8_t version_reg;
static zone_t next_zone, last_zone;
static unsigned resets, starts, item_buttons, zone_events, rfid_reads;
static uint8_t attack_seq, attack_item, fx_flags;
static uint8_t held_item, new_item;

uint32_t millis(void) { return now_ms; }
void system_init(void) {}
uint16_t adc_read(uint8_t channel)
{
    assert(channel == 2);
    return analog;
}
int16_t dbg_getc(void)
{
    int16_t key = uart_key;
    uart_key = -1;
    return key;
}
void rfid_init(void) {}
uint8_t rfid_version(void) { return version_reg; }
zone_t rfid_poll(void)
{
    zone_t zone = next_zone;
    ++rfid_reads;
    next_zone = ZONE_NONE;
    return zone;
}
void game_reset(void)
{
    ++resets;
    fx_flags = 0;
    held_item = ITEM_NONE;
}
void game_on_race_start(void) { ++starts; }
void game_on_item_button(void) { ++item_buttons; }
void game_on_zone(zone_t zone)
{
    last_zone = zone;
    ++zone_events;
}
void game_on_attack(uint8_t seq, uint8_t item)
{
    attack_seq = seq;
    attack_item = item;
}
void game_task(void) {}
uint8_t game_lap(void) { return 0; }
item_t game_item(void) { return held_item; }
uint8_t game_attacks_sent(void) { return 0; }
uint8_t game_last_attack(void) { return ITEM_NONE; }
uint8_t game_fx_flags(void) { return fx_flags; }
uint8_t game_new_item_event(void)
{
    uint8_t event = new_item;
    new_item = 0;
    return event;
}
void effects_apply(int8_t *throttle, int8_t *steer, uint8_t *cap)
{
    if (fx_flags & FXF_BOOST) {
        *cap = PWM_CAP_BOOST;
    }
    (void)throttle;
    (void)steer;
}

#if !UART_STUB
static uint8_t rx_pipe, rx_len, rx_bytes[32], rx_ready, rf_channel;
static unsigned ctrl_acks, ref_acks;
static car_status_t ctrl_ack;
static car_report_t ref_ack;

void nrf_init_prx(uint8_t channel) { rf_channel = channel; }
uint8_t nrf_read_reg(uint8_t reg)
{
    assert(reg == NRF_RF_CH_REGISTER);
    return rf_channel;
}
uint8_t nrf_available(uint8_t *pipe)
{
    *pipe = rx_pipe;
    return rx_ready;
}
uint8_t nrf_read(void *buf)
{
    assert(rx_ready);
    memcpy(buf, rx_bytes, rx_len);
    rx_ready = 0;
    return rx_len;
}
void nrf_clear_irq(void) { g_nrf_irq = 0; }
void nrf_set_ack(uint8_t pipe, const void *pkt, uint8_t len)
{
    if (pipe == RF_PIPE_CTRL) {
        assert(len == sizeof ctrl_ack);
        memcpy(&ctrl_ack, pkt, len);
        ++ctrl_acks;
    } else {
        assert(pipe == RF_PIPE_REF && len == sizeof ref_ack);
        memcpy(&ref_ack, pkt, len);
        ++ref_acks;
    }
}

static void radio_packet(uint8_t pipe, const void *pkt, uint8_t len)
{
    assert(len <= sizeof rx_bytes);
    memcpy(rx_bytes, pkt, len);
    rx_pipe = pipe;
    rx_len = len;
    rx_ready = 1;
    g_nrf_irq = 1;
    car_task();
    assert(!rx_ready && !g_nrf_irq);
}
#endif

static uint16_t left_pwm(void) { return (4u * CCPR1L) + CCP1CONbits.DC1B; }
static uint16_t right_pwm(void) { return (4u * CCPR2L) + CCP2CONbits.DC2B; }

static uint8_t rgb(void)
{
    return LATEbits.LATE0 * COLOR_RED |
           LATEbits.LATE1 * COLOR_GREEN |
           LATEbits.LATE2 * COLOR_BLUE;
}

static void advance(unsigned ms, void (*task)(void))
{
    for (unsigned i = 0; i < ms; ++i) {
        ++now_ms;
        task();
    }
}

static void fixture(uint32_t start_ms)
{
    now_ms = start_ms;
    analog = 553; /* 約 8.1 V */
    uart_key = -1;
    version_reg = 0;
    next_zone = last_zone = ZONE_NONE;
    resets = starts = item_buttons = zone_events = rfid_reads = 0;
    attack_seq = attack_item = fx_flags = held_item = new_item = 0;
#if !UART_STUB
    g_nrf_irq = rx_ready = 0;
    ctrl_acks = ref_acks = 0;
#endif
}

static void test_drive(void)
{
    fixture(UINT32_MAX - 5u);
    drive_init();
    assert(PR2 == 199 && T2CON == 0x05 && LATDbits.LATD6);
    assert(!left_pwm() && !right_pwm());

    drive_set(8, -8);
    advance(10, drive_task);
    assert(!left_pwm() && !right_pwm());
    drive_set(100, 100);
    advance(9, drive_task);
    assert(!left_pwm());
    advance(1, drive_task);
    assert(left_pwm() == DRIVE_MIN_PWM * 8u && !right_pwm());
    advance(230, drive_task);
    assert(left_pwm() == 768);
    advance(10, drive_task);
    assert(left_pwm() == 800 && LATDbits.LATD2 && !LATDbits.LATD3);
    drive_stop();
    assert(!left_pwm() && !right_pwm());

    drive_set(0, -100);
    advance(10, drive_task);
    assert(LATDbits.LATD3 && LATDbits.LATD4);
    drive_set_cap(15);
    advance(10, drive_task);
    assert(left_pwm() == 120 && right_pwm() == 120);
    drive_set_cap(0);
    advance(10, drive_task);
    assert(!left_pwm() && !right_pwm());

    drive_stop();
    drive_set_cap(100);
    drive_set(9, 0);
    advance(30, drive_task);
    drive_set(-9, 0);
    advance(20, drive_task);
    assert(LATDbits.LATD2 && !LATDbits.LATD3);
    advance(10, drive_task);
    assert(!left_pwm() && !LATDbits.LATD2 && !LATDbits.LATD3);
    advance(10, drive_task);
    assert(left_pwm() == DRIVE_MIN_PWM * 8u && LATDbits.LATD3);
    puts("PASS H5 dead zone / mixing / cap / 250 ms ramp / reversal / stop");
}

static void test_battery_and_fx(void)
{
    fixture(UINT32_MAX - 20u);
    analog = 500;
    battery_init();
    assert(battery_mv() == 500u * 15000ul / 1023u);
    analog = 600;
    assert(battery_mv() == 4100u * 15000ul / (8u * 1023u));
    for (unsigned i = 0; i < 7; ++i) {
        (void)battery_mv();
    }
    assert(battery_mv() == 600u * 15000ul / 1023u);

    fx_init();
    fx_show(COLOR_PURPLE, 4);
    fx_beep(3);
    fx_task();
    assert(rgb() == COLOR_PURPLE && LATBbits.LATB0);
    advance(100, fx_task);
    assert(!LATBbits.LATB0);
    fx_show(COLOR_PURPLE, 4);
    advance(25, fx_task);
    assert(rgb() == COLOR_OFF);
    advance(75, fx_task);
    assert(LATBbits.LATB0);
    advance(50, fx_task);
    assert(rgb() == COLOR_PURPLE);
    advance(150, fx_task);
    assert(LATBbits.LATB0);
    advance(100, fx_task);
    assert(!LATBbits.LATB0);
    fx_show(COLOR_RED, 8);
    advance(62, fx_task);
    assert(rgb() == COLOR_RED);
    advance(1, fx_task);
    assert(rgb() == COLOR_OFF);
    advance(62, fx_task);
    assert(rgb() == COLOR_RED);
    puts("PASS H4 ADC conversion / rolling 8 samples; H6 4 Hz / 8 Hz / 3 beeps");
}

#if UART_STUB
static void key(int16_t ch)
{
    uart_key = ch;
    car_task();
}

static void test_s3(void)
{
    fixture(UINT32_MAX - 200u);
    car_init();
    car_task();
    key('w');
    advance(100, car_task);
#if FREE_DRIVE
    assert(starts == 1 && left_pwm() && right_pwm());
#else
    assert(starts == 0 && !left_pwm() && rgb() == COLOR_BLUE);
    key('1');
    advance(60, car_task);
    assert(!left_pwm() && rgb() == COLOR_RED);
    key('2');
    advance(100, car_task);
    assert(starts == 1 && left_pwm() && right_pwm() && rgb() == COLOR_OFF);
#endif
    key('i');
    advance(80, car_task);
    assert(item_buttons == 1);

    key('q');
    uint32_t timeout = CAR_CTRL_TIMEOUT_MS - (uint32_t)(now_ms - car.last_ctrl_ms);
    advance(timeout - 1u, car_task);
    assert(left_pwm() && right_pwm());
    advance(1, car_task);
    assert(!left_pwm() && !right_pwm());
    advance(20, car_task);
    assert(rgb() == COLOR_WHITE && !LATBbits.LATB0);

    key('a');
    advance(80, car_task);
    assert(LATDbits.LATD3 && LATDbits.LATD4);
    key('d');
    advance(370, car_task);
    assert(LATDbits.LATD2 && LATDbits.LATD5);
    key('s');
    advance(370, car_task);
    assert(LATDbits.LATD3 && LATDbits.LATD5);
    key(' ');
    advance(370, car_task);
    assert(!left_pwm() && !right_pwm());

    key('n');
    advance(60, car_task);
    assert(resets == 2 && starts == 2 && car.race_id == 1);
    key('b');
    advance(60, car_task);
    assert(attack_seq == 1 && attack_item == ITEM_BANANA);
    key('c');
    advance(60, car_task);
    assert(attack_seq == 2 && attack_item == ITEM_CHAOS);
    key('m');
    puts("PASS S3 UART keys / disconnect at 300 ms / recovery / race and attack events");
}
#else
static void test_s3(void)
{
    fixture(UINT32_MAX - 100u);
    version_reg = 0x92;
    car_init();
    assert(rf_channel == (NODE_ID == 1 ? 76 : 100));
    assert(ctrl_acks == 1 && ctrl_ack.type == PKT_CAR_STATUS && ctrl_ack.fx_flags == FXF_LINK_LOST);
    assert(ref_acks == 1 && ref_ack.type == PKT_CAR_REPORT);

    ref_cmd_t ref = {PKT_REF_CMD, 1, RACE_COUNTDOWN, 3, 0, ITEM_NONE};
    ctrl_pkt_t ctrl = {PKT_CTRL, 10, 100, 0, 0};
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    advance(100, car_task);
    assert(!left_pwm() && rgb() == COLOR_RED && rfid_reads == 0);
    assert(ctrl_ack.race_state == RACE_COUNTDOWN && !(ctrl_ack.fx_flags & FXF_LINK_LOST));

    ref.race_state = RACE_RUNNING;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    next_zone = ZONE_FINISH;
    advance(50, car_task);
    assert(starts == 1 && left_pwm() && last_zone == ZONE_FINISH && zone_events == 1);
    assert(ref_ack.race_id == 1 && resets == 2);
    ctrl.item_presses = 1;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    assert(item_buttons == 1);
    ref.attack_seq = 1;
    ref.attack_item = ITEM_CHAOS;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    assert(attack_seq == 1 && attack_item == ITEM_CHAOS && starts == 1);
    advance(100, car_task);

    unsigned acks = ctrl_acks;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl - 1u);
    ctrl.type = PKT_REF_CMD;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    ctrl.type = PKT_CTRL;
    ctrl.throttle = 101;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    assert(ctrl_acks == acks);
    advance(199, car_task);
    assert(left_pwm());
    advance(1, car_task);
    assert(!left_pwm() && !right_pwm());

    ctrl.throttle = 100;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    advance(270, car_task);
    assert(left_pwm() == 432 && right_pwm() == 432); /* cap = 54% 約 8.1 V */
    for (unsigned i = 0; i < 4; ++i) {
        radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
        advance(100, car_task);
    }
    assert(left_pwm());
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    advance(29, car_task);
    assert(left_pwm());
    advance(1, car_task);
    assert(!left_pwm() && !right_pwm()); /* 裁判台最後一包已過 1000 ms */

    ref.race_id = 2;
    ref.race_state = RACE_RUNNING;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    advance(50, car_task);
    assert(left_pwm() && starts == 2 && resets == 3 && ref_ack.race_id == 2);

    analog = 491; /* 約 7.2 V：8 筆平均收斂後，上限由 54% 提到 61%。 */
    held_item = ITEM_BANANA;
    new_item = 1;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    advance(20, car_task);
    assert(rgb() == COLOR_YELLOW && LATBbits.LATB0);
    fx_flags = FXF_CHAOS | FXF_BOOST;
    advance(20, car_task);
    assert(rgb() == COLOR_PURPLE);
    fx_flags = FXF_SPIN;
    advance(20, car_task);
    assert(rgb() == COLOR_RED);
    fx_flags = 0;
    advance(200, car_task);
    assert(left_pwm() == 488 && right_pwm() == 488);
    assert(race_state(now_ms) == RACE_RUNNING && !ctrl_is_lost(now_ms));

    ref.race_state = RACE_FINISHED;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    assert(!left_pwm() && !right_pwm());
    puts("PASS S3 radio / ACKs / malformed packets / race gating / 300 ms and 1000 ms timeouts");
}
#endif

int main(void)
{
    test_drive();
    test_battery_and_fx();
    test_s3();
    return 0;
}
