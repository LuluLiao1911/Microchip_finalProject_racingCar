/* test/game/main.c  S4 遊戲邏輯（car/game.c、car/effects.c）的終端機測試，對應手冊的 test/game。
 * 負責人：C。UART 9600 8N1，按一個鍵就執行（不用 Enter）：
 *   G 開跑   1–2 過檢查點 CP1–CP2   F 過終點   X 踩陷阱   I 道具格   U 道具鍵
 *   B 被香蕉打（seq+1）   C 被混亂打（seq+1）
 *   S 同一個 seq 再送 5 次   R 新的一場   T 拿道具 300 次統計   P 印目前狀態   ? 說明
 * 效果開始／結束時印 FX xxx ON/OFF t=…，ON 的同時印 effects_apply() 對測試輸入的改變。
 * 不需要車，只要 H1 ＋ USB 轉 TTL。
 */
#include <xc.h>
#include "system.h"
#include "pins.h"
#include "protocol.h"
#include "../../car/game.h"
#include "../../car/effects.h"

uint8_t game_next_cp(void);     /* car/game.c 內部函式，只給測試用，不在 game.h 裡 */

/* UART 傳送緩衝只有 64 bytes，滿了會丟字。每次印之前先等上一段送完（ISR 送完會關 TXIE），
 * 所以每個 say() 要 ≤ 64 字。會阻塞主迴圈幾十 ms，只給這支測試程式用。 */
#define say(...)        do { while (PIE1bits.TXIE) { } dbg_printf(__VA_ARGS__); } while (0)

#define LED_HALF_MS     500
#define STATS_ROUNDS    300     /* 手冊 S4 驗證 5 */
#define STATS_REPORT    50      /* 每 50 輪印一次進度 */
#define RESEND_TIMES    5       /* 手冊 S4 驗證 11 */
#define DEMO_THROTTLE   50      /* 給 effects_apply() 的測試輸入 */
#define DEMO_STEER      40

static const char *const ITEM_NAME[] = { "NONE", "BOOST", "BANANA", "CHAOS" };
static const uint8_t FX_BIT[] = { FXF_BOOST, FXF_SPIN, FXF_CHAOS };
static const char *const FX_NAME[] = { "BOOST", "SPIN", "CHAOS" };

static uint8_t  attack_seq;     /* 模擬裁判台的 attack_seq：1–255 循環 */
static uint8_t  attack_item;
static uint8_t  fx_prev;
static uint32_t fx_t_on[3];

static uint8_t  stats_on, stats_quiet;
static uint16_t stats_round;
static uint16_t stats_count[4];
static uint32_t stats_t;

static const char *item_name(uint8_t i)
{
    return (i <= ITEM_CHAOS) ? ITEM_NAME[i] : "?";
}

static void print_state(void)
{
    uint8_t cp = game_next_cp();

    /* NEXT=CP1、CP2 是下一個該過的檢查點；都過了印 NEXT=FINISH（協定 v3） */
    if (cp >= ZONE_CP1 + CHECKPOINT_COUNT) {
        say("NEXT=FINISH ");
    } else {
        say("NEXT=CP%u ", (unsigned)(cp - ZONE_CP1 + 1));
    }
    say("CPS=%u ", (unsigned)game_cp_passed());   /* v4：依序過檢查點的累計次數，變了手把嗶 2 聲 */
    say("LAP=%u ITEM=%s ATTACKS_SENT=%u LAST=%s FX=%02X%s\n",
               (unsigned)game_lap(), item_name((uint8_t)game_item()), (unsigned)game_attacks_sent(),
               item_name(game_last_attack()), (unsigned)game_fx_flags(),
               game_lap() >= RACE_LAPS ? " FINISHED" : "");
}

static void print_apply(void)
{
    int8_t t = DEMO_THROTTLE, s = DEMO_STEER;
    uint8_t cap = PWM_CAP_NORMAL;

    effects_apply(&t, &s, &cap);
    say("  apply: t %d->%d  s %d->%d  cap %u->%u\n",
               DEMO_THROTTLE, t, DEMO_STEER, s, (unsigned)PWM_CAP_NORMAL, (unsigned)cap);
}

/* 每圈主迴圈檢查效果旗標有沒有變，印 ON/OFF 與持續時間 */
static void watch_fx(uint32_t now)
{
    uint8_t f = game_fx_flags();
    uint8_t changed = (uint8_t)(f ^ fx_prev);
    uint8_t i;

    if (changed == 0) {
        return;
    }
    for (i = 0; i < 3; i++) {
        if (!(changed & FX_BIT[i]) || stats_quiet) {
            continue;
        }
        if (f & FX_BIT[i]) {
            fx_t_on[i] = now;
            say("FX %s ON t=%lu\n", FX_NAME[i], (unsigned long)now);
            print_apply();
        } else {
            say("FX %s OFF t=%lu (%lu ms)\n", FX_NAME[i], (unsigned long)now,
                       (unsigned long)(uint32_t)(now - fx_t_on[i]));
            print_apply();
        }
    }
    fx_prev = f;
}

static void next_seq(void)
{
    attack_seq++;
    if (attack_seq == 0) {      /* 255 之後回到 1（0 代表還沒被攻擊） */
        attack_seq = 1;
    }
}

static void cmd_zone(zone_t z)
{
    uint8_t before = (uint8_t)game_item();

    game_on_zone(z);
    if (z == ZONE_FINISH && game_new_item_event()) {    /* Issue #38：第 1、2 圈過終點拿道具 */
        say("LAP ITEM=%s (was %s)\n", item_name((uint8_t)game_item()), item_name(before));
    }
    if (z == ZONE_ITEMBOX) {
        if (game_new_item_event()) {
            say("ITEM=%s\n", item_name((uint8_t)game_item()));
        } else {
            say("ITEM=%s (no new item)\n", item_name(before));
        }
    } else {
        print_state();
    }
}

static void cmd_attack(uint8_t item)
{
    next_seq();
    attack_item = item;
    say("ATTACK seq=%u item=%s\n", (unsigned)attack_seq, item_name(item));
    game_on_attack(attack_seq, attack_item);
}

static void cmd_resend(void)
{
    uint8_t before = game_fx_flags();
    uint8_t i;

    if (attack_seq == 0) {
        say("send B or C first\n");
        return;
    }
    game_task();
    for (i = 0; i < RESEND_TIMES; i++) {
        game_on_attack(attack_seq, attack_item);
    }
    say("RESEND seq=%u x%u: %s\n", (unsigned)attack_seq, (unsigned)RESEND_TIMES,
               game_fx_flags() == before ? "no new effect" : "NEW EFFECT (FAIL)");
}

static void cmd_reset(void)
{
    game_reset();
    attack_seq = 0;
    stats_on = 0;
    stats_quiet = 0;
    say("RESET\n");
    print_state();
}

static void stats_start(void)
{
    uint8_t i;

    game_reset();
    game_on_race_start();
    for (i = 0; i < 4; i++) {
        stats_count[i] = 0;
    }
    stats_round = 0;
    stats_on = 1;
    stats_quiet = 1;
    stats_t = millis() - ITEM_COOLDOWN_MS;
    say("STATS %u rounds, %u ms each (about %u s)\n", (unsigned)STATS_ROUNDS,
               (unsigned)ITEM_COOLDOWN_MS, (unsigned)(STATS_ROUNDS * (ITEM_COOLDOWN_MS / 1000u)));
}

/* T：每 ITEM_COOLDOWN_MS 做一輪「拿道具 → 用掉」，不阻塞主迴圈 */
static void stats_step(uint32_t now)
{
    if (!stats_on || (uint32_t)(now - stats_t) < ITEM_COOLDOWN_MS) {
        return;
    }
    game_on_zone(ZONE_ITEMBOX);
    if (!game_new_item_event()) {
        return;                 /* 冷卻差 1 ms 還沒到：下一圈再試 */
    }
    stats_t = now;
    stats_count[game_item()]++;
    stats_round++;
    game_on_item_button();
    if (stats_round % STATS_REPORT == 0 && stats_round != 0) {
        say("  %u/%u\n", (unsigned)stats_round, (unsigned)STATS_ROUNDS);
    }
    if (stats_round >= STATS_ROUNDS) {
        stats_on = 0;
        say("STATS BOOST=%u BANANA=%u CHAOS=%u (each 85-115)\n",
                   stats_count[ITEM_BOOST], stats_count[ITEM_BANANA], stats_count[ITEM_CHAOS]);
        game_reset();
        game_task();
        fx_prev = game_fx_flags();
        stats_quiet = 0;
    }
}

static void cmd_help(void)
{
    say("G start  1-2 CP1-CP2  F finish  X trap  I itembox  U use\n");
    say("B banana  C chaos  S resend  R reset  T stats  P state\n");
}

static void run_key(char c)
{
    if (stats_on && c != 'R' && c != 'r') {
        say("stats running, R to stop\n");
        return;
    }
    switch (c) {
    case 'G': case 'g':
        game_on_race_start();
        say("RACE START t=%lu\n", (unsigned long)millis());
        break;
    case '1': case '2':
        cmd_zone((zone_t)(ZONE_CP1 + (c - '1')));
        break;
    case 'F': case 'f':
        cmd_zone(ZONE_FINISH);
        break;
    case 'X': case 'x':
        game_on_zone(ZONE_TRAP);
        game_task();
        watch_fx(millis());     /* 先印 FX SPIN ON，再印狀態 */
        print_state();
        break;
    case 'I': case 'i':
        cmd_zone(ZONE_ITEMBOX);
        break;
    case 'U': case 'u':
        game_on_item_button();
        game_task();
        watch_fx(millis());     /* 先印 FX ON，再印狀態 */
        print_state();
        break;
    case 'B': case 'b':
        cmd_attack(ITEM_BANANA);
        break;
    case 'C': case 'c':
        cmd_attack(ITEM_CHAOS);
        break;
    case 'S': case 's':
        cmd_resend();
        break;
    case 'R': case 'r':
        cmd_reset();
        break;
    case 'T': case 't':
        stats_start();
        break;
    case 'P': case 'p':
        print_state();
        break;
    case '\r': case '\n': case ' ':
        break;
    default:
        cmd_help();
        break;
    }
}

int main(void)
{
    uint32_t now, t_led;
    int16_t c;

    system_init();
    game_reset();
    say("GAME TEST NODE=%u LAP_MIN=%u COOLDOWN=%u\n",
        (unsigned)NODE_ID, (unsigned)LAP_MIN_MS, (unsigned)ITEM_COOLDOWN_MS);
    say("BOOST=%u SPIN=%u CHAOS=%u\n",
        (unsigned)FX_BOOST_MS, (unsigned)FX_SPIN_MS, (unsigned)FX_CHAOS_MS);
    cmd_help();
    t_led = millis();

    for (;;) {
        c = dbg_getc();
        if (c >= 0) {
            run_key((char)c);
        }
        game_task();
        now = millis();
        watch_fx(now);
        stats_step(now);
        if ((uint32_t)(now - t_led) >= LED_HALF_MS) {
            t_led += LED_HALF_MS;
            PIN_LED_STATUS = !PIN_LED_STATUS;
        }
    }
}
