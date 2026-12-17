/* car/game.c  負責人：C（S4）—— 遊戲邏輯：計圈（含檢查點）、陷阱、拿道具、用道具、被攻擊
 * 規格：手冊 S4 第 6–8 節、CLAUDE.md 第 8 節「遊戲規則實作」。
 * 不呼叫任何硬體函式（drive_*、fx_*、nrf_*、rfid_*），全部透過回傳值讓 S3（car/main.c）處理。
 * 唯一的例外是手冊指定的亂數種子 srand(TMR0L ^ millis())，只讀不寫。
 */
#include <stdlib.h>
#include <xc.h>
#include "game.h"
#include "effects.h"
#include "../common/system.h"

#define ITEM_KINDS  3       /* rand() % 3 + 1 → ITEM_BOOST、ITEM_BANANA、ITEM_CHAOS */

static uint8_t  g_started;      /* game_on_race_start() 之後才計圈、拿道具 */
static uint8_t  g_lap;
static uint8_t  g_next_cp;      /* 下一個該過的檢查點；= ZONE_CP1 + CHECKPOINT_COUNT 表示都過了（協定 v3：CP1、CP2） */
static uint8_t  g_item;         /* item_t */
static uint8_t  g_attacks_sent; /* 一直累加，只有 game_reset() 歸零（P5） */
static uint8_t  g_last_attack;  /* ITEM_BANANA 或 ITEM_CHAOS；還沒丟過是 ITEM_NONE */
static uint8_t  g_last_seq;     /* 最近套用過的 attack_seq；0 = 這場還沒被打 */
static uint8_t  g_new_item;     /* 剛拿到道具，等 S3 讀走 */
static uint8_t  g_cp_passed;    /* 依序通過檢查點的累計次數，只有 game_reset() 歸零（P5） */
static uint32_t g_t_lap;        /* 開跑或上次算圈的時間 */
static uint32_t g_t_item;       /* 上次拿到道具的時間 */

void game_reset(void)
{
    g_started = 0;
    g_lap = 0;
    g_next_cp = ZONE_CP1;
    g_item = ITEM_NONE;
    g_attacks_sent = 0;
    g_last_attack = ITEM_NONE;
    g_last_seq = 0;
    g_new_item = 0;
    g_cp_passed = 0;
    effects_start(0);           /* 清除全部效果 */
}

void game_on_race_start(void)
{
    uint32_t now = millis();

    srand((unsigned)(TMR0L ^ (uint16_t)now));
    g_started = 1;
    g_next_cp = ZONE_CP1;
    g_t_lap = now;              /* 起跑在終點門後方；沒依序過完檢查點的過線本來就不算 */
    g_t_item = now - ITEM_COOLDOWN_MS;   /* 開跑後第一個道具格馬上拿得到 */
}

/* 抽一個道具（道具格、過圈共用），Issue #38：
 * - 距上次拿 < ITEM_COOLDOWN_MS 不給（就算已經用掉也一樣）。
 * - 手上沒道具 → 三種隨機。
 * - 手上有道具 → 換成另外兩種之一，item 的值一定改變，手把才會嗶、燈色才會換。 */
static void give_item(uint32_t now)
{
    if ((uint32_t)(now - g_t_item) < ITEM_COOLDOWN_MS) {
        return;
    }
    if (g_item == ITEM_NONE) {
        g_item = (uint8_t)(rand() % ITEM_KINDS + 1);
    } else {
        g_item = (uint8_t)((g_item + (uint8_t)(rand() % 2)) % ITEM_KINDS + 1u);   /* 1→2/3、2→3/1、3→1/2 */
    }
    g_t_item = now;
    g_new_item = 1;
}

void game_on_zone(zone_t z)
{
    uint32_t now;

    if (!g_started) {
        return;
    }
    now = millis();
    if (z == ZONE_FINISH) {
        /* 檢查點都依序過了、而且單圈 ≥ LAP_MIN_MS 才加圈；否則忽略（過終點後倒車再過也不算） */
        if (g_lap < RACE_LAPS && g_next_cp == ZONE_CP1 + CHECKPOINT_COUNT &&
            (uint32_t)(now - g_t_lap) >= LAP_MIN_MS) {
            g_lap++;
            g_t_lap = now;
            g_next_cp = ZONE_CP1;
            /* Issue #38：第 1、2 圈過終點拿一個道具，手上有就換成不同的；最後一圈比賽結束，不給 */
            if (g_lap < RACE_LAPS) {
                give_item(now);
            }
        }
    } else if (z >= ZONE_CP1 && z < ZONE_CP1 + CHECKPOINT_COUNT) {
        if (z == g_next_cp) {   /* 順序不對就忽略，要回頭補過 */
            g_next_cp++;
            g_cp_passed++;      /* 手把看到改變就嗶 2 聲 */
        }
    } else if (z == ZONE_TRAP) {
        effects_start(FXF_SPIN);    /* 和香蕉一樣打轉 FX_SPIN_MS */
    } else if (z == ZONE_ITEMBOX) {
        give_item(now);             /* Issue #38：手上有道具也會換掉 */
    }
}

void game_on_item_button(void)
{
    switch (g_item) {
    case ITEM_BOOST:
        effects_start(FXF_BOOST);
        break;
    case ITEM_BANANA:
    case ITEM_CHAOS:
        g_attacks_sent++;       /* 裁判台看到這個值「改變」就攻擊對手 */
        g_last_attack = g_item;
        break;
    default:
        return;                 /* 沒有道具時按鍵不做事 */
    }
    g_item = ITEM_NONE;
}

void game_on_attack(uint8_t seq, uint8_t item)
{
    if (seq == 0 || seq == g_last_seq) {    /* P5：用「不相等」，seq 255 之後回到 1 */
        return;
    }
    g_last_seq = seq;
    if (item == ITEM_BANANA) {
        effects_start(FXF_SPIN);
    } else if (item == ITEM_CHAOS) {
        effects_start(FXF_CHAOS);
    }
    /* 被打中時手上的道具保留 */
}

void game_task(void)
{
    effects_task();
}

uint8_t game_lap(void)
{
    return g_lap;
}

/* 下一個該過的檢查點（ZONE_CP1..，都過了是 ZONE_CP1 + CHECKPOINT_COUNT）。
 * 只給 test/game 和 car/main.c 印狀態用，不在 game.h 裡（不是公開 API）。 */
uint8_t game_next_cp(void)
{
    return g_next_cp;
}

item_t game_item(void)
{
    return (item_t)g_item;
}

uint8_t game_attacks_sent(void)
{
    return g_attacks_sent;
}

uint8_t game_last_attack(void)
{
    return g_last_attack;
}

uint8_t game_fx_flags(void)
{
    return effects_flags();     /* FXF_LINK_LOST 由 S3 自己加 */
}

uint8_t game_cp_passed(void)
{
    return g_cp_passed;
}

uint8_t game_new_item_event(void)
{
    uint8_t e = g_new_item;

    g_new_item = 0;
    return e;
}
