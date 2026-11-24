/* S3 模擬器測試。由賽車的 car/main.c 進入，輸入與時鐘由下列替身提供。 */
#include "../../../common/pins.h"
#include "../../../common/system.h"
#include "../../../car/effects.h"
#include "../../../car/game.h"
#include "../../../car/rfid.h"

/* 這個驗證組態用 XC8 和 UART 替身，讓倒數限制生效並關閉除錯輸出。 */
#if !defined(__XC8) || S3_SIM != 1 || UART_STUB != 1 || FREE_DRIVE != 0 || DEBUG != 0
#error "Use XC8 with S3_SIM=1, UART_STUB=1, FREE_DRIVE=0 and DEBUG=0"
#endif

enum {
    FAIL_IDLE = 1,       /* 待機時的 PWM、Timer2 或藍燈不符 */
    FAIL_COUNTDOWN = 2,  /* 倒數時的 PWM 或紅燈不符 */
    FAIL_RUNNING = 3,    /* 開跑後的 PWM 或方向腳不符 */
    FAIL_TIMEOUT = 4,    /* 斷線前後的 PWM 不符 */
    FAIL_LINK_LED = 5,   /* 斷線後的白燈不符 */
    SIM_PASS = 0xa5      /* 所有檢查通過 */
};

enum {
    SIM_STOP_INPUT_MS = 350, /* 測試在這個時刻注入 q */
    /* 從 0 ms 開始按協定週期送包，取 q 之前最近一次送包時刻。 */
    SIM_LAST_CTRL_MS = ((SIM_STOP_INPUT_MS - 1u) / CTRL_TX_PERIOD_MS) * CTRL_TX_PERIOD_MS,
    SIM_CTRL_DEADLINE_MS = SIM_LAST_CTRL_MS + CAR_CTRL_TIMEOUT_MS
};

volatile uint8_t s3_sim_result;  /* 0＝執行中。可在 MPLAB X 的 Watches 讀取結果。 */
static uint32_t sim_ms;          /* 由程式主動推進的毫秒時鐘 */

/* 把結果代碼寫入 Watches 可見的變數，停在原地等除錯器。 */
static void finish(uint8_t result)
{
    s3_sim_result = result;
    for (;;) {
        NOP();  /* 在此設中斷點，觀察 s3_sim_result。 */
    }
}

/* 檢查兩路 PWM 的高 8 位和低 2 位，全部為零時回傳 1。 */
static uint8_t pwm_is_zero(void)
{
    return CCPR1L == 0 && CCPR2L == 0 &&
           CCP1CONbits.DC1B == 0 && CCP2CONbits.DC2B == 0;
}

/* 測試讀取 B 模組寫入的 LAT 與 CCP 暫存器，周邊由各 B 模組的 init 建立初始狀態。 */
void system_init(void) {}

uint32_t millis(void) { return sim_ms; }

/* 只有 pins.h 指定的電池通道回傳 553，約為 8.1 V。其他通道回傳 0。 */
uint16_t adc_read(uint8_t channel)
{
    return channel == ADC_CH_AN2 ? 553 : 0;
}

/* 依測試時刻回傳一個 UART 指令。其餘時刻回傳 -1。 */
int16_t dbg_getc(void)
{
    switch (sim_ms) {
        case   0: return 'w'; /* 持續送前進控制，直到收到 q */
        case  60: return '1'; /* 裁判台開始倒數 */
        case 120: return '2'; /* 下一筆裁判台封包通知開跑 */
        case SIM_STOP_INPUT_MS: return 'q'; /* 接下來等待手把逾時 */
        default:  return -1;
    }
}

void game_task(void)
{
    /* 主迴圈每次呼叫一次。在推進假時鐘之前檢查 PIC 暫存器。 */
    switch (sim_ms) {
        case 40:
            /* 待機時藍燈亮，雙輪 PWM 為零，Timer2 使用規格指定設定。 */
            if (!pwm_is_zero() || PR2 != 199 || T2CON != 0x05 ||
                PIN_OUT1 || PIN_OUT2 || !PIN_OUT3) {
                finish(FAIL_IDLE);
            }
            break;
        case 120:
            /* 開跑指令尚未送成裁判台封包，此時仍應是倒數紅燈。 */
            if (!pwm_is_zero() || !PIN_OUT1 || PIN_OUT2 || PIN_OUT3) {
                finish(FAIL_COUNTDOWN);
            }
            break;
        case 330:
            /* 60 × 54% 取整為 32%，256 counts 的高 8 位為 64。 */
            if (CCPR1L != 64 || CCPR2L != 64 ||
                CCP1CONbits.DC1B != 0 || CCP2CONbits.DC2B != 0 ||
                !PIN_AIN1 || PIN_AIN2 || !PIN_BIN1 || PIN_BIN2) {
                finish(FAIL_RUNNING);
            }
            break;
        case SIM_CTRL_DEADLINE_MS - 1:
            /* 最後一筆手把封包後 299 ms，應仍在驅動。 */
            if (pwm_is_zero()) {
                finish(FAIL_TIMEOUT);
            }
            break;
        case SIM_CTRL_DEADLINE_MS:
            /* 最後一筆手把封包後滿 300 ms，應立刻將 PWM 歸零。 */
            if (!pwm_is_zero()) {
                finish(FAIL_TIMEOUT);
            }
            break;
        case SIM_CTRL_DEADLINE_MS + RFID_POLL_MS:
            /* 斷線白燈的亮燈區段，RGB 三個輸出都應為 1。 */
            finish(PIN_OUT1 && PIN_OUT2 && PIN_OUT3 ? SIM_PASS : FAIL_LINK_LED);
            break;
    }
    ++sim_ms;
}

/* 下方替身提供 S3 所需的 RFID、S4 介面。場景固定回報沒有卡片、道具和效果。 */
void rfid_init(void) {}
zone_t rfid_poll(void) { return ZONE_NONE; }
void game_reset(void) {}
void game_on_race_start(void) {}
void game_on_zone(zone_t zone) { (void)zone; }
void game_on_item_button(void) {}
void game_on_attack(uint8_t seq, uint8_t item) { (void)seq; (void)item; }
item_t game_item(void) { return ITEM_NONE; }
uint8_t game_fx_flags(void) { return 0; }
uint8_t game_new_item_event(void) { return 0; }

/* S4 正式介面會透過指標修正油門、轉向和上限。這個場景保留傳入的三個值。 */
void effects_apply(int8_t *throttle, int8_t *steer, uint8_t *cap)
{
    (void)throttle;
    (void)steer;
    (void)cap;
}
