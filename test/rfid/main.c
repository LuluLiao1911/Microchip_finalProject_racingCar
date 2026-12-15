/* test/rfid/main.c  H3 RFID 讀頭（car/rfid.c、car/zones.c）的終端機測試，對應手冊的 test/rfid。
 * 負責人：C。硬體：自己的 H1 ＋ RF-C1（J7 接 RC522）＋ USB 轉 TTL。UART 9600 8N1，按一個鍵就執行：
 *   v 印 RC522 版本（驗證 1）
 *   u 讀一次卡，印 UID、zone、可以貼進 zones.c 的一行（驗證 2、7）
 *   d 連讀 10 次，印讀到幾次（驗證 3 讀距表）
 *   c 開／關連續模式：每 RFID_POLL_MS 呼叫 rfid_poll()，剛進入格子時印 ZONE xxx（驗證 4、5、7）
 *   m 印連續模式下 rfid_poll() 的最長執行時間，沒卡／有卡分開（驗證 6），印完歸零
 *   ? 說明
 */
#include "system.h"
#include "pins.h"
#include "protocol.h"
#include "../../car/rfid.h"
#include "../../car/zones.h"

uint8_t rfid_read_raw(uint8_t uid[4]);  /* car/rfid.c 內部函式，只給測試用，不在 rfid.h 裡 */

#define LED_HALF_MS     500
#define READ_TIMES      10      /* 手冊 H3 驗證 2、3：每張卡／每個距離 10 次 */
#define UID_LEN         4
#define TMR0_START      6       /* CLAUDE.md 第 5 節：每次中斷 TMR0L += 6，數 250 下 = 1 ms */
#define TMR0_TICK_US    4       /* 32 MHz / 4 / 預除 32 = 250 kHz → 4 µs */
#define US_PER_MS       1000u
#define VER_A           0x91
#define VER_B           0x92
#define VER_CLONE       0x82    /* 相容晶片（非 NXP 原廠），2026-12-12 實測可正常讀卡 */

/* 依 zone_t 的值排列（協定 v2：0–7） */
static const char *const ZONE_NAME[] = { "NONE", "FINISH", "ITEMBOX", "TRAP", "CP1", "CP2", "CP3", "CP4" };
/* ZONE_CARDS 的順序（卡片背面的編號），見 car/zones.c */
static const char *const CARD_NAME[ZONE_CARD_COUNT] = {
    "F-1", "F-2", "F-3", "F-4", "CP1-1", "CP1-2", "CP1-3", "CP1-4", "CP2-1", "CP2-2", "CP2-3",
    "I-A", "I-B", "T-1"
};

static const char *zone_name(uint8_t z)
{
    return (z < sizeof ZONE_NAME / sizeof ZONE_NAME[0]) ? ZONE_NAME[z] : "?";
}

static uint8_t  cont_on;
static uint32_t t_poll;
static uint32_t max_us_nocard, max_us_card;
static uint8_t  unk_uid[UID_LEN];
static uint32_t unk_ms;
static uint8_t  unk_shown;

/* 微秒時間：millis() ＋ TMR0L 已經數了幾下。用來量 rfid_poll() 的時間（只有測試用） */
static uint32_t now_us(void)
{
    uint32_t ms;
    uint8_t t;

    do {
        ms = millis();
        t = TMR0L;
    } while (ms != millis());
    return ms * US_PER_MS + (uint32_t)(uint8_t)(t - TMR0_START) * TMR0_TICK_US;
}

static int8_t find_card(const uint8_t uid[UID_LEN])
{
    uint8_t i, j;

    for (i = 0; i < ZONE_CARD_COUNT; i++) {
        for (j = 0; j < UID_LEN && ZONE_CARDS[i].uid[j] == uid[j]; j++) {
        }
        if (j == UID_LEN) {
            return (int8_t)i;
        }
    }
    return -1;
}

static void print_uid(const uint8_t uid[UID_LEN])
{
    dbg_printf("%02X%02X%02X%02X", uid[0], uid[1], uid[2], uid[3]);
}

static uint8_t ver_ok(uint8_t v)
{
    return (uint8_t)(v == VER_A || v == VER_B || v == VER_CLONE);
}

static void cmd_version(void)
{
    uint8_t v = rfid_version();

    dbg_printf("RC522 VER=0x%02X %s\n", v, ver_ok(v) ? "OK" : "FAIL (check J7 wiring)");
}

static void cmd_read_once(void)
{
    uint8_t uid[UID_LEN];
    int8_t k;

    if (!rfid_read_raw(uid)) {
        dbg_printf("NO CARD\n");
        return;
    }
    k = find_card(uid);
    if (k < 0) {
        dbg_printf("UNKNOWN UID=");
        print_uid(uid);
        dbg_printf("\n  { {0x%02X, 0x%02X, 0x%02X, 0x%02X}, ZONE_ },\n", uid[0], uid[1], uid[2], uid[3]);
        return;
    }
    dbg_printf("UID=");
    print_uid(uid);
    dbg_printf(" ZONE=%s CARD=%s\n", zone_name(ZONE_CARDS[k].zone), CARD_NAME[k]);
}

static void cmd_read_n(void)
{
    uint8_t uid[UID_LEN], i, hits = 0;

    for (i = 0; i < READ_TIMES; i++) {
        hits = (uint8_t)(hits + rfid_read_raw(uid));
    }
    dbg_printf("READ %u/%u\n", (unsigned)hits, (unsigned)READ_TIMES);
}

static void cmd_max(void)
{
    dbg_printf("POLL MAX nocard=%lu us (<=6000) card=%lu us (<=8000)\n",
               (unsigned long)max_us_nocard, (unsigned long)max_us_card);
    max_us_nocard = max_us_card = 0;
}

/* 不在表上的卡：同一張卡在手上不放也只印一次 */
static void report_unknown(const uint8_t uid[UID_LEN], uint32_t now)
{
    uint8_t same = unk_shown && unk_uid[0] == uid[0] && unk_uid[1] == uid[1] &&
                   unk_uid[2] == uid[2] && unk_uid[3] == uid[3];

    if (!same || (uint32_t)(now - unk_ms) >= ZONE_DEBOUNCE_MS) {
        dbg_printf("UNKNOWN UID=");
        print_uid(uid);
        dbg_printf(" -> ZONE_NONE\n");
    }
    unk_uid[0] = uid[0];
    unk_uid[1] = uid[1];
    unk_uid[2] = uid[2];
    unk_uid[3] = uid[3];
    unk_ms = now;
    unk_shown = 1;
}

static void cont_step(uint32_t now)
{
    uint8_t uid[UID_LEN];
    uint32_t t0, dt;
    zone_t z;

    if (!cont_on || (uint32_t)(now - t_poll) < RFID_POLL_MS) {
        return;
    }
    t_poll += RFID_POLL_MS;
    t0 = now_us();
    z = rfid_poll();
    dt = now_us() - t0;

    if (rfid_last_uid(uid)) {
        if (dt > max_us_card) {
            max_us_card = dt;
        }
        if (find_card(uid) < 0) {
            report_unknown(uid, now);
        }
    } else if (dt > max_us_nocard) {
        max_us_nocard = dt;
    }
    if (z != ZONE_NONE) {
        dbg_printf("ZONE %s t=%lu\n", zone_name((uint8_t)z), (unsigned long)now);
    }
}

static void cmd_help(void)
{
    dbg_printf("v version  u read  d read x10  c continuous on/off  m max time\n");
}

int main(void)
{
    uint32_t now, t_led;
    int16_t c;
    uint8_t v;

    system_init();
    rfid_init();
    v = rfid_version();
    dbg_printf("RFID SELFTEST NODE=%u VER=0x%02X %s\n", (unsigned)NODE_ID, v,
               ver_ok(v) ? "OK" : "FAIL");
    cmd_help();
    t_led = millis();

    for (;;) {
        c = dbg_getc();
        switch (c) {
        case -1:
            break;
        case 'v': case 'V':
            cmd_version();
            break;
        case 'u': case 'U':
            cmd_read_once();
            break;
        case 'd': case 'D':
            cmd_read_n();
            break;
        case 'c': case 'C':
            cont_on = (uint8_t)!cont_on;
            t_poll = millis();
            max_us_nocard = max_us_card = 0;
            dbg_printf("CONTINUOUS %s\n", cont_on ? "ON" : "OFF");
            break;
        case 'm': case 'M':
            cmd_max();
            break;
        case '\r': case '\n': case ' ':
            break;
        default:
            cmd_help();
            break;
        }
        now = millis();
        cont_step(now);
        if ((uint32_t)(now - t_led) >= LED_HALF_MS) {
            t_led += LED_HALF_MS;
            PIN_LED_STATUS = !PIN_LED_STATUS;
        }
    }
}
