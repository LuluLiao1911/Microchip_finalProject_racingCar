/* test/rf/main.c  RF 無線板（H2）與 nRF 驅動（S2）的基本測試，對應手冊的 test/rf。
 * UART 9600 8N1，每行一個指令，按 Enter 執行：
 *   r 寫讀 CONFIG、RF_CH 並比對   s 印 STATUS   t 送 1 包   tN 每 20 ms 送一包、共 N 包
 *   x 接收模式（每秒印累計包數）   cN 改到頻道 N   ? 說明
 * 頻道與位址取自 protocol.h；nRF 暫存器編號是 nRF24L01+ 資料手冊的值，只在這個測試程式用。
 */
#include "system.h"
#include "pins.h"
#include "protocol.h"
#include "nrf24.h"

#define REG_CONFIG      0x00
#define REG_RF_CH       0x05
#define REG_STATUS      0x07

#define CMD_LEN         8
#define LED_HALF_MS     500
#define REPORT_MS       1000
#define RX_BATCH        4
#define RX_BUF_LEN      32

enum { MODE_PTX, MODE_PRX };

static uint8_t mode = MODE_PTX;
static uint8_t channel = RF_CH_CAR1;
static uint8_t addr_ctrl[RF_ADDR_LEN] = RF_ADDR_CTRL_INIT;
static ctrl_pkt_t pkt = { PKT_CTRL, 0, 0, 0, 0 };

static char line[CMD_LEN];
static uint8_t line_len;

static uint16_t burst_total, burst_sent, n_ok, n_maxrt, n_timeout;
static uint8_t burst_on;
static uint32_t t_next, t_report, t_led;

static uint32_t rx_count, rx_expect;
static uint16_t rx_bad;
static uint8_t rx_last, rx_started;

static void rx_reset(void)
{
    rx_count = 0;
    rx_expect = 0;
    rx_bad = 0;
    rx_started = 0;
}

static void enter_ptx(void)
{
    nrf_init_ptx(channel, addr_ctrl);
    mode = MODE_PTX;
}

static void enter_prx(void)
{
    nrf_init_prx(channel);
    mode = MODE_PRX;
    rx_reset();
    t_report = millis();
}

static uint8_t send_one(void)
{
    uint8_t ack[RX_BUF_LEN], ack_len;

    pkt.seq++;
    return nrf_send(&pkt, sizeof pkt, ack, &ack_len);
}

static void cmd_regs(void)
{
    uint8_t cfg = (mode == MODE_PRX) ? NRF_CFG_PRX : NRF_CFG_PTX;
    uint8_t probe, got, ok;

    probe = (uint8_t)(cfg ^ 0x01u);
    nrf_write_reg(REG_CONFIG, probe);
    ok = (nrf_read_reg(REG_CONFIG) == probe);
    nrf_write_reg(REG_CONFIG, cfg);
    got = nrf_read_reg(REG_CONFIG);
    ok = (uint8_t)(ok && got == cfg);
    dbg_printf("RF CONFIG W=%02X R=%02X %s\n", (unsigned)cfg, (unsigned)got, ok ? "OK" : "FAIL");

    probe = (uint8_t)(channel ^ 0x01u);
    nrf_write_reg(REG_RF_CH, probe);
    ok = (nrf_read_reg(REG_RF_CH) == probe);
    nrf_write_reg(REG_RF_CH, channel);
    got = nrf_read_reg(REG_RF_CH);
    ok = (uint8_t)(ok && got == channel);
    dbg_printf("RF_CH W=%u R=%u %s\n", (unsigned)channel, (unsigned)got, ok ? "OK" : "FAIL");
}

static void cmd_single(void)
{
    uint32_t t0;
    unsigned dt;
    uint8_t res, irq;

    if (mode != MODE_PTX) {
        enter_ptx();
    }
    burst_on = 0;
    g_nrf_irq = 0;
    t0 = millis();
    res = send_one();
    dt = (unsigned)(uint32_t)(millis() - t0);
    irq = g_nrf_irq;

    if (res == NRF_OK) {
        dbg_printf("TX OK %u ms %s\n", dt, irq ? "IRQ LOW" : "IRQ NOT SEEN");
    } else if (res == NRF_MAX_RT) {
        dbg_printf("%s MAX_RT %u ms\n", irq ? "IRQ LOW" : "IRQ NOT SEEN", dt);
    } else {
        dbg_printf("TIMEOUT %u ms\n", dt);
    }
}

static void cmd_burst(uint16_t n)
{
    if (mode != MODE_PTX) {
        enter_ptx();
    }
    burst_total = n;
    burst_sent = n_ok = n_maxrt = n_timeout = 0;
    burst_on = (n != 0);
    t_next = t_report = millis();
}

static void cmd_channel(uint8_t ch)
{
    channel = ch;
    nrf_set_channel(ch);
    rx_reset();
    dbg_printf("CH=%u\n", (unsigned)ch);
}

static void cmd_help(void)
{
    dbg_printf("r regs  s status  t send1  tN burst  x rx  cN channel(0-%d)\n", RF_CH_MAX);
}

/* 回傳 -1 表示沒有數字或格式不對 */
static int32_t parse_num(const char *s)
{
    uint32_t v = 0;
    uint8_t n = 0;

    while (*s >= '0' && *s <= '9') {
        v = v * 10u + (uint32_t)(*s - '0');
        if (v > 65535u) {
            return -1;
        }
        s++;
        n++;
    }
    return (n != 0 && *s == '\0') ? (int32_t)v : -1;
}

static void run_cmd(void)
{
    int32_t n = parse_num(&line[1]);

    switch (line[0]) {
    case 'r':
        cmd_regs();
        break;
    case 's':
        dbg_printf("STATUS=%02X\n", (unsigned)nrf_read_reg(REG_STATUS));
        break;
    case 't':
        if (line[1] == '\0') {
            cmd_single();
        } else if (n >= 0) {
            cmd_burst((uint16_t)n);
        } else {
            cmd_help();
        }
        break;
    case 'x':
        enter_prx();
        burst_on = 0;
        dbg_printf("RX MODE CH=%u\n", (unsigned)channel);
        break;
    case 'c':
        if (n >= 0 && n <= RF_CH_MAX) {
            cmd_channel((uint8_t)n);
        } else {
            cmd_help();
        }
        break;
    default:
        cmd_help();
        break;
    }
}

static void line_step(void)
{
    int16_t c = dbg_getc();

    if (c < 0) {
        return;
    }
    if (c == '\r' || c == '\n') {
        if (line_len != 0) {
            line[line_len] = '\0';
            line_len = 0;
            dbg_printf("\n");
            run_cmd();
        }
    } else if (c == 0x08 || c == 0x7F) {
        if (line_len != 0) {
            line_len--;
            dbg_printf("\b \b");
        }
    } else if (line_len < CMD_LEN - 1) {
        line[line_len++] = (char)c;
        dbg_putc((char)c);
    }
}

static void burst_step(uint32_t now)
{
    uint8_t res;

    if (!burst_on) {
        return;
    }
    if ((uint32_t)(now - t_next) >= CTRL_TX_PERIOD_MS) {
        t_next += CTRL_TX_PERIOD_MS;
        res = send_one();
        burst_sent++;
        if (res == NRF_OK) {
            n_ok++;
        } else if (res == NRF_MAX_RT) {
            n_maxrt++;
        } else {
            n_timeout++;
        }
    }
    if (burst_sent >= burst_total) {
        burst_on = 0;
        dbg_printf("TX DONE sent=%u ok=%u maxrt=%u timeout=%u\n",
                   burst_sent, n_ok, n_maxrt, n_timeout);
    } else if ((uint32_t)(now - t_report) >= REPORT_MS) {
        t_report += REPORT_MS;
        dbg_printf("TX %u/%u ok=%u maxrt=%u\n", burst_sent, burst_total, n_ok, n_maxrt);
    }
}

static void rx_handle(uint8_t pipe, const uint8_t *b, uint8_t len)
{
    const ctrl_pkt_t *p = (const ctrl_pkt_t *)b;
    uint8_t delta;

    if (pipe != RF_PIPE_CTRL || len != sizeof(ctrl_pkt_t) || p->type != PKT_CTRL) {
        rx_bad++;
        return;
    }
    rx_count++;
    if (!rx_started) {
        rx_started = 1;
        rx_expect = 1;
    } else {
        delta = (uint8_t)(p->seq - rx_last);
        rx_expect += delta;
    }
    rx_last = p->seq;
}

static void rx_step(uint32_t now)
{
    uint8_t buf[RX_BUF_LEN], pipe, n = 0, len;

    if (mode != MODE_PRX) {
        return;
    }
    while (n < RX_BATCH && nrf_available(&pipe)) {
        len = nrf_read(buf);
        rx_handle(pipe, buf, len);
        n++;
    }
    if (n != 0) {
        nrf_clear_irq();
    }
    if ((uint32_t)(now - t_report) >= REPORT_MS) {
        t_report += REPORT_MS;
        if (rx_bad != 0) {
            dbg_printf("RX %lu/%lu bad=%u\n", (unsigned long)rx_count, (unsigned long)rx_expect, rx_bad);
        } else {
            dbg_printf("RX %lu/%lu\n", (unsigned long)rx_count, (unsigned long)rx_expect);
        }
    }
}

int main(void)
{
    uint32_t now;
    uint8_t ok;

    system_init();
    enter_ptx();
    ok = (nrf_read_reg(REG_CONFIG) == NRF_CFG_PTX && nrf_read_reg(REG_RF_CH) == channel);
    dbg_printf("RF SELFTEST RF=%s CH=%u\n", ok ? "OK" : "FAIL", (unsigned)channel);
    t_led = t_report = millis();

    for (;;) {
        line_step();
        now = millis();
        burst_step(now);
        rx_step(now);
        if ((uint32_t)(now - t_led) >= LED_HALF_MS) {
            t_led += LED_HALF_MS;
            PIN_LED_STATUS = !PIN_LED_STATUS;
        }
    }
}
