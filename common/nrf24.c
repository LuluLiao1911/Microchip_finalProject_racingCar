/* common/nrf24.c  nRF24L01+ 驅動（負責人：A，S2）
 * 全部函式只能在主迴圈呼叫；暫存器值照手冊 S2 第 5 節，位址、腳位照協定檔。
 */
#include "nrf24.h"
#include "system.h"
#include "protocol.h"
#include "pins.h"

#define REG_CONFIG          0x00
#define REG_EN_AA           0x01
#define REG_EN_RXADDR       0x02
#define REG_SETUP_AW        0x03
#define REG_SETUP_RETR      0x04
#define REG_RF_CH           0x05
#define REG_RF_SETUP        0x06
#define REG_STATUS          0x07
#define REG_RX_ADDR_P0      0x0A
#define REG_RX_ADDR_P1      0x0B
#define REG_RX_ADDR_P2      0x0C
#define REG_TX_ADDR         0x10
#define REG_DYNPD           0x1C
#define REG_FEATURE         0x1D

#define CMD_R_REGISTER      0x00
#define CMD_W_REGISTER      0x20
#define CMD_R_RX_PL_WID     0x60
#define CMD_R_RX_PAYLOAD    0x61
#define CMD_W_TX_PAYLOAD    0xA0
#define CMD_W_ACK_PAYLOAD   0xA8
#define CMD_FLUSH_TX        0xE1
#define CMD_FLUSH_RX        0xE2
#define CMD_NOP             0xFF
#define REG_MASK            0x1F

#define ST_TX_FULL          0x01
#define ST_RX_P_NO          0x0E        /* STATUS bit 3:1；111 = RX FIFO 空 */
#define ST_MAX_RT           0x10
#define ST_TX_DS            0x20
#define ST_CLEAR_ALL        0x70        /* RX_DR、TX_DS、MAX_RT */

#define CFG_PTX             0x0E
#define CFG_PRX             0x0F
#define VAL_EN_AA           0x3F
#define VAL_SETUP_AW        0x03
#define VAL_SETUP_RETR      0x23
#define VAL_RF_SETUP        0x06
#define VAL_FEATURE         0x06
#define VAL_EN_RXADDR_PTX   0x01
#define VAL_EN_RXADDR_PRX   0x06
#define VAL_DYNPD_PTX       0x01
#define VAL_DYNPD_PRX       0x06

#define NRF_MAX_PAYLOAD     32
#define NRF_RX_DEPTH        3
#define NRF_ACK_PIPES       2
#define NRF_POWERUP_MS      100         /* 上電重置 */
#define NRF_PWRUP_MS        5           /* PWR_UP 到待機 */
#define NRF_CE_PULSE_US     15          /* CE 高電位 ≥ 10 µs */
#define NRF_SEND_TIMEOUT_MS 5

static uint8_t s_ack[NRF_ACK_PIPES][NRF_MAX_PAYLOAD];   /* 每條 pipe 最近一筆 ACK payload */
static uint8_t s_ack_len[NRF_ACK_PIPES];

static uint8_t cmd(uint8_t c)           /* 回傳 STATUS */
{
    uint8_t st;

    PIN_NRF_CSN = 0;
    st = spi_xfer(c);
    PIN_NRF_CSN = 1;
    return st;
}

static uint8_t status(void)
{
    return cmd(CMD_NOP);
}

static void write_buf(uint8_t c, const uint8_t *p, uint8_t n)
{
    PIN_NRF_CSN = 0;
    spi_xfer(c);
    while (n--) {
        spi_xfer(*p++);
    }
    PIN_NRF_CSN = 1;
}

static uint8_t rx_empty(uint8_t st)
{
    return (uint8_t)((st & ST_RX_P_NO) == ST_RX_P_NO);
}

static uint8_t rx_pop(uint8_t *buf)     /* 讀出最舊一包，回傳長度；長度異常就清掉 RX FIFO 並回傳 0 */
{
    uint8_t w, i;

    PIN_NRF_CSN = 0;
    spi_xfer(CMD_R_RX_PL_WID);
    w = spi_xfer(CMD_NOP);
    PIN_NRF_CSN = 1;
    if (w == 0 || w > NRF_MAX_PAYLOAD) {
        cmd(CMD_FLUSH_RX);
        return 0;
    }
    PIN_NRF_CSN = 0;
    spi_xfer(CMD_R_RX_PAYLOAD);
    for (i = 0; i < w; i++) {
        buf[i] = spi_xfer(CMD_NOP);
    }
    PIN_NRF_CSN = 1;
    return w;
}

static void push_ack(uint8_t pipe, const uint8_t *p, uint8_t len)
{
    write_buf((uint8_t)(CMD_W_ACK_PAYLOAD | pipe), p, len);
}

static void init_common(uint8_t channel)
{
    PIN_NRF_CE = 0;
    PIN_NRF_CSN = 1;
    __delay_ms(NRF_POWERUP_MS);
    nrf_write_reg(REG_EN_AA, VAL_EN_AA);
    nrf_write_reg(REG_SETUP_AW, VAL_SETUP_AW);
    nrf_write_reg(REG_SETUP_RETR, VAL_SETUP_RETR);
    nrf_write_reg(REG_RF_CH, channel);
    nrf_write_reg(REG_RF_SETUP, VAL_RF_SETUP);
    nrf_write_reg(REG_FEATURE, VAL_FEATURE);    /* 要比 DYNPD 先設 */
}

static void init_finish(uint8_t config)
{
    cmd(CMD_FLUSH_TX);
    cmd(CMD_FLUSH_RX);
    nrf_write_reg(REG_STATUS, ST_CLEAR_ALL);
    nrf_write_reg(REG_CONFIG, config);          /* 最後才 PWR_UP */
    __delay_ms(NRF_PWRUP_MS);
    g_nrf_irq = 0;
}

void nrf_init_ptx(uint8_t channel, const uint8_t *addr5)
{
    init_common(channel);
    write_buf(CMD_W_REGISTER | REG_RX_ADDR_P0, addr5, RF_ADDR_LEN);
    write_buf(CMD_W_REGISTER | REG_TX_ADDR, addr5, RF_ADDR_LEN);
    nrf_write_reg(REG_EN_RXADDR, VAL_EN_RXADDR_PTX);
    nrf_write_reg(REG_DYNPD, VAL_DYNPD_PTX);
    init_finish(CFG_PTX);
}

void nrf_init_prx(uint8_t channel)
{
    uint8_t addr_ctrl[RF_ADDR_LEN] = RF_ADDR_CTRL_INIT;
    uint8_t addr_ref[RF_ADDR_LEN] = RF_ADDR_REF_INIT;

    init_common(channel);
    write_buf(CMD_W_REGISTER | REG_RX_ADDR_P1, addr_ctrl, RF_ADDR_LEN);
    nrf_write_reg(REG_RX_ADDR_P2, addr_ref[0]);     /* pipe 2 只有最低 byte 不同 */
    nrf_write_reg(REG_EN_RXADDR, VAL_EN_RXADDR_PRX);
    nrf_write_reg(REG_DYNPD, VAL_DYNPD_PRX);
    s_ack_len[0] = 0;
    s_ack_len[1] = 0;
    init_finish(CFG_PRX);
    PIN_NRF_CE = 1;
}

void nrf_set_channel(uint8_t channel)
{
    uint8_t ce = PIN_NRF_CE;

    PIN_NRF_CE = 0;                     /* 換頻道前 CE 要是低電位 */
    nrf_write_reg(REG_RF_CH, channel);
    PIN_NRF_CE = (ce != 0);
}

uint8_t nrf_send(const void *pkt, uint8_t len, void *ack, uint8_t *ack_len)
{
    uint8_t st, res = NRF_TIMEOUT, n = 0;
    uint32_t t0;

    if (ack_len != 0) {
        *ack_len = 0;
    }
    if (len == 0 || len > NRF_MAX_PAYLOAD) {
        return NRF_TIMEOUT;
    }

    PIN_NRF_CE = 0;
    write_buf(CMD_W_TX_PAYLOAD, (const uint8_t *)pkt, len);
    PIN_NRF_CE = 1;
    __delay_us(NRF_CE_PULSE_US);
    PIN_NRF_CE = 0;

    t0 = millis();
    do {
        st = status();
        if (st & (ST_TX_DS | ST_MAX_RT)) {
            break;
        }
    } while ((uint32_t)(millis() - t0) < NRF_SEND_TIMEOUT_MS);

    if (st & ST_TX_DS) {
        res = NRF_OK;
    } else if (st & ST_MAX_RT) {
        res = NRF_MAX_RT;
    }

    if (res == NRF_OK && ack != 0) {
        while (!rx_empty(st) && n < NRF_RX_DEPTH) {     /* 留最新一筆 */
            uint8_t w = rx_pop((uint8_t *)ack);
            if (ack_len != 0) {
                *ack_len = w;
            }
            st = status();
            n++;
        }
    }
    if (!rx_empty(st)) {
        cmd(CMD_FLUSH_RX);
    }

    nrf_write_reg(REG_STATUS, ST_CLEAR_ALL);
    if (res != NRF_OK) {
        cmd(CMD_FLUSH_TX);
    }
    return res;
}

uint8_t nrf_available(uint8_t *pipe)
{
    uint8_t st = status();

    if (rx_empty(st)) {
        return 0;
    }
    if (pipe != 0) {
        *pipe = (uint8_t)((st & ST_RX_P_NO) >> 1);
    }
    return 1;
}

uint8_t nrf_read(void *buf)
{
    return rx_pop((uint8_t *)buf);
}

void nrf_set_ack(uint8_t pipe, const void *pkt, uint8_t len)
{
    const uint8_t *p = (const uint8_t *)pkt;
    uint8_t idx, i;

    if (pipe < RF_PIPE_CTRL || pipe > RF_PIPE_REF || len == 0 || len > NRF_MAX_PAYLOAD) {
        return;
    }
    idx = (uint8_t)(pipe - RF_PIPE_CTRL);
    for (i = 0; i < len; i++) {
        s_ack[idx][i] = p[i];
    }
    s_ack_len[idx] = len;

    if (status() & ST_TX_FULL) {        /* 不該發生：清空後兩條 pipe 各重放一筆 */
        cmd(CMD_FLUSH_TX);
        for (idx = 0; idx < NRF_ACK_PIPES; idx++) {
            if (s_ack_len[idx] != 0) {
                push_ack((uint8_t)(RF_PIPE_CTRL + idx), s_ack[idx], s_ack_len[idx]);
            }
        }
    } else {
        push_ack(pipe, s_ack[idx], len);
    }
}

void nrf_clear_irq(void)
{
    g_nrf_irq = 0;                      /* 先清旗標再清 STATUS，新事件才不會被吃掉 */
    nrf_write_reg(REG_STATUS, ST_CLEAR_ALL);
    if (!rx_empty(status())) {
        g_nrf_irq = 1;                  /* FIFO 還有封包，IRQ 腳不會再有新的下降緣 */
    }
}

uint8_t nrf_read_reg(uint8_t reg)
{
    uint8_t v;

    PIN_NRF_CSN = 0;
    spi_xfer((uint8_t)(CMD_R_REGISTER | (reg & REG_MASK)));
    v = spi_xfer(CMD_NOP);
    PIN_NRF_CSN = 1;
    return v;
}

void nrf_write_reg(uint8_t reg, uint8_t v)
{
    PIN_NRF_CSN = 0;
    spi_xfer((uint8_t)(CMD_W_REGISTER | (reg & REG_MASK)));
    spi_xfer(v);
    PIN_NRF_CSN = 1;
}
