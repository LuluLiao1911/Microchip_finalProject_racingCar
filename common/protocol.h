/* common/protocol.h  PIC Kart 通訊協定 v1 —— 所有欄位都是 1 byte
 * 負責人：A。修改必須走 P2 流程（Issue → PR → 相關人同意 → PROTO_VERSION +1 → 全部節點重燒）。
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H
#include <stdint.h>

#define PROTO_VERSION        1

#define NODE_CAR1            1
#define NODE_CAR2            2
#define NODE_CTRL1           3
#define NODE_CTRL2           4
#define NODE_REF             5

#define RF_CH_CAR1           76
#define RF_CH_CAR2           100
#define RF_ADDR_LEN          5
#define RF_ADDR_CTRL_INIT    { 0xC1, 0x4B, 0x41, 0x52, 0x54 }   /* 第 1 個 byte 先寫入（LSB） */
#define RF_ADDR_REF_INIT     { 0xC2, 0x4B, 0x41, 0x52, 0x54 }
#define RF_PIPE_CTRL         1
#define RF_PIPE_REF          2
#define RF_CH_MAX            125     /* nRF24L01+ 的頻道上限 */

/* nRF24L01+ 暫存器設定：PTX 與 PRX 只要有一項不同就收不到 */
#define NRF_CFG_PTX          0x0E    /* CONFIG：開機、CRC 2 bytes、發送 */
#define NRF_CFG_PRX          0x0F    /* CONFIG：同上再加接收 */
#define NRF_EN_AA            0x3F
#define NRF_EN_RXADDR_PTX    0x01    /* pipe 0 收 ACK */
#define NRF_EN_RXADDR_PRX    0x06    /* pipe 1、2 */
#define NRF_SETUP_AW         0x03    /* 5 bytes 位址 */
#define NRF_SETUP_RETR       0x23    /* 間隔 750 µs、重送 3 次 */
#define NRF_RF_SETUP         0x06    /* 1 Mbps、0 dBm */
#define NRF_DYNPD_PTX        0x01
#define NRF_DYNPD_PRX        0x06
#define NRF_FEATURE          0x06    /* 動態長度、ACK payload */

#define CTRL_TX_PERIOD_MS    20
#define REF_POLL_PERIOD_MS   25
#define CAR_CTRL_TIMEOUT_MS  300
#define CAR_REF_TIMEOUT_MS   1000
#define CTRL_LINK_TIMEOUT_MS 300
#define REF_LINK_TIMEOUT_MS  500
#define BTN_DEBOUNCE_MS      50
#define RFID_POLL_MS         20
#define ZONE_DEBOUNCE_MS     1000
#define COUNTDOWN_STEP_MS    1000

#define RACE_LAPS            3
#define LAP_MIN_MS           5000
#define ITEM_COOLDOWN_MS     2000
#define FX_BOOST_MS          2000    /* 暫定，會議 3 實測後調整 */
#define FX_SPIN_MS           1000
#define FX_CHAOS_MS          3000
#define PWM_CAP_NORMAL       60      /* %，以 VBAT_REF_MV 為準 */
#define PWM_CAP_BOOST        90      /* 暫定 */
#define VBAT_REF_MV          7400    /* 2 顆 18650 串聯的標稱電壓 */

typedef enum { ITEM_NONE = 0, ITEM_BOOST = 1, ITEM_BANANA = 2, ITEM_CHAOS = 3 } item_t;
typedef enum { RACE_IDLE = 0, RACE_COUNTDOWN = 1, RACE_RUNNING = 2, RACE_FINISHED = 3 } race_state_t;
typedef enum { ZONE_NONE = 0, ZONE_FINISH = 1, ZONE_ITEMBOX = 2 } zone_t;

#define FXF_BOOST            0x01
#define FXF_SPIN             0x02
#define FXF_CHAOS            0x04
#define FXF_LINK_LOST        0x80

#define COLOR_OFF            0       /* bit0 紅、bit1 綠、bit2 藍 */
#define COLOR_RED            1
#define COLOR_GREEN          2
#define COLOR_YELLOW         3
#define COLOR_BLUE           4
#define COLOR_PURPLE         5
#define COLOR_CYAN           6
#define COLOR_WHITE          7
#define ITEM_COLOR(i) ((i) == ITEM_BOOST ? COLOR_GREEN : (i) == ITEM_BANANA ? COLOR_YELLOW : \
                       (i) == ITEM_CHAOS ? COLOR_PURPLE : COLOR_OFF)

#define SND_COUNTDOWN        1       /* SD 卡 mp3/000N.mp3 */
#define SND_GO               2
#define SND_ITEM             3
#define SND_WIN              4

#define PKT_CTRL             0x10
#define PKT_CAR_STATUS       0x11
#define PKT_REF_CMD          0x20
#define PKT_CAR_REPORT       0x21

typedef struct {               /* 手把 → 車（pipe 1），每 20 ms */
    uint8_t type;              /* PKT_CTRL */
    uint8_t seq;               /* 每包 +1 */
    int8_t  throttle;          /* -100..+100，前進為正；已扣中心點，沒做死區 */
    int8_t  steer;             /* -100..+100，右為正 */
    uint8_t item_presses;      /* 道具鍵累計次數 */
} ctrl_pkt_t;

typedef struct {               /* 車 → 手把（pipe 1 ACK payload） */
    uint8_t type;              /* PKT_CAR_STATUS */
    uint8_t item;              /* item_t */
    uint8_t fx_flags;          /* FXF_* */
    uint8_t lap;               /* 0..RACE_LAPS */
    uint8_t race_state;        /* race_state_t */
} car_status_t;

typedef struct {               /* 裁判台 → 車（pipe 2），每台 50 ms */
    uint8_t type;              /* PKT_REF_CMD */
    uint8_t race_id;           /* 每場 +1；車子看到改變就 game_reset() */
    uint8_t race_state;
    uint8_t countdown;         /* 3、2、1；其他狀態 0 */
    uint8_t attack_seq;        /* 1–255 循環；0 = 這場還沒被攻擊 */
    uint8_t attack_item;       /* ITEM_BANANA 或 ITEM_CHAOS */
} ref_cmd_t;

typedef struct {               /* 車 → 裁判台（pipe 2 ACK payload） */
    uint8_t type;              /* PKT_CAR_REPORT */
    uint8_t race_id;
    uint8_t lap;
    uint8_t attacks_sent;      /* 這場累計丟出的攻擊次數 */
    uint8_t last_attack;       /* ITEM_BANANA 或 ITEM_CHAOS */
    uint8_t item;
} car_report_t;

#endif
