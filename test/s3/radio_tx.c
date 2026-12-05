/* S3 上板發射測試。另一塊 H1＋H2 透過實體 nRF 送手把或裁判台封包。 */
#include "../../common/pins.h"
#include "../../common/protocol.h"
#include "../../common/nrf24.h"
#include "../../common/system.h"

#if NODE_ID == NODE_REF
#ifndef S3_TEST_CAR
#define S3_TEST_CAR NODE_CAR1
#endif
#if S3_TEST_CAR != NODE_CAR1 && S3_TEST_CAR != NODE_CAR2
#error "S3_TEST_CAR must be 1 or 2."
#endif
#if S3_TEST_CAR == NODE_CAR2
#define TX_CHANNEL RF_CH_CAR2
#else
#define TX_CHANNEL RF_CH_CAR1
#endif
#define TX_PERIOD_MS (2u * REF_POLL_PERIOD_MS)
#define ACK_TYPE PKT_CAR_REPORT
typedef car_report_t ack_t;
static const uint8_t addr[] = RF_ADDR_REF_INIT;
static ref_cmd_t packet = { .type = PKT_REF_CMD, .race_state = RACE_IDLE };
#elif NODE_ID == NODE_CTRL1 || NODE_ID == NODE_CTRL2
#if NODE_ID == NODE_CTRL2
#define TX_CHANNEL RF_CH_CAR2
#else
#define TX_CHANNEL RF_CH_CAR1
#endif
#define TX_PERIOD_MS CTRL_TX_PERIOD_MS
#define ACK_TYPE PKT_CAR_STATUS
#define TEST_AXIS 60
#define FULL_RUN_MS 2000u
typedef car_status_t ack_t;
static const uint8_t addr[] = RF_ADDR_CTRL_INIT;
static ctrl_pkt_t packet = { .type = PKT_CTRL };
static uint8_t timed_run;
static uint32_t run_ms;
#else
#error "S3 TX requires NODE_ID=3, 4 or 5."
#endif

#define RX_BUF_LEN 32u
static uint8_t streaming;
static uint32_t sent, ok, reports;

/* 送出一筆實體無線封包。OK 計數是硬體 ACK，reports 計數是格式正確的回報 payload。 */
static void send_packet(void)
{
    uint8_t response[RX_BUF_LEN], len;
#if NODE_ID != NODE_REF
    ++packet.seq;
#endif
    ++sent;
    if (nrf_send(&packet, sizeof packet, response, &len) == NRF_OK) {
        ++ok;
        if (len == sizeof(ack_t) && response[0] == ACK_TYPE) {
            ++reports;
        }
    }
}

/* key 來自本板 UART。指令只更新本板發射內容，車端仍經 S2 收包。 */
static void command(int16_t key, uint32_t now)
{
    if (key == 'p') {
        dbg_printf("TX=%lu OK=%lu ACK=%lu\n",
                   (unsigned long)sent, (unsigned long)ok, (unsigned long)reports);
        return;
    }
    if (key == 'q') {
        streaming = 0;
#if NODE_ID != NODE_REF
        timed_run = 0;
#endif
        return;
    }
#if NODE_ID == NODE_REF
    (void)now;
    /* 直接用協定 enum 設定狀態，倒數可保持在紅燈以便驗證停車。 */
    switch (key) {
        case '0': packet.race_state = RACE_IDLE; break;
        case '1': packet.race_state = RACE_COUNTDOWN; break;
        case '2': packet.race_state = RACE_RUNNING; break;
        case '3': packet.race_state = RACE_FINISHED; break;
        case 'n':
            ++packet.race_id;
            packet.race_state = RACE_COUNTDOWN;
            break;
        default: return;
    }
    packet.countdown = packet.race_state == RACE_COUNTDOWN ? 3u : 0u;
#else
    int8_t throttle = 0, steer = 0;
    switch (key) {
        case 'w': throttle = TEST_AXIS; break;
        case 's': throttle = -TEST_AXIS; break;
        case 'a': steer = -TEST_AXIS; break;
        case 'd': steer = TEST_AXIS; break;
        case ' ': break; /* 保持連線，油門和方向都歸零 */
        case 'f': throttle = 100; break;
        default: return;
    }
    packet.throttle = throttle;
    packet.steer = steer;
    timed_run = key == 'f';
    run_ms = now;
#endif
    streaming = 1;
}

void main(void)
{
    system_init();
    nrf_init_ptx(TX_CHANNEL, addr);
    const char *rf = nrf_read_reg(NRF_REG_RF_CH) == TX_CHANNEL &&
                     nrf_read_reg(NRF_REG_CONFIG) == NRF_CFG_PTX ? "OK" : "FAIL";
    dbg_printf("S3 TX NODE=%u RF=%s CH=%u\n", (unsigned)NODE_ID, rf, (unsigned)TX_CHANNEL);
    uint32_t last_tx = millis() - TX_PERIOD_MS;

    for (;;) {
        uint32_t now = millis();
        command(dbg_getc(), now);
#if NODE_ID != NODE_REF
        /* f 送 2 秒滿油門，接著持續送中立值，方便量相同時間內的距離。 */
        if (timed_run && (uint32_t)(now - run_ms) >= FULL_RUN_MS) {
            timed_run = 0;
            packet.throttle = 0;
        }
#endif
        /* LED 隨發射開關變化，錄影可用它作為 q 斷線測試的起點。 */
        PIN_LED_STATUS = streaming;
        if (streaming && (uint32_t)(now - last_tx) >= TX_PERIOD_MS) {
            last_tx = now;
            send_packet();
        }
    }
}
