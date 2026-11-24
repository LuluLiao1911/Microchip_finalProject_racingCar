/* S3：車 1、車 2 共用。NODE_ID 由各自的 MPLAB X configuration 設定。 */
#include <string.h>             /* memcpy 將無線收到的位元組複製到封包結構 */
#include "../common/system.h"   /* 硬體初始化、毫秒時鐘、除錯 UART 與 nRF IRQ 旗標 */
#include "../common/protocol.h" /* 車號、封包欄位、比賽狀態及逾時門檻 */
#include "battery.h"
#include "drive.h"
#include "effects.h"
#include "fx.h"
#include "game.h"
#include "rfid.h"

/* 由 MPLAB X 或測試腳本傳入編譯巨集。預設使用 nRF 並等待裁判台開跑。 */
#ifndef UART_STUB
#define UART_STUB 0
#endif
#ifndef FREE_DRIVE
#define FREE_DRIVE 0
#endif
#if NODE_ID != NODE_CAR1 && NODE_ID != NODE_CAR2
#error "S3 requires NODE_ID=1 or NODE_ID=2"
#endif

#if !UART_STUB
#include "../common/nrf24.h"
#define CAR_RF_CHANNEL (NODE_ID == NODE_CAR1 ? RF_CH_CAR1 : RF_CH_CAR2)
#define NRF_RF_CH_REGISTER 0x05u /* 開機時讀回 RF_CH 做頻道自檢 */
#define NRF_MAX_PAYLOAD 32u      /* nRF24 單筆 payload 的最大位元組數 */
#endif

typedef struct {
    ctrl_pkt_t ctrl;          /* 最近一筆有效的手把指令，包含搖桿與道具鍵計數 */
    uint8_t have_ctrl;        /* 是否收過有效的手把封包 */
    uint8_t have_ref;         /* 是否收過有效的裁判台封包 */
    uint8_t race_id;          /* 裁判台目前指定的場次 */
    uint8_t race_state;       /* 最近收到的比賽狀態 */
    uint8_t last_fx;          /* 上次更新燈號時的道具效果，用於偵測新效果 */
    uint32_t last_ctrl_ms;     /* 最後一次收到有效手把封包的時刻（ms） */
    uint32_t last_ref_ms;      /* 最後一次收到有效裁判台封包的時刻（ms） */
    uint32_t last_update_ms;   /* 上次讀 RFID、電池並更新馬達目標、燈號的時刻（ms） */
} car_state_t;

static car_state_t car;

/* now 是當前毫秒時刻。尚未收過手把封包，或距最後一包已滿 300 ms 時回傳 1。 */
static uint8_t ctrl_is_lost(uint32_t now)
{
    /* 用無號差值計時，讓 millis 跨過 32 位元上限時仍能正確扣算。 */
    return !car.have_ctrl ||
           (uint32_t)(now - car.last_ctrl_ms) >= CAR_CTRL_TIMEOUT_MS;
}

/* 以 now（ms）計算目前可採用的比賽狀態，回傳一個 RACE_* 值。
 * 一般模式下裁判台尚未連線或逾時 1000 ms，視為待機。
 */
static uint8_t race_state(uint32_t now)
{
#if FREE_DRIVE
    (void)now; /* 快速試車直接視為開跑，手把逾時由 ctrl_is_lost 檢查 */
    return RACE_RUNNING;
#else
    if (!car.have_ref || (uint32_t)(now - car.last_ref_ms) >= CAR_REF_TIMEOUT_MS) {
        return RACE_IDLE;
    }
    return car.race_state;
#endif
}

/* pkt 是有效手把封包，now 是收到的時刻（ms）。
 * 儲存油門與方向、更新連線時間，並轉送新發生的道具鍵事件。
 */
static void on_ctrl(const ctrl_pkt_t *pkt, uint32_t now)
{
    /* 手把送累計次數。同一次按鍵重送封包時，計數相同，因此只通知一次。 */
    if (pkt->item_presses != car.ctrl.item_presses) {
        game_on_item_button();
    }
    car.ctrl = *pkt;
    car.have_ctrl = 1;
    car.last_ctrl_ms = now;
}

/* pkt 是有效裁判台封包，now 是收到的時刻（ms）。
 * 更新比賽狀態與連線時間，將換場、開跑、攻擊事件交給 S4。
 */
static void on_ref(const ref_cmd_t *pkt, uint32_t now)
{
    uint8_t new_race = pkt->race_id != car.race_id;
    if (new_race) {
        game_reset();
        car.last_fx = 0;
    }
    /* 一般模式在切入 RUNNING 或收到已開跑的新場次時通知開跑。
     * 快速試車在開機已通知一次，此處只在換場時再次通知。
     */
#if FREE_DRIVE
    if (new_race) {
#else
    if (pkt->race_state == RACE_RUNNING &&
        (new_race || car.race_state != RACE_RUNNING)) {
#endif
        game_on_race_start();
    }
    car.race_id = pkt->race_id;
    car.race_state = pkt->race_state;
    car.have_ref = 1;
    car.last_ref_ms = now;
    game_on_attack(pkt->attack_seq, pkt->attack_item);
}

#if !UART_STUB
/* now 用於判斷連線與比賽狀態，把玩家要看的車況備妥給 RF_PIPE_CTRL 的 ACK。 */
static void ack_ctrl(uint32_t now)
{
    /* 偵測到斷線時，把斷線位元加到效果旗標。道具欄位在封包中固定為 1 byte。 */
    car_status_t status = {
        PKT_CAR_STATUS, (uint8_t)game_item(),
        game_fx_flags() | (ctrl_is_lost(now) ? FXF_LINK_LOST : 0),
        game_lap(), race_state(now)
    };
    nrf_set_ack(RF_PIPE_CTRL, &status, sizeof status);
}

/* 讀取目前的場次、圈數、攻擊與道具資料，備妥裁判台 pipe 的回報 ACK。 */
static void ack_ref(void)
{
    car_report_t report = {
        PKT_CAR_REPORT, car.race_id, game_lap(), game_attacks_sent(),
        game_last_attack(), (uint8_t)game_item()
    };
    nrf_set_ack(RF_PIPE_REF, &report, sizeof report);
}

/* 無線 IRQ 提示有資料時，讀完 RX FIFO、驗證格式並更新各 pipe 的 ACK。 */
static void receive_packets(void)
{
    uint8_t pipe;
    uint8_t buf[NRF_MAX_PAYLOAD];

    if (!g_nrf_irq) {
        return;
    }
    do {
        while (nrf_available(&pipe)) {
            uint8_t len = nrf_read(buf);
            uint32_t now = millis();
            /* 兩種封包各自比對 pipe、長度及型別，通過後才解讀結構欄位。 */
            if (pipe == RF_PIPE_CTRL && len == sizeof(ctrl_pkt_t) && buf[0] == PKT_CTRL) {
                ctrl_pkt_t pkt;
                memcpy(&pkt, buf, sizeof pkt);
                /* 搖桿值超出協定範圍時，跳過本包和連線時間更新。 */
                if (pkt.throttle >= -100 && pkt.throttle <= 100 &&
                    pkt.steer >= -100 && pkt.steer <= 100) {
                    on_ctrl(&pkt, now);
                    ack_ctrl(now);
                }
            } else if (pipe == RF_PIPE_REF && len == sizeof(ref_cmd_t) && buf[0] == PKT_REF_CMD) {
                ref_cmd_t pkt;
                memcpy(&pkt, buf, sizeof pkt);
                /* 比賽狀態欄位是無號值，最大合法狀態為 RACE_FINISHED。 */
                if (pkt.race_state <= RACE_FINISHED) {
                    on_ref(&pkt, now);
                    ack_ref();
                }
            }
        }
        nrf_clear_irq();
        /* 清 IRQ 前若剛到一包，RX FIFO 仍須讀完。 */
    } while (nrf_available(&pipe));
}
#else
#define UART_REF_PERIOD_MS (2u * REF_POLL_PERIOD_MS) /* 裁判台輪流詢問兩台車，單車每兩個間隔收一包 */
#define UART_AXIS 60                               /* 鍵盤方向鍵模擬的搖桿幅度 */

static ctrl_pkt_t uart_ctrl;  /* 鍵盤指令更新後，等待下一次送出的手把封包 */
static ref_cmd_t uart_ref;    /* 鍵盤指令更新後，等待下一次送出的裁判台封包 */
static uint8_t uart_ctrl_on;  /* q 會關閉手把模擬送包，方向鍵可重新開啟 */
static uint32_t uart_last_ctrl_ms, uart_last_ref_ms; /* 各自上一次送包的時刻（ms） */
static uint32_t loop_max_ms;  /* UART 測試中量到的最長一圈主迴圈時間（ms） */

/* now 為起始時刻（ms）。清空模擬封包，讓首次符合條件時可立刻送包。 */
static void uart_init(uint32_t now)
{
    uart_ctrl = (ctrl_pkt_t){ .type = PKT_CTRL };
    uart_ref = (ref_cmd_t){ .type = PKT_REF_CMD };
    uart_ctrl_on = 0;
    uart_last_ctrl_ms = now - CTRL_TX_PERIOD_MS;
    uart_last_ref_ms = now - UART_REF_PERIOD_MS;
    loop_max_ms = 0;
}

/* 每圈讀一筆鍵盤輸入，依 now（ms）決定是否把更新後的模擬封包交給共用處理函式。 */
static void uart_receive(uint32_t now)
{
    int16_t key = dbg_getc(); /* S1 回傳收到的字元，-1 代表目前沒有字元 */
    switch (key) {
        case 'w':
        case 's':
        case 'a':
        case 'd':
        case ' ':
            /* w/s 設油門，a/d 設轉向，空白讓兩軸回到零。 */
            uart_ctrl.throttle = key == 'w' ? UART_AXIS : key == 's' ? -UART_AXIS : 0;
            uart_ctrl.steer = key == 'd' ? UART_AXIS : key == 'a' ? -UART_AXIS : 0;
            uart_ctrl_on = 1;
            break;
        case 'q': uart_ctrl_on = 0; break;     /* 停止送手把封包，等待逾時保護生效 */
        case 'i': ++uart_ctrl.item_presses; break; /* 模擬手把增加道具鍵計數 */
        /* 0～3 依序模擬待機、三秒倒數、開跑及結束。 */
        case '0': uart_ref.race_state = RACE_IDLE; break;
        case '1': uart_ref.race_state = RACE_COUNTDOWN; uart_ref.countdown = 3; break;
        case '2': uart_ref.race_state = RACE_RUNNING; break;
        case '3': uart_ref.race_state = RACE_FINISHED; break;
        case 'n':
            /* 場次加一。在新場次清除尚未送出的模擬攻擊。 */
            ++uart_ref.race_id;
            uart_ref.attack_seq = 0;
            uart_ref.attack_item = ITEM_NONE;
            break;
        case 'b':
        case 'c':
            /* 0 代表沒有攻擊，因此序號滿 255 後回到 1。b 是香蕉，c 是混亂。 */
            uart_ref.attack_seq = uart_ref.attack_seq == UINT8_MAX ? 1 : uart_ref.attack_seq + 1u;
            uart_ref.attack_item = key == 'b' ? ITEM_BANANA : ITEM_CHAOS;
            break;
        /* m 顯示目前記錄的最長一圈主迴圈耗時。 */
        case 'm': dbg_printf("LOOP_MAX=%lu ms\n", (unsigned long)loop_max_ms); break;
        default: break;
    }
    if (uart_ref.race_state != RACE_COUNTDOWN) {
        uart_ref.countdown = 0;
    }
    /* 裁判台持續重送目前狀態。手把開啟時按自己的間隔送出操控封包。 */
    if ((uint32_t)(now - uart_last_ref_ms) >= UART_REF_PERIOD_MS) {
        uart_last_ref_ms = now;
        on_ref(&uart_ref, now);
    }
    if (uart_ctrl_on && (uint32_t)(now - uart_last_ctrl_ms) >= CTRL_TX_PERIOD_MS) {
        uart_last_ctrl_ms = now;
        ++uart_ctrl.seq;
        on_ctrl(&uart_ctrl, now);
    }
}
#endif

/* state 是目前比賽狀態，lost 為手把斷線旗標。依優先順序設定燈號和提示音。 */
static void show_status(uint8_t state, uint8_t lost)
{
    uint8_t flags = game_fx_flags();
    uint8_t new_fx = flags & (uint8_t)~car.last_fx; /* 篩出這一次才亮起的效果旗標 */
    uint8_t new_item = game_new_item_event();       /* 讀取並消耗新道具提示事件 */
    item_t item = game_item();
    car.last_fx = flags;

    /* 斷線顯示優先，接著顯示轉圈、混亂、加速、道具或比賽狀態。 */
    if (lost) {
        fx_show(COLOR_WHITE, 4);
    } else if (flags & FXF_SPIN) {
        fx_show(COLOR_RED, 8);
        if (new_fx & FXF_SPIN) {
            fx_beep(3);
        }
    } else if (flags & FXF_CHAOS) {
        fx_show(COLOR_PURPLE, 4);
        if (new_fx & FXF_CHAOS) {
            fx_beep(3);
        }
    } else if (flags & FXF_BOOST) {
        fx_show(COLOR_GREEN, 8);
        if (new_fx & FXF_BOOST) {
            fx_beep(1);
        }
    } else if (item != ITEM_NONE) {
        fx_show(ITEM_COLOR(item), 0);
        if (new_item) {
            fx_beep(1);
        }
    } else if (state == RACE_COUNTDOWN) {
        fx_show(COLOR_RED, 0);
    } else {
        fx_show(state == RACE_RUNNING ? COLOR_OFF : COLOR_BLUE, 0);
    }
}

/* 每 20 ms 呼叫。state 決定是否讀賽道卡，state 和 lost 共同決定是否更新馬達目標。
 * 每次都更新電池取樣與狀態燈。立即停車由 car_task 判斷。
 */
static void update_periodic(uint8_t state, uint8_t lost)
{
    if (state == RACE_RUNNING) {
        zone_t zone = rfid_poll();
        if (zone != ZONE_NONE) {
            game_on_zone(zone);
        }
    }

    uint16_t mv = battery_mv(); /* 新增一筆 ADC 取樣，取得平均電池電壓（mV） */
    if (state == RACE_RUNNING && !lost) {
        if (mv == 0) {
            drive_stop(); /* 無有效電壓值時停止馬達，也避免用 0 作除數 */
        } else {
            int8_t throttle = car.ctrl.throttle;
            int8_t steer = car.ctrl.steer;
            uint8_t cap = PWM_CAP_NORMAL;
            /* S4 透過指標修改這一圈的油門、轉向與 PWM 上限。 */
            effects_apply(&throttle, &steer, &cap);
            /* 以標稱電壓和實測電壓的比值修正上限，最多 100%。 */
            uint32_t compensated = (uint32_t)cap * VBAT_REF_MV / mv;
            drive_set_cap(compensated > 100 ? 100 : (uint8_t)compensated);
            drive_set(throttle, steer);
        }
    }
    show_status(state, lost);
}

/* DEBUG 開啟時，輸出車號、RF 頻道自檢、RFID 版本與電池電壓。 */
static void selftest(void)
{
#if DEBUG
#if UART_STUB
    const char *rf = "STUB";
#else
    const char *rf = nrf_read_reg(NRF_RF_CH_REGISTER) == CAR_RF_CHANNEL ? "OK" : "FAIL";
#endif
    uint8_t version = rfid_version();             /* RC522 常見版本為 0x91 或 0x92 */
    uint16_t decivolts = (battery_mv() + 50u) / 100u; /* 以 0.1 V 為單位四捨五入 */
    /* 整數除法和餘數分別顯示伏特的小數點前後，由 S1 的除錯 UART 輸出。 */
    if (version == 0x91 || version == 0x92) {
        dbg_printf("CAR%u SELFTEST RF=%s RFID=0x%02X VBAT=%u.%uV\n",
                   (unsigned)NODE_ID, rf, (unsigned)version,
                   (unsigned)(decivolts / 10u), (unsigned)(decivolts % 10u));
    } else {
        dbg_printf("CAR%u SELFTEST RF=%s RFID=NONE VBAT=%u.%uV\n",
                   (unsigned)NODE_ID, rf,
                   (unsigned)(decivolts / 10u), (unsigned)(decivolts % 10u));
    }
#endif
}

/* 先初始化 S1，再建立車況並啟動馬達、電源監測、燈號與封包來源。 */
static void car_init(void)
{
    system_init();
    car = (car_state_t){0};
    drive_init();
    battery_init();
    fx_init();
    rfid_init();
    game_reset();
#if FREE_DRIVE
    game_on_race_start();
#endif
#if UART_STUB
    uart_init(millis());
#else
    nrf_init_prx(CAR_RF_CHANNEL);
    ack_ctrl(millis());
    ack_ref();
#endif
    selftest();
    car.last_update_ms = millis() - RFID_POLL_MS; /* 讓第一圈主迴圈立即更新 */
}

/* 執行一圈賽車主迴圈。先處理封包，再判斷是否停車，最後依間隔更新周邊。 */
static void car_task(void)
{
#if UART_STUB
    uint32_t loop_start_ms = millis();
    uart_receive(loop_start_ms);
#else
    receive_packets();
#endif
    uint32_t now = millis();
    uint8_t state = race_state(now);
    uint8_t lost = ctrl_is_lost(now);
    /* 每圈都檢查開跑條件與手把連線，一旦不成立就立即把 PWM 歸零。 */
    if (state != RACE_RUNNING || lost) {
        drive_stop();
    }

    game_task(); /* S4 推進遊戲狀態與效果計時 */
    if ((uint32_t)(now - car.last_update_ms) >= RFID_POLL_MS) {
        car.last_update_ms = now;
        update_periodic(state, lost);
    }
    drive_task(); /* H5 判斷 10 ms 更新間隔，推進馬達斜坡 */
    fx_task();    /* H6 按目前時間輸出車燈與蜂鳴器 */
#if UART_STUB
    uint32_t loop_ms = millis() - loop_start_ms;
    if (loop_ms > loop_max_ms) {
        loop_max_ms = loop_ms;
    }
#endif
}

/* PIC 重置後的入口。初始化一次，之後持續執行 car_task。 */
void main(void)
{
    car_init();
    for (;;) {
        car_task();
    }
}
