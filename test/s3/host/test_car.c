/* 在電腦上用可控制的時鐘和輸入測試 B 的賽車韌體。 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../../common/pins.h" /* 所有測試的腳位名稱沿用正式映射 */
/* 將韌體的 main 改名後納入本檔，測試自己的 main 可逐圈呼叫 car_task。 */
#define main pic_main
#include "../../../car/main.c"
#undef main

/* xc.h 宣告的模擬暫存器。韌體寫入後，測試用這些變數檢查輸出。 */
latd_t LATDbits;
late_t LATEbits;
latb_t LATBbits;
trisc_t TRISCbits;
ccp1con_t CCP1CONbits;
ccp2con_t CCP2CONbits;
uint8_t T2CON, TMR2, PR2, CCP1CON, CCP2CON, CCPR1L, CCPR2L;
volatile uint8_t g_nrf_irq;

static uint32_t now_ms;  /* 測試控制的 millis 時鐘 */
static uint16_t analog;  /* AN2 的下一筆模擬 ADC 讀值，範圍 0～1023 */
static int16_t uart_key;  /* 待讀的單一字元，-1 表示目前沒有輸入 */
static uint8_t version_reg; /* 開機自檢會讀到的 RFID 版本 */
static zone_t next_zone, last_zone; /* 下一筆卡片輸入與最近轉送給 S4 的區域 */
/* 事件計數讓測試確認每個回呼有執行，以及重送時是否只處理一次。 */
static unsigned resets, starts, item_buttons, zone_events, rfid_reads;
static uint8_t attack_seq, attack_item, fx_flags;
static uint8_t held_item, new_item;

uint32_t millis(void) { return now_ms; } /* 回傳測試主動推進的毫秒時鐘 */
void system_init(void) {}              /* 桌面測試用變數保存周邊狀態 */

/* 驗證輸入的 ADC 通道是 AN2，回傳本次測試指定的原始讀值。 */
uint16_t adc_read(uint8_t channel)
{
    assert(channel == ADC_CH_AN2);
    return analog;
}
/* 回傳一個模擬 UART 字元或 -1，讀完後清空輸入。 */
int16_t dbg_getc(void)
{
    int16_t key = uart_key;
    uart_key = -1;
    return key;
}
void rfid_init(void) {}                             /* RFID 狀態由 fixture 建立 */
uint8_t rfid_version(void) { return version_reg; }    /* 把指定的版本交給開機自檢 */

/* 回傳下一張模擬賽道卡，並將它從輸入清除。 */
zone_t rfid_poll(void)
{
    zone_t zone = next_zone;
    ++rfid_reads;
    next_zone = ZONE_NONE;
    return zone;
}
/* S4 替身。在場次重置時，更新測試的事件計數及道具狀態。 */
void game_reset(void)
{
    ++resets;
    fx_flags = 0;
    held_item = ITEM_NONE;
}
void game_on_race_start(void) { ++starts; }         /* 記錄收到一次開跑通知 */
void game_on_item_button(void) { ++item_buttons; }  /* 記錄收到一次道具鍵事件 */

/* 記錄 S3 傳入的區域代碼，供測試檢查 RFID 事件是否已轉送。 */
void game_on_zone(zone_t zone)
{
    last_zone = zone;
    ++zone_events;
}
/* 保存攻擊序號和道具代碼，供測試比對原始裁判台封包。 */
void game_on_attack(uint8_t seq, uint8_t item)
{
    attack_seq = seq;
    attack_item = item;
}
void game_task(void) {}                           /* 測試直接設定效果，省略遊戲計時 */
uint8_t game_lap(void) { return 0; }                /* 回報固定的圈數 */
item_t game_item(void) { return held_item; }         /* 回報測試指定的持有道具 */
uint8_t game_attacks_sent(void) { return 0; }        /* 回報固定的已送出攻擊次數 */
uint8_t game_last_attack(void) { return ITEM_NONE; } /* 回報最後送出的攻擊為空 */
uint8_t game_fx_flags(void) { return fx_flags; }     /* 回報測試指定的效果位元 */

/* 回傳一次性新道具事件。下一次讀取會得到 0。 */
uint8_t game_new_item_event(void)
{
    uint8_t event = new_item;
    new_item = 0;
    return event;
}
/* 透過 cap 指標模擬加速效果。這個替身只需要改變 PWM 上限。 */
void effects_apply(int8_t *throttle, int8_t *steer, uint8_t *cap)
{
    if (fx_flags & FXF_BOOST) {
        *cap = PWM_CAP_BOOST;
    }
    (void)throttle;
    (void)steer;
}

#if !UART_STUB
/* 模擬 nRF 的單格接收佇列。每條 pipe 各有最新 ACK 與寫入次數。 */
static uint8_t rx_pipe, rx_len, rx_bytes[NRF_MAX_PAYLOAD], rx_ready, rf_channel;
static unsigned ctrl_acks, ref_acks;
static car_status_t ctrl_ack;
static car_report_t ref_ack;

void nrf_init_prx(uint8_t channel) { rf_channel = channel; } /* 保存指定的接收頻道 */

/* 開機自檢讀取 RF_CH 時，回傳 nrf_init_prx 收到的頻道。 */
uint8_t nrf_read_reg(uint8_t reg)
{
    assert(reg == NRF_RF_CH_REGISTER);
    return rf_channel;
}
/* 回傳佇列是否有資料。有資料時，經 pipe 指標交回來源編號。 */
uint8_t nrf_available(uint8_t *pipe)
{
    *pipe = rx_pipe;
    return rx_ready;
}
/* 將本筆資料複製到呼叫者提供的 buf，取出後回傳封包長度（bytes）。 */
uint8_t nrf_read(void *buf)
{
    assert(rx_ready);
    memcpy(buf, rx_bytes, rx_len);
    rx_ready = 0;
    return rx_len;
}
void nrf_clear_irq(void) { g_nrf_irq = 0; } /* 模擬驅動清除 IRQ 旗標 */

/* 驗證 len 符合指定 pipe 的 ACK 結構大小，保存 pkt 內容供測試比對。 */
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

/* 注入長度為 len bytes 的封包到指定 pipe。執行一圈並確認資料與 IRQ 都被處理。 */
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

/* 暫存器的高 8 位乘 4，再加低 2 位，回傳每輪寫入的 PWM 計數。 */
static uint16_t left_pwm(void) { return (4u * CCPR1L) + CCP1CONbits.DC1B; }
static uint16_t right_pwm(void) { return (4u * CCPR2L) + CCP2CONbits.DC2B; }

/* 將紅、綠、藍腳位合併成一個 COLOR_* 值，便於檢查顏色。 */
static uint8_t rgb(void)
{
    return PIN_OUT1 * COLOR_RED |
           PIN_OUT2 * COLOR_GREEN |
           PIN_OUT3 * COLOR_BLUE;
}

/* ms 為要推進的毫秒數。每加 1 ms 呼叫一次 task，例如 drive_task 或 car_task。 */
static void advance(unsigned ms, void (*task)(void))
{
    for (unsigned i = 0; i < ms; ++i) {
        ++now_ms;
        task();
    }
}

/* 將替身資料與事件計數重置，並以 start_ms 設定測試的起始時刻。 */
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

/* H5。輸入油門、方向與時間，檢查兩輪的 PWM 計數和方向腳。 */
static void test_drive(void)
{
    /* 接近 UINT32_MAX 開始測試，第一個 10 ms 週期會跨過時鐘回繞。 */
    fixture(UINT32_MAX - 5u);
    drive_init();
    assert(PR2 == 199 && T2CON == 0x05 && PIN_STBY);
    assert(!left_pwm() && !right_pwm());

    /* ±8 應落在死區。油門與轉向同為 100 時，左輪滿目標、右輪為零。 */
    drive_set(8, -8);
    advance(10, drive_task);
    assert(!left_pwm() && !right_pwm());
    drive_set(100, 100);
    /* 第 9 ms 尚未更新，第 10 ms 開始輸出起轉 PWM。 */
    advance(9, drive_task);
    assert(!left_pwm());
    advance(1, drive_task);
    assert(left_pwm() == DRIVE_MIN_PWM * 8u && !right_pwm());
    /* 第 240 ms 應是 96%（768），第 250 ms 才到 100%（800）。 */
    advance(230, drive_task);
    assert(left_pwm() == 768);
    advance(10, drive_task);
    assert(left_pwm() == 800 && PIN_AIN1 && !PIN_AIN2);
    drive_stop();
    assert(!left_pwm() && !right_pwm());

    /* 原地左轉要求左輪反轉、右輪正轉，PWM 上限可低於起轉門檻。 */
    drive_set(0, -100);
    advance(10, drive_task);
    assert(PIN_AIN2 && PIN_BIN1);
    drive_set_cap(15);
    advance(10, drive_task);
    assert(left_pwm() == 120 && right_pwm() == 120);
    drive_set_cap(0);
    advance(10, drive_task);
    assert(!left_pwm() && !right_pwm());

    /* 反向前先確認仍是前進，再確認有一個週期輸出完全歸零。 */
    drive_stop();
    drive_set_cap(100);
    drive_set(9, 0);
    advance(30, drive_task);
    drive_set(-9, 0);
    advance(20, drive_task);
    assert(PIN_AIN1 && !PIN_AIN2);
    advance(10, drive_task);
    assert(!left_pwm() && !PIN_AIN1 && !PIN_AIN2);
    advance(10, drive_task);
    assert(left_pwm() == DRIVE_MIN_PWM * 8u && PIN_AIN2);
    puts("PASS H5 dead zone / mixing / cap / 250 ms ramp / reversal / stop");
}

/* H4／H6。給定 ADC 階躍輸入，並檢查閃燈與三聲提示音的時間點。 */
static void test_battery_and_fx(void)
{
    fixture(UINT32_MAX - 20u);
    analog = 500;
    battery_init();
    assert(battery_mv() == 500u * 15000ul / 1023u);
    /* 換入一筆 600 後，視窗總和是 7 × 500 + 600。換滿 8 筆後才全為 600。 */
    analog = 600;
    assert(battery_mv() == 4100u * 15000ul / (8u * 1023u));
    for (unsigned i = 0; i < 7; ++i) {
        (void)battery_mv();
    }
    assert(battery_mv() == 600u * 15000ul / 1023u);

    /* 4 Hz 每 250 ms 一週期，蜂鳴器每段響或停 100 ms。 */
    fx_init();
    fx_show(COLOR_PURPLE, 4);
    fx_beep(3);
    fx_task();
    assert(rgb() == COLOR_PURPLE && PIN_OUT4);
    advance(100, fx_task);
    assert(!PIN_OUT4);
    /* 重送相同燈號設定應保持相位，第 125 ms 進入熄燈半週期。 */
    fx_show(COLOR_PURPLE, 4);
    advance(25, fx_task);
    assert(rgb() == COLOR_OFF);
    advance(75, fx_task);
    assert(PIN_OUT4);
    advance(50, fx_task);
    assert(rgb() == COLOR_PURPLE);
    advance(150, fx_task);
    assert(PIN_OUT4);
    advance(100, fx_task);
    assert(!PIN_OUT4);
    /* 8 Hz 一週期 125 ms。第 63 ms 熄燈，第 125 ms 再亮。 */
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
/* ch 是一個模擬 UART 指令，放入後跑一圈，送包間隔由韌體控制。 */
static void key(int16_t ch)
{
    uart_key = ch;
    car_task();
}

/* S3 的 UART 路徑，檢查開跑條件、鍵盤指令和斷線邊界。 */
static void test_s3(void)
{
    fixture(UINT32_MAX - 200u);
    car_init();
    car_task();
    key('w');
    advance(100, car_task);
    /* 快速試車收到手把資料可先起動。一般模式要等裁判台發出開跑。 */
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
    /* 道具按鍵維持同一計數重送時，S4 只收到一筆事件。 */
    key('i');
    advance(80, car_task);
    assert(item_buttons == 1);

    key('q');
    /* 從最後一筆手把資料起算。剩 1 ms 時應仍有 PWM，逾時那一圈則歸零。 */
    uint32_t timeout = CAR_CTRL_TIMEOUT_MS - (uint32_t)(now_ms - car.last_ctrl_ms);
    assert(timeout > 0 && timeout <= CAR_CTRL_TIMEOUT_MS);
    advance(timeout - 1u, car_task);
    assert(left_pwm() && right_pwm());
    advance(1, car_task);
    assert(!left_pwm() && !right_pwm());
    advance(20, car_task);
    assert(rgb() == COLOR_WHITE && !PIN_OUT4);

    /* 恢復送包後，依序驗證左轉、右轉、後退、搖桿歸零。 */
    key('a');
    advance(80, car_task);
    assert(PIN_AIN2 && PIN_BIN1);
    key('d');
    advance(370, car_task);
    assert(PIN_AIN1 && PIN_BIN2);
    key('s');
    advance(370, car_task);
    assert(PIN_AIN2 && PIN_BIN2);
    key(' ');
    advance(370, car_task);
    assert(!left_pwm() && !right_pwm());

    /* 新場次重置遊戲，兩次攻擊的序號持續遞增。 */
    key('n');
    advance(60, car_task);
    assert(resets == 2 && starts == 2 && car.race_id == 1);
    key('b');
    advance(60, car_task);
    assert(attack_seq == 1 && attack_item == ITEM_BANANA);
    key('c');
    advance(60, car_task);
    assert(attack_seq == 2 && attack_item == ITEM_CHAOS);
    /* 攻擊序號的 0 保留給「無攻擊」，模擬裁判台從 255 回到 1 並轉送給 S4。 */
    uart_ref.attack_seq = UINT8_MAX;
    key('b');
    advance(60, car_task);
    assert(attack_seq == 1 && attack_item == ITEM_BANANA);
    key('m');
    puts("PASS S3 UART keys / disconnect at 300 ms / recovery / race and attack events");
}
#else
/* S3 的 nRF 路徑，用模擬封包檢查每台車的頻道、ACK 與兩個逾時門檻。 */
static void test_s3(void)
{
    fixture(UINT32_MAX - 100u);
    version_reg = 0x92;
    car_init();
    /* 開機先備妥兩條 pipe 的 ACK，手把未連線時狀態應帶有斷線旗標。 */
    assert(rf_channel == (NODE_ID == NODE_CAR1 ? RF_CH_CAR1 : RF_CH_CAR2));
    assert(ctrl_acks == 1 && ctrl_ack.type == PKT_CAR_STATUS && ctrl_ack.fx_flags == FXF_LINK_LOST);
    assert(ref_acks == 1 && ref_ack.type == PKT_CAR_REPORT);

    /* 裁判台倒數與手把全油門同時到達。車應亮紅燈、PWM 為 0，並停止讀 RFID。 */
    ref_cmd_t ref = {PKT_REF_CMD, 1, RACE_COUNTDOWN, 3, 0, ITEM_NONE};
    ctrl_pkt_t ctrl = {PKT_CTRL, 10, 100, 0, 0};
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    advance(100, car_task);
    assert(!left_pwm() && rgb() == COLOR_RED && rfid_reads == 0);
    assert(ctrl_ack.race_state == RACE_COUNTDOWN && !(ctrl_ack.fx_flags & FXF_LINK_LOST));

    /* 開跑後開始驅動馬達，並把第一筆終點卡交給遊戲模組。 */
    ref.race_state = RACE_RUNNING;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    next_zone = ZONE_FINISH;
    advance(50, car_task);
    assert(starts == 1 && left_pwm() && last_zone == ZONE_FINISH && zone_events == 1);
    assert(ref_ack.race_id == 1 && resets == 2);
    /* 手把重送同一次按鍵只通知一次，裁判台攻擊保留原序號和道具。 */
    ctrl.item_presses = 1;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    assert(item_buttons == 1);
    ref.attack_seq = 1;
    ref.attack_item = ITEM_CHAOS;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    assert(attack_seq == 1 && attack_item == ITEM_CHAOS && starts == 1);
    advance(100, car_task);

    /* 依序送過短、錯誤型別和油門越界的封包，檢查 ACK 計數與手把逾時。 */
    unsigned acks = ctrl_acks;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl - 1u);
    ctrl.type = PKT_REF_CMD;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    ctrl.type = PKT_CTRL;
    ctrl.throttle = 101;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    assert(ctrl_acks == acks);
    /* 以協定門檻減去已經過的時間，推到手把逾時前一毫秒。 */
    uint32_t ctrl_remaining = CAR_CTRL_TIMEOUT_MS - (uint32_t)(now_ms - car.last_ctrl_ms);
    assert(ctrl_remaining > 0 && ctrl_remaining <= CAR_CTRL_TIMEOUT_MS);
    advance(ctrl_remaining - 1u, car_task);
    assert(left_pwm());
    advance(1, car_task);
    assert(!left_pwm() && !right_pwm());

    /* 恢復手把送包，接著只停止裁判台送包，單獨檢查裁判台的 1000 ms 逾時。 */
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
    /* 手把繼續送包，只讓裁判台連線逼近逾時門檻。 */
    uint32_t ref_remaining = CAR_REF_TIMEOUT_MS - (uint32_t)(now_ms - car.last_ref_ms);
    assert(ref_remaining > 0 && ref_remaining <= CAR_REF_TIMEOUT_MS);
    advance(ref_remaining - 1u, car_task);
    assert(left_pwm());
    advance(1, car_task);
    assert(!left_pwm() && !right_pwm()); /* 裁判台最後一包已過 1000 ms */

    /* 裁判台以新場次回來時，要重新開跑並更新裁判台 ACK。 */
    ref.race_id = 2;
    ref.race_state = RACE_RUNNING;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    advance(50, car_task);
    assert(left_pwm() && starts == 2 && resets == 3 && ref_ack.race_id == 2);

    /* 降低 ADC 電壓，並在取樣視窗更新時檢查道具、混亂、打轉的燈號。 */
    analog = 491; /* 約 7.2 V，8 筆平均收斂後，上限由 54% 提到 61%。 */
    held_item = ITEM_BANANA;
    new_item = 1;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    advance(20, car_task);
    assert(rgb() == COLOR_YELLOW && PIN_OUT4);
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

    /* 比賽結束那一圈就應立即將兩輪 PWM 歸零。 */
    ref.race_state = RACE_FINISHED;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    assert(!left_pwm() && !right_pwm());

    /* 道具鍵計數先到 255，再回繞到 0。兩次變化各觸發一次，重送不增加計數。 */
    unsigned buttons_before_wrap = item_buttons;
    ctrl.item_presses = UINT8_MAX;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    assert(item_buttons == buttons_before_wrap + 1u);
    ctrl.item_presses = 0;
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    radio_packet(RF_PIPE_CTRL, &ctrl, sizeof ctrl);
    assert(item_buttons == buttons_before_wrap + 2u);

    /* 場次同樣依「不同」判斷。場次從 255 回繞到 0 時仍會重置一次遊戲。 */
    unsigned resets_before_wrap = resets;
    ref.race_id = UINT8_MAX;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    assert(resets == resets_before_wrap + 1u);
    ref.race_id = 0;
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    radio_packet(RF_PIPE_REF, &ref, sizeof ref);
    assert(resets == resets_before_wrap + 2u && ref_ack.race_id == 0);
    puts("PASS S3 radio / ACKs / malformed packets / race gating / 300 ms and 1000 ms timeouts");
}
#endif

/* 測試程式入口。輸出 PASS 後回傳 0，供腳本判斷所有斷言皆已通過。 */
int main(void)
{
    test_drive();
    test_battery_and_fx();
    test_s3();
    return 0;
}
