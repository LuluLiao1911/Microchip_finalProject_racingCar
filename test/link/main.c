/* test/link/main.c  Two-board test and fake car for LINK (S2); corresponds to test/link in the manual.
 * The role is set by NODE_ID: 1, 2 = car (PRX, can act as a fake car); 3, 4 = handset (PTX, sends ctrl_pkt_t); 5 = referee (PTX, sends ref_cmd_t).
 * UART 9600 8N1, one command per line, press Enter to run it.
 *   PTX: g or gN sends one packet per period, N packets in total (g = 3000 packets)  v toggles printing of every ACK  q stop  cN change channel
 *   PRX: m switches the ACK content (echo: puts the received seq into the next ACK; car: car_status_t and car_report_t of a fake car)
 *        lN laps  iN item  fN fx_flags  sN race_state  a or aN attack count +1 (N = attack item, default banana)
 *        z reset state and statistics  p print state  cN change channel
 * The ACK in echo mode uses the test-only format echo_ack_t, not a protocol packet.
 */
#include "system.h"
#include "pins.h"
#include "protocol.h"
#include "nrf24.h"

#if NODE_ID == NODE_CAR1
#define NODE_NAME "CAR1"
#elif NODE_ID == NODE_CAR2
#define NODE_NAME "CAR2"
#elif NODE_ID == NODE_CTRL1
#define NODE_NAME "CTRL1"
#elif NODE_ID == NODE_CTRL2
#define NODE_NAME "CTRL2"
#elif NODE_ID == NODE_REF
#define NODE_NAME "REF"
#else
#error "NODE_ID must be 1 to 5"
#endif

#if NODE_ID == NODE_CAR1 || NODE_ID == NODE_CAR2
#define IS_PRX 1
#else
#define IS_PRX 0
#endif

#if NODE_ID == NODE_CAR2 || NODE_ID == NODE_CTRL2
#define BOOT_CH RF_CH_CAR2
#else
#define BOOT_CH RF_CH_CAR1
#endif


#define CMD_LEN         8
#define LED_HALF_MS     500
#define REPORT_MS       1000
#define RX_BUF_LEN      32
#define DEFAULT_BURST   3000u
#define LINK_DOWN_FAILS 3

typedef struct {
    uint8_t type;               /* PKT_CAR_STATUS */
    uint8_t seq;                /* seq received in the previous packet (attack_seq for the referee role) */
    uint8_t pipe;
} echo_ack_t;

static uint8_t channel = BOOT_CH;
static char line[CMD_LEN];
static uint8_t line_len;
static uint32_t t_report, t_led;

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

static void cmd_channel(uint8_t ch);
static void cmd_help(void);
static void run_cmd(void);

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

#if !IS_PRX

#if NODE_ID == NODE_REF
#define TX_PERIOD_MS    (2 * REF_POLL_PERIOD_MS)
#define MY_PIPE         RF_PIPE_REF
static uint8_t addr[RF_ADDR_LEN] = RF_ADDR_REF_INIT;
static ref_cmd_t pkt = { PKT_REF_CMD, 1, RACE_IDLE, 0, 0, ITEM_BANANA };
#else
#define TX_PERIOD_MS    CTRL_TX_PERIOD_MS
#define MY_PIPE         RF_PIPE_CTRL
static uint8_t addr[RF_ADDR_LEN] = RF_ADDR_CTRL_INIT;
static ctrl_pkt_t pkt = { PKT_CTRL, 0, 0, 0, 0 };
#endif

static uint8_t burst_on, verbose, link_up, fail_streak, prev_valid, prev_ok, prev_seq;
static uint16_t burst_total, n_sent, n_ok, n_maxrt, n_timeout, n_ack, n_badack, n_other, t_max;
static uint32_t t_next;

static uint8_t next_seq(void)
{
#if NODE_ID == NODE_REF
    pkt.attack_seq = (uint8_t)(pkt.attack_seq == 255u ? 1u : pkt.attack_seq + 1u);
    return pkt.attack_seq;
#else
    pkt.seq++;
    return pkt.seq;
#endif
}

static unsigned percent(uint16_t part, uint16_t whole)
{
    return (whole == 0) ? 0u : (unsigned)((uint32_t)part * 100u / whole);
}

static void print_stats(const char *tag)
{
    dbg_printf("%s %u/%u ok=%u(%u%%) maxrt=%u to=%u ack=%u(%u%%) badack=%u other=%u tmax=%u ms\n",
               tag, n_sent, burst_total, n_ok, percent(n_ok, n_sent), n_maxrt, n_timeout,
               n_ack, percent(n_ack, n_ok), n_badack, n_other, t_max);
}

static void tx_one(void)
{
    uint8_t ack[RX_BUF_LEN], ack_len, res, seq;
    const echo_ack_t *a = (const echo_ack_t *)ack;
    uint32_t t0 = millis();
    unsigned dt;

    seq = next_seq();
    res = nrf_send(&pkt, sizeof pkt, ack, &ack_len);
    dt = (unsigned)(uint32_t)(millis() - t0);
    if (dt > t_max) {
        t_max = (uint16_t)dt;
    }
    n_sent++;

    if (res == NRF_OK) {
        n_ok++;
        fail_streak = 0;
        if (!link_up) {
            link_up = 1;
            dbg_printf("LINK UP t=%lu\n", (unsigned long)t0);
        }
        if (ack_len == sizeof(echo_ack_t) && a->type == PKT_CAR_STATUS && a->pipe == MY_PIPE) {
            n_ack++;
            if (prev_valid && prev_ok && a->seq != prev_seq) {
                n_badack++;
            }
            if (verbose) {
                dbg_printf("%u:%u\n", (unsigned)seq, (unsigned)a->seq);
            }
        } else if (ack_len != 0) {
            n_other++;
        } else if (verbose) {
            dbg_printf("%u:-\n", (unsigned)seq);
        }
    } else {
        if (res == NRF_MAX_RT) {
            n_maxrt++;
        } else {
            n_timeout++;
        }
        if (fail_streak < 255u) {
            fail_streak++;
        }
        if (fail_streak == LINK_DOWN_FAILS && link_up) {
            link_up = 0;
            dbg_printf("LINK DOWN t=%lu\n", (unsigned long)t0);
        }
    }
    prev_seq = seq;
    prev_valid = 1;
    prev_ok = (uint8_t)(res == NRF_OK);
}

static void burst_start(uint16_t n)
{
    burst_total = n;
    n_sent = n_ok = n_maxrt = n_timeout = n_ack = n_badack = n_other = t_max = 0;
    prev_valid = 0;
    burst_on = (n != 0);
    t_next = t_report = millis();
}

static void burst_step(uint32_t now)
{
    if (!burst_on) {
        return;
    }
    if ((uint32_t)(now - t_next) >= TX_PERIOD_MS) {
        t_next += TX_PERIOD_MS;
        tx_one();
    }
    if (n_sent >= burst_total) {
        burst_on = 0;
        print_stats("DONE");
    } else if ((uint32_t)(now - t_report) >= REPORT_MS) {
        t_report += REPORT_MS;
        print_stats("TX");
    }
}

static void cmd_channel(uint8_t ch)
{
    channel = ch;
    nrf_set_channel(ch);
    dbg_printf("CH=%u\n", (unsigned)ch);
}

static void cmd_help(void)
{
    dbg_printf("g/gN burst  v acks  q stop  cN channel(0-%d)\n", NRF_CH_MAX);
}

static void run_cmd(void)
{
    int32_t n = parse_num(&line[1]);

    switch (line[0]) {
    case 'g':
        if (line[1] == '\0') {
            burst_start((uint16_t)DEFAULT_BURST);
        } else if (n >= 0) {
            burst_start((uint16_t)n);
        } else {
            cmd_help();
        }
        break;
    case 'v':
        verbose = !verbose;
        dbg_printf("VERBOSE %s\n", verbose ? "ON" : "OFF");
        break;
    case 'q':
        burst_on = 0;
        print_stats("STOP");
        break;
    case 'c':
        if (n >= 0 && n <= NRF_CH_MAX) {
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

static void role_init(void)
{
    nrf_init_ptx(channel, addr);
}

static uint8_t role_cfg(void)
{
    return NRF_CFG_PTX;
}

static void role_step(uint32_t now)
{
    burst_step(now);
}

#else

static uint8_t echo_mode = 1;
static uint32_t rx1_count, rx1_expect, rx2_count;
static uint16_t rx_bad;
static uint8_t rx1_last, rx1_started;
static uint8_t last_seq[2];
static uint8_t last_presses, presses_valid;
static int8_t last_thr, last_steer;
static ref_cmd_t last_ref;

static uint8_t same_bytes(const void *a, const void *b, uint8_t n)
{
    const uint8_t *p = (const uint8_t *)a;
    const uint8_t *q = (const uint8_t *)b;

    while (n--) {
        if (*p++ != *q++) {
            return 0;
        }
    }
    return 1;
}
static uint8_t ref_valid;
static uint8_t f_item, f_fx, f_lap, f_state, f_attacks, f_last_attack, f_race_id;

static void refresh_ack(uint8_t pipe)
{
    if (echo_mode) {
        echo_ack_t a;

        a.type = PKT_CAR_STATUS;
        a.seq = last_seq[pipe - 1u];
        a.pipe = pipe;
        nrf_set_ack(pipe, &a, sizeof a);
    } else if (pipe == RF_PIPE_CTRL) {
        car_status_t s;

        s.type = PKT_CAR_STATUS;
        s.item = f_item;
        s.fx_flags = f_fx;
        s.lap = f_lap;
        s.race_state = f_state;
        s.cp_passed = 0;
        nrf_set_ack(pipe, &s, sizeof s);
    } else {
        car_report_t r;

        r.type = PKT_CAR_REPORT;
        r.race_id = f_race_id;
        r.lap = f_lap;
        r.attacks_sent = f_attacks;
        r.last_attack = f_last_attack;
        r.item = f_item;
        nrf_set_ack(pipe, &r, sizeof r);
    }
}

static void stats_reset(void)
{
    rx1_count = rx1_expect = rx2_count = 0;
    rx_bad = 0;
    rx1_started = 0;
}

static void car_reset(void)
{
    f_item = f_fx = f_lap = f_attacks = f_last_attack = 0;
}

static void on_ctrl(const uint8_t *b, uint8_t len)
{
    const ctrl_pkt_t *p = (const ctrl_pkt_t *)b;

    if (len != sizeof(ctrl_pkt_t) || p->type != PKT_CTRL) {
        rx_bad++;
        return;
    }
    rx1_count++;
    if (!rx1_started) {
        rx1_started = 1;
        rx1_expect = 1;
    } else {
        rx1_expect += (uint8_t)(p->seq - rx1_last);
    }
    rx1_last = p->seq;
    last_seq[0] = p->seq;
    last_thr = p->throttle;
    last_steer = p->steer;
    if (presses_valid && p->item_presses != last_presses) {
        dbg_printf("ITEM PRESS n=%u\n", (unsigned)p->item_presses);
    }
    last_presses = p->item_presses;
    presses_valid = 1;
    refresh_ack(RF_PIPE_CTRL);
}

static void on_ref(const uint8_t *b, uint8_t len)
{
    const ref_cmd_t *p = (const ref_cmd_t *)b;

    if (len != sizeof(ref_cmd_t) || p->type != PKT_REF_CMD) {
        rx_bad++;
        return;
    }
    rx2_count++;
    last_seq[1] = p->attack_seq;
    if (!echo_mode) {
        if (p->race_id != f_race_id) {
            car_reset();
            f_race_id = p->race_id;
        }
        if (!ref_valid || !same_bytes(&last_ref, p, (uint8_t)sizeof last_ref)) {
            dbg_printf("REF id=%u state=%u cd=%u aseq=%u aitem=%u\n",
                       (unsigned)p->race_id, (unsigned)p->race_state, (unsigned)p->countdown,
                       (unsigned)p->attack_seq, (unsigned)p->attack_item);
            last_ref = *p;
            ref_valid = 1;
        }
    }
    refresh_ack(RF_PIPE_REF);
}

static void print_state(void)
{
    dbg_printf("MODE=%s item=%u fx=%u lap=%u state=%u atk=%u last=%u id=%u thr=%d steer=%d\n",
               echo_mode ? "echo" : "car", (unsigned)f_item, (unsigned)f_fx, (unsigned)f_lap,
               (unsigned)f_state, (unsigned)f_attacks, (unsigned)f_last_attack, (unsigned)f_race_id,
               (int)last_thr, (int)last_steer);
}

static void cmd_channel(uint8_t ch)
{
    channel = ch;
    nrf_set_channel(ch);
    stats_reset();
    dbg_printf("CH=%u\n", (unsigned)ch);
}

static void cmd_help(void)
{
    dbg_printf("m mode  lN lap  iN item  fN fx  sN state  a/aN attack  z reset  p state  cN ch\n");
}

static void set_field(uint8_t *field, int32_t n, int32_t max)
{
    if (n >= 0 && n <= max) {
        *field = (uint8_t)n;
        print_state();
    } else {
        cmd_help();
    }
}

static void run_cmd(void)
{
    int32_t n = parse_num(&line[1]);

    switch (line[0]) {
    case 'm':
        echo_mode = !echo_mode;
        print_state();
        break;
    case 'l':
        set_field(&f_lap, n, RACE_LAPS);
        break;
    case 'i':
        set_field(&f_item, n, ITEM_CHAOS);
        break;
    case 'f':
        set_field(&f_fx, n, 255);
        break;
    case 's':
        set_field(&f_state, n, RACE_FINISHED);
        break;
    case 'a':
        if (line[1] == '\0') {
            n = ITEM_BANANA;
        }
        if (n == ITEM_BANANA || n == ITEM_CHAOS) {
            f_attacks++;
            f_last_attack = (uint8_t)n;
            print_state();
        } else {
            cmd_help();
        }
        break;
    case 'z':
        car_reset();
        stats_reset();
        print_state();
        break;
    case 'p':
        print_state();
        break;
    case 'c':
        if (n >= 0 && n <= NRF_CH_MAX) {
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

static void role_init(void)
{
    nrf_init_prx(channel);
    refresh_ack(RF_PIPE_CTRL);
    refresh_ack(RF_PIPE_REF);
}

static uint8_t role_cfg(void)
{
    return NRF_CFG_PRX;
}

static void role_step(uint32_t now)
{
    uint8_t buf[RX_BUF_LEN], pipe, len, n = 0;

    while (n < 4 && nrf_available(&pipe)) {
        len = nrf_read(buf);
        if (pipe == RF_PIPE_CTRL) {
            on_ctrl(buf, len);
        } else if (pipe == RF_PIPE_REF) {
            on_ref(buf, len);
        } else {
            rx_bad++;
        }
        n++;
    }
    if (n != 0) {
        nrf_clear_irq();
    }
    if ((uint32_t)(now - t_report) >= REPORT_MS) {
        t_report += REPORT_MS;
        dbg_printf("RX1 %lu/%lu RX2 %lu", (unsigned long)rx1_count, (unsigned long)rx1_expect,
                   (unsigned long)rx2_count);
        if (rx_bad != 0) {
            dbg_printf(" bad=%u", rx_bad);
        }
        dbg_printf("\n");
    }
}

#endif

int main(void)
{
    uint32_t now;
    uint8_t ok;

    system_init();
    role_init();
    ok = (nrf_read_reg(NRF_REG_CONFIG) == role_cfg() && nrf_read_reg(NRF_REG_RF_CH) == channel);
    dbg_printf("%s LINKTEST RF=%s CH=%u\n", NODE_NAME, ok ? "OK" : "FAIL", (unsigned)channel);
    t_led = t_report = millis();

    for (;;) {
        line_step();
        now = millis();
        role_step(now);
        if ((uint32_t)(now - t_led) >= LED_HALF_MS) {
            t_led += LED_HALF_MS;
            PIN_LED_STATUS = !PIN_LED_STATUS;
        }
    }
}
