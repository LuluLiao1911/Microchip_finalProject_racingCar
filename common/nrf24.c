/* common/nrf24.c  nRF24L01+ driver (owner: A, S2)
 * All functions may only be called from the main loop; channels and addresses come from protocol.h, register addresses and settings from nrf24.h, pins from pins.h.
 */
#include "nrf24.h"
#include "system.h"
#include "protocol.h"
#include "pins.h"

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
#define ST_RX_P_NO          0x0E        /* STATUS bit 3:1; 111 = RX FIFO empty */
#define ST_MAX_RT           0x10
#define ST_TX_DS            0x20
#define ST_CLEAR_ALL        0x70        /* RX_DR, TX_DS, MAX_RT */

#define NRF_MAX_PAYLOAD     32
#define NRF_RX_DEPTH        3
#define NRF_ACK_PIPES       2
#define NRF_POWERUP_MS      100         /* power-on reset */
#define NRF_PWRUP_MS        5           /* PWR_UP to standby */
#define NRF_CE_PULSE_US     15          /* CE high for >= 10 us */
#define NRF_SEND_TIMEOUT_MS 5

static uint8_t s_ack[NRF_ACK_PIPES][NRF_MAX_PAYLOAD];   /* latest ACK payload of each pipe */
static uint8_t s_ack_len[NRF_ACK_PIPES];

static uint8_t cmd(uint8_t c)           /* returns STATUS */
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

static uint8_t rx_pop(uint8_t *buf)     /* Reads the oldest packet and returns its length; on an invalid length, flushes the RX FIFO and returns 0 */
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
    nrf_write_reg(NRF_REG_EN_AA, NRF_EN_AA);
    nrf_write_reg(NRF_REG_SETUP_AW, NRF_SETUP_AW);
    nrf_write_reg(NRF_REG_SETUP_RETR, NRF_SETUP_RETR);
    nrf_write_reg(NRF_REG_RF_CH, channel);
    nrf_write_reg(NRF_REG_RF_SETUP, NRF_RF_SETUP);
    nrf_write_reg(NRF_REG_FEATURE, NRF_FEATURE);    /* must be set before DYNPD */
}

static void init_finish(uint8_t config)
{
    cmd(CMD_FLUSH_TX);
    cmd(CMD_FLUSH_RX);
    nrf_write_reg(NRF_REG_STATUS, ST_CLEAR_ALL);
    nrf_write_reg(NRF_REG_CONFIG, config);          /* PWR_UP comes last */
    __delay_ms(NRF_PWRUP_MS);
    g_nrf_irq = 0;
}

void nrf_init_ptx(uint8_t channel, const uint8_t *addr5)
{
    init_common(channel);
    write_buf(CMD_W_REGISTER | NRF_REG_RX_ADDR_P0, addr5, RF_ADDR_LEN);
    write_buf(CMD_W_REGISTER | NRF_REG_TX_ADDR, addr5, RF_ADDR_LEN);
    nrf_write_reg(NRF_REG_EN_RXADDR, NRF_EN_RXADDR_PTX);
    nrf_write_reg(NRF_REG_DYNPD, NRF_DYNPD_PTX);
    init_finish(NRF_CFG_PTX);
}

void nrf_init_prx(uint8_t channel)
{
    uint8_t addr_ctrl[RF_ADDR_LEN] = RF_ADDR_CTRL_INIT;
    uint8_t addr_ref[RF_ADDR_LEN] = RF_ADDR_REF_INIT;

    init_common(channel);
    write_buf(CMD_W_REGISTER | NRF_REG_RX_ADDR_P1, addr_ctrl, RF_ADDR_LEN);
    nrf_write_reg(NRF_REG_RX_ADDR_P2, addr_ref[0]);     /* pipe 2 differs only in the lowest byte */
    nrf_write_reg(NRF_REG_EN_RXADDR, NRF_EN_RXADDR_PRX);
    nrf_write_reg(NRF_REG_DYNPD, NRF_DYNPD_PRX);
    s_ack_len[0] = 0;
    s_ack_len[1] = 0;
    init_finish(NRF_CFG_PRX);
    PIN_NRF_CE = 1;
}

void nrf_set_channel(uint8_t channel)
{
    uint8_t ce = PIN_NRF_CE;

    PIN_NRF_CE = 0;                     /* CE must be low before changing the channel */
    nrf_write_reg(NRF_REG_RF_CH, channel);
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
        while (!rx_empty(st) && n < NRF_RX_DEPTH) {     /* keep the latest packet */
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

    nrf_write_reg(NRF_REG_STATUS, ST_CLEAR_ALL);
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

    if (status() & ST_TX_FULL) {        /* should not happen: flush, then reload one payload for each of the two pipes */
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
    g_nrf_irq = 0;                      /* clear the flag before STATUS so that new events are not lost */
    nrf_write_reg(NRF_REG_STATUS, ST_CLEAR_ALL);
    if (!rx_empty(status())) {
        g_nrf_irq = 1;                  /* packets remain in the FIFO, so the IRQ pin will not produce another falling edge */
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
