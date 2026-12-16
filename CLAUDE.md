# CLAUDE.md — PIC Kart 實體道具賽車

這個 repo 是微算機期末專題「PIC Kart」的韌體。這份檔案是給 Claude（Claude Code）讀的專案規則，也適合組員快速查閱。
完整規格在 `docs/PIC_Kart_硬體模組手冊.pdf`（每個模組都有 9 節規格書與驗證清單）；這份檔案和手冊衝突時，以手冊為準，並提醒使用者。

**目錄**

1. [專案概要](#1-專案概要)
2. [最高守則（優先於一切）](#2-最高守則優先於一切)
3. [repo 結構](#3-repo-結構)
4. [模組與負責人](#4-模組與負責人)
5. [資源分配](#5-資源分配)
6. [腳位與標準接頭](#6-腳位pinsh與標準接頭)
7. [通訊協定](#7-通訊協定)
8. [各模組 API](#8-各模組-api)
9. [燈號規則](#9-燈號規則車燈與手把燈相同)
10. [程式撰寫規則](#10-程式撰寫規則)
11. [常見錯誤提醒](#11-常見錯誤提醒)

---

## 1. 專案概要

- 實體簡化版瑪利歐賽車：2 台車、2 支手把、1 個裁判台，共 5 個節點，每個節點一顆 PIC18F4520。
- 節點之間用 nRF24L01+ 無線通訊；車底 RC522 讀賽道上的 RFID 卡（終點門、檢查點 CP1、CP2、道具格、陷阱格）。
- 規則：3 圈；一圈要依序通過 CP1→CP2 再過終點才算，單圈少於 5 秒不算；第 1、2 圈過終點拿一個道具（手上有就換成另一種）；踩到陷阱格打轉 1 秒；道具 3 種：加速（自己）、香蕉（對手打轉 1 秒）、混亂（對手左右顛倒 3 秒）；一次只能持有一個道具，再拿到會換成另一種；拿到後 2 秒內不再拿。
- 工具鏈：MPLAB X＋XC8，C99。內部振盪器 8 MHz × PLL = 32 MHz。
- MPLAB X configuration 與 `NODE_ID`：`car1`=1、`car2`=2、`ctrl1`=3、`ctrl2`=4、`ref`=5（用 `-DNODE_ID=n` 定義）。

## 2. 最高守則（優先於一切）

| # | 守則 | 說明 |
|---|---|---|
| P1 | 協定只有一份正本 | 封包、常數、enum、顏色、音效編號只從 `common/protocol.h` 取；腳位只從 `common/pins.h` 取。不准在程式裡寫魔術數字或另外定義一份 |
| P2 | 改協定要走流程 | 改 `protocol.h`、`pins.h`、接頭腳序、或別人會呼叫的函式：開 Issue → A 發 PR → 用到的人同意 → `PROTO_VERSION` +1 → 全部節點重燒 |
| P3 | 只透過 API 用別人的模組 | 只呼叫各模組公開的函式；不直接寫別人的腳位、暫存器、全域變數 |
| P4 | 中斷只設旗標，SPI 只在主迴圈 | 中斷裡只能設旗標、累加計數、更新時間 |
| P5 | 事件用計數與序號，比較用「不相等」 | `item_presses`、`attacks_sent`、`attack_seq`、`race_id` 都是累加值；不用「大於」比較（會繞回） |
| P6 | 時間用 `millis()` 與協定常數 | `(uint32_t)(now - t0) >= XXX_MS`，`XXX_MS` 來自 `protocol.h` |
| P7 | 接頭第 1 腳 GND、第 2 腳 5V | 接線照標準接頭表；要改接線先改文件 |
| P8 | 協定沒寫到就問，不要猜 | 開 Issue 問 A，決定後補進手冊 |

判斷是不是協定：**改了之後，別人的程式或板子會不會跟著壞？** 會就是協定。

### 給 Claude 的工作規則

- 動手前先確認使用者是誰、負責哪些檔案（見第 4 節）。**不要修改不屬於該使用者的檔案**；需要時說明要改什麼，建議開 Issue 或 PR 給擁有者。
- 任何會動到 `common/protocol.h`、`common/pins.h`、`common/config_bits.c`、`common/isr.c`、或第 8 節 API 簽名的修改，先停下來告知使用者這屬於 P2 流程。
- 程式裡出現數字常數時，先檢查 `protocol.h` 是否已有對應名稱。
- 別人的模組還沒完成時，用第 8 節列出的替身（空函式或 UART 指令），不要自己去實作別人的模組。
- 新增功能時同時更新或新增 `test/<代號>/` 的測試程式，對應手冊第 3 節的驗證項目。
- 不使用 `printf` 以外的標準函式庫大型功能；不使用動態記憶體（`malloc`）。

## 3. repo 結構

```
common/      config_bits.c  pins.h  system.c/.h  isr.c  protocol.h  nrf24.c/.h   ← A
car/         main.c ← B   drive.c  battery.c  fx.c ← B   rfid.c  zones.h  game.c  effects.c ← C
controller/  main.c  input.c  led.c  beep.c ← D
referee/     main.c ← A   lcd.c  lights.c  audio.c ← D
test/<代號>/  各模組的測試程式（擁有者同該模組）
docs/modules/<代號>.md   驗證紀錄、實測數值、照片
docs/PIC_Kart_硬體模組手冊.pdf
```

- 分支：`名字/模組`，例如 `c/rfid`。
- commit／PR 標題寫通過了哪些驗證，例如「H3 驗證 1–5 通過」。
- 會議前一晚把通過驗證的模組合併進 `main`；見面時大家燒同一版 `main`。

## 4. 模組與負責人

| 代號 | 模組 | 負責人 | 檔案 |
|---|---|---|---|
| H1 | CORE 核心板（PIC＋標準接頭）×5 | 規格 A；A×2、B、C、D 各做 1 | 硬體 |
| H2 | RF 無線板 ×5 | A×2、C×2（車用）、D×1 | 硬體 |
| H3 | RFID 讀頭 ×2 | C | `car/rfid.c`、`car/zones.h` |
| H4 | CPWR 車用電源板 ×2（2 顆 18650 串聯） | B | `car/battery.c` |
| H5 | MOT 馬達驅動板 ×2（TB6612FNG） | B | `car/drive.c` |
| H6 | FX 車燈板 ×2（蜂鳴器已移到 H8） | B | `car/fx.c` |
| H7 | CHS 底盤 ×2 | E | 機構 |
| H8 | JOY 手把板 ×2（含蜂鳴器） | D | `controller/input.c`、`controller/led.c`、`controller/beep.c` |
| H9 | PANEL 裁判台面板（LCD1602、起跑燈） | D | `referee/lcd.c`、`referee/lights.c` |
| H10 | AUD 音效板（DFPlayer Mini） | D | `referee/audio.c` |
| H11 | TRK 賽道 | E | 機構 |
| S1 | COMMON 共用韌體 | A | `common/config_bits.c`、`pins.h`、`system.c/.h`、`isr.c` |
| S2 | LINK 無線協定與驅動 | A | `common/protocol.h`、`common/nrf24.c/.h`、`test/rf`、`test/link` |
| S3 | CAR 賽車主程式 | B | `car/main.c` |
| S4 | GAME 遊戲邏輯與道具效果 | C | `car/game.c/.h`、`car/effects.c/.h` |
| S5 | CTRL 手把主程式 | D | `controller/main.c` |
| S6 | REF 裁判台主程式 | A | `referee/main.c` |

組裝：車＝CORE＋H4＋H5＋H6＋H2（車用）＋H3＋H7；手把＝CORE＋H2＋H8；裁判台＝CORE＋H2＋H9＋H10。

## 5. 資源分配

| 資源 | 用途 | 誰設定 |
|---|---|---|
| 時脈 | 內部 8 MHz × PLL = 32 MHz | S1 |
| Timer0 | 8 位元、預除 1:32、每次中斷 `TMR0L += 6` → 1 ms，提供 `millis()` | S1 |
| Timer2＋CCP1／CCP2 | 車的馬達 PWM：PR2=199、預除 1:4 → 10 kHz，佔空比 0–800 | H5（`drive.c`） |
| Timer1、Timer3 | 保留，要用先問 | — |
| MSSP（SPI） | mode 0、Fosc/64 = 500 kHz：`SSPSTAT=0x40`、`SSPCON1=0x22`；nRF 與 RC522 共用 | S1 |
| EUSART | 9600 8N1：`BRG16=1`、`BRGH=1`、`SPBRG=832`；除錯或 DFPlayer | S1 |
| ADC | `ADCON1=0x0C`（只有 AN0–AN2 類比）、`ADCON2=0x92` | S1 |
| 中斷 | `IPEN=0`；整個專案只有 `common/isr.c` 一個中斷函式 | S1 |

設定位元：`OSC=INTIO67`、`FCMEN=OFF`、`IESO=OFF`、`PWRT=ON`、`BOREN=SBORDIS`、`BORV=1`（約 4.3 V）、`WDT=OFF`、`MCLRE=ON`、`LVP=OFF`、`PBADEN=OFF`、`CCP2MX=PORTC`、`XINST=OFF`。

## 6. 腳位（`pins.h`）與標準接頭

| 名稱 | 腳位（DIP 腳號） | 方向 | 用在 |
|---|---|---|---|
| `PIN_LED_STATUS` | RA5（7） | 出 | 全部 |
| `PIN_NRF_CSN` | RD1（20） | 出 | 全部 |
| `PIN_NRF_CE` | RC0（15） | 出 | 全部 |
| `PIN_NRF_IRQ` | RB4（37），RB 變化中斷（TTL 輸入） | 入 | 全部 |
| `PIN_RFID_SS` | RD0（19） | 出 | 車；其他節點保持高電位 |
| `PIN_AIN1` `PIN_AIN2` `PIN_BIN1` `PIN_BIN2` `PIN_STBY` | RD2–RD6（21、22、27、28、29） | 出 | 車 |
| PWMA、PWMB | RC2／CCP1（17）、RC1／CCP2（16） | 出 | 車 |
| `PIN_LCD_RS` `PIN_LCD_E` `PIN_LCD_D4`–`D7` | RD2–RD7 | 出 | 裁判台 |
| `PIN_IN1` `PIN_IN2` `PIN_IN3` | RB1／INT1（34）、RB2／INT2（35）、RB3（36） | 入（內部上拉，按下＝低） | 依節點 |
| `PIN_OUT1`–`PIN_OUT4` | RE0（8）、RE1（9）、RE2（10）、RB0（33） | 出 | 依節點 |
| AN0–AN2 | RA0–RA2（2–4） | 類比 | 依節點 |
| SPI | SCK RC3（18）、MISO RC4（23）、MOSI RC5（24） | | 全部 |
| UART | TX RC6（25）、RX RC7（26） | | 全部 |

nRF IRQ 不接 INT0：INT0 是施密特輸入，5V 下要約 4V 才算高，nRF 的 3.3V 讀不準；RB4 變化中斷是 TTL 輸入。

| 接頭 | 腳序 |
|---|---|
| J1 電源 | 1 GND、2 5V（輸入）、3 GND、4 5V（輸出給 H10） |
| J2 SPI | 1 GND、2 5V、3 SCK、4 MOSI、5 MISO、6 nRF CSN、7 nRF CE、8 nRF IRQ、9 RFID SS |
| J3 D 埠 | 1 GND、2 5V、3 RD2、4 RD3、5 RD4、6 RD5、7 RD6、8 RD7、9 RC2/CCP1、10 RC1/CCP2 |
| J4 輸入 | 1 GND、2 5V、3 AN0、4 AN1、5 AN2、6 IN1、7 IN2、8 IN3 |
| J5 輸出 | 1 GND、2 5V、3 OUT1、4 OUT2、5 OUT3、6 OUT4 |
| J6 UART | 1 GND、2 TX、3 RX |
| J7 RFID 座（在車用 H2 上，3.3V） | 1 SDA、2 SCK、3 MOSI、4 MISO、5 IRQ（不接）、6 GND、7 RST（3.3V）、8 3.3V |

各節點用途：J3 在車接馬達（AIN1、AIN2、BIN1、BIN2、STBY、—、PWMA、PWMB）、在裁判台接 LCD（RS、E、D4–D7）；J4 在手把接搖桿 X／Y、搖桿鍵、道具鍵，在車只用第 5 腳（電池分壓），在裁判台只用第 6 腳（開始鍵）；J5 在車是 RGB、在手把是 RGB＋蜂鳴器、在裁判台是紅 1–3＋綠燈。

## 7. 通訊協定

- 車子是 PRX，永遠在收；手把與裁判台是 PTX。車子的回傳放在 ACK payload，不切換收發模式。
- 車 1 頻道 76、車 2 頻道 100；手把只在自己車的頻道送。裁判台每 25 ms 輪流切到一台車的頻道問一次（每台 20 Hz）。
- 車子 pipe 1 收手把、pipe 2 收裁判台。

```c
/* common/protocol.h  PIC Kart 通訊協定 v4 —— 所有欄位都是 1 byte */
#ifndef PROTOCOL_H
#define PROTOCOL_H
#include <stdint.h>

#define PROTO_VERSION        4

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
#define CHECKPOINT_COUNT     2       /* 一圈要依序通過 ZONE_CP1、ZONE_CP2 才能過終點加圈；ZONE_CP3、ZONE_CP4 保留不用 */
#define ITEM_COOLDOWN_MS     2000
#define FX_BOOST_MS          2000    /* 暫定，會議 3 實測後調整 */
#define FX_SPIN_MS           1000
#define FX_CHAOS_MS          3000
#define PWM_CAP_NORMAL       60      /* %，以 VBAT_REF_MV 為準 */
#define PWM_CAP_BOOST        90      /* 暫定 */
#define VBAT_REF_MV          7400    /* 2 顆 18650 串聯的標稱電壓 */

typedef enum { ITEM_NONE = 0, ITEM_BOOST = 1, ITEM_BANANA = 2, ITEM_CHAOS = 3 } item_t;
typedef enum { RACE_IDLE = 0, RACE_COUNTDOWN = 1, RACE_RUNNING = 2, RACE_FINISHED = 3 } race_state_t;
typedef enum { ZONE_NONE = 0, ZONE_FINISH = 1, ZONE_ITEMBOX = 2, ZONE_TRAP = 3,
               ZONE_CP1 = 4, ZONE_CP2 = 5, ZONE_CP3 = 6, ZONE_CP4 = 7 } zone_t;   /* CP 連號：第幾個 = z - ZONE_CP1 */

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
    uint8_t cp_passed;         /* 這場累計依序通過的檢查點次數；手把看到改變就嗶 2 聲（v4） */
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
```

**協定規則：**

1. 道具鍵：車子比對 `item_presses` 和上次看到的值，不同就呼叫一次 `game_on_item_button()`。
2. 攻擊：車子丟出時 `attacks_sent` +1；裁判台看到某台車的 `attacks_sent` 變了，就把對手的 `attack_seq` +1（255 之後回到 1）並填 `attack_item`；對手車看到 `attack_seq` 和上次套用的不同（且不為 0）就套用一次效果。
3. 新的一場：裁判台倒數開始時 `race_id` +1、兩台 `attack_seq` 歸 0；車子看到 `race_id` 改變就 `game_reset()`。
4. ACK payload：車子開機時 pipe 1、2 各放一筆；之後每收到某 pipe 的封包，就為該 pipe 補一筆最新的。TX FIFO 最多 2 筆；遇到 TX_FULL 就 FLUSH_TX 後兩條各重放一筆。
5. 收到封包先檢查 `type` 與長度，不對就丟掉；裁判台不採用 `race_id` 不符的回報。

**nRF24L01+ 暫存器：**

| 暫存器 | PTX（手把、裁判台） | PRX（車） |
|---|---|---|
| CONFIG 0x00 | 0x0E | 0x0F |
| EN_AA 0x01 | 0x3F | 0x3F |
| EN_RXADDR 0x02 | 0x01 | 0x06 |
| SETUP_AW 0x03 | 0x03 | 0x03 |
| SETUP_RETR 0x04 | 0x23（750 µs、3 次） | 0x23 |
| RF_SETUP 0x06 | 0x06（1 Mbps、0 dBm） | 0x06 |
| RX_ADDR_P0 0x0A | ＝TX_ADDR | — |
| RX_ADDR_P1 0x0B | — | `RF_ADDR_CTRL_INIT` |
| RX_ADDR_P2 0x0C | — | 0xC2（1 byte） |
| TX_ADDR 0x10 | 手把 `RF_ADDR_CTRL_INIT`；裁判台 `RF_ADDR_REF_INIT` | — |
| DYNPD 0x1C | 0x01 | 0x06 |
| FEATURE 0x1D | 0x06 | 0x06 |

## 8. 各模組 API

```c
/* S1 common/system.h */
void     system_init(void);                   /* 每個 main() 第一行 */
uint32_t millis(void);
uint16_t adc_read(uint8_t ch);                /* ch 0–2 */
uint8_t  spi_xfer(uint8_t b);                 /* 只能在主迴圈 */
void     uart_write(const uint8_t *buf, uint8_t n);  /* 64 bytes 傳送緩衝，中斷送出 */
void     dbg_putc(char c);
int16_t  dbg_getc(void);                      /* 沒字回傳 -1 */
/* dbg_printf(...)：DEBUG=1 時是 printf，0 時什麼都不做；裁判台正式版 DEBUG=0 */
extern volatile uint8_t  g_nrf_irq, g_in1_edge, g_in2_edge;
extern volatile uint32_t g_in1_ms, g_in2_ms;

/* S2 common/nrf24.h */
#define NRF_OK 0
#define NRF_MAX_RT 1
#define NRF_TIMEOUT 2
void    nrf_init_ptx(uint8_t channel, const uint8_t *addr5);
void    nrf_init_prx(uint8_t channel);
void    nrf_set_channel(uint8_t channel);
uint8_t nrf_send(const void *pkt, uint8_t len, void *ack, uint8_t *ack_len);   /* 阻塞 ≤ 5 ms */
uint8_t nrf_available(uint8_t *pipe);
uint8_t nrf_read(void *buf);
void    nrf_set_ack(uint8_t pipe, const void *pkt, uint8_t len);
void    nrf_clear_irq(void);
uint8_t nrf_read_reg(uint8_t reg);
void    nrf_write_reg(uint8_t reg, uint8_t v);

/* H3 car/rfid.h、car/zones.h */
void    rfid_init(void);
uint8_t rfid_version(void);                   /* 0x91 或 0x92 正常 */
zone_t  rfid_poll(void);                      /* 每 RFID_POLL_MS；只在剛進入格子時回傳，依類型防彈跳；≤ 8 ms */
uint8_t rfid_last_uid(uint8_t uid[4]);
typedef struct { uint8_t uid[4]; uint8_t zone; } zone_card_t;
#define ZONE_CARD_COUNT 14                    /* 終點 4、CP1 4、CP2 3、道具格 2、陷阱 1 */
extern const zone_card_t ZONE_CARDS[ZONE_CARD_COUNT];

/* H4 car/battery.h */
void     battery_init(void);
uint16_t battery_mv(void);                    /* adc_read(2) × 15000 / 1023，8 次平均；< 6800 印 LOW BATTERY */

/* H5 car/drive.h */
#define DRIVE_DEADZONE 8
#define DRIVE_RAMP_PER_10MS 4
#define DRIVE_MIN_PWM 25                      /* 實測後修改 */
#define DRIVE_TRIM_L 0
#define DRIVE_TRIM_R 0
void drive_init(void);
void drive_set(int8_t throttle, int8_t steer);   /* 左 = t + s、右 = t - s */
void drive_set_cap(uint8_t pct);
void drive_stop(void);                        /* 立刻停，清斜坡 */
void drive_task(void);                        /* 每 10 ms 更新 PWM */

/* H6 car/fx.h */
void fx_init(void);
void fx_show(uint8_t color, uint8_t blink_hz);
void fx_beep(uint8_t times);
void fx_task(void);

/* S4 car/game.h、car/effects.h */
void    game_reset(void);
void    game_on_race_start(void);
void    game_on_zone(zone_t z);
void    game_on_item_button(void);
void    game_on_attack(uint8_t seq, uint8_t item);
void    game_task(void);
uint8_t game_lap(void);
item_t  game_item(void);
uint8_t game_attacks_sent(void);
uint8_t game_last_attack(void);
uint8_t game_fx_flags(void);
uint8_t game_new_item_event(void);
uint8_t game_cp_passed(void);
void    effects_start(uint8_t fx);
void    effects_apply(int8_t *throttle, int8_t *steer, uint8_t *pwm_cap);
uint8_t effects_flags(void);
void    effects_task(void);

/* H8 controller/input.h、led.h、beep.h */
void    input_init(void);                     /* 開機 0.5 秒中心校正 */
int8_t  input_throttle(void);
int8_t  input_steer(void);
uint8_t input_item_presses(void);
void    input_task(void);
void    led_init(void);
void    led_show(uint8_t color, uint8_t blink_hz);
void    led_task(void);
void    beep_init(void);
void    beep_start(uint8_t times);
void    beep_on_status(const car_status_t *s); /* 每次收到有效的車子狀態時呼叫 */
void    beep_task(void);

/* H9 referee/lcd.h、lights.h */
void lcd_init(void);
void lcd_clear(void);
void lcd_print_at(uint8_t row, uint8_t col, const char *s);
#define LIGHT_RED1 0x01
#define LIGHT_RED2 0x02
#define LIGHT_RED3 0x04
#define LIGHT_GREEN 0x08
void lights_init(void);
void lights_set(uint8_t mask);

/* H10 referee/audio.h —— DFPlayer：7E FF 06 CMD 00 PH PL CHK_H CHK_L EF */
void audio_init(void);                        /* 等 1 秒、音量 20 */
void audio_play(uint8_t snd);                 /* 指令 0x12 */
void audio_volume(uint8_t v);                 /* 0–30，指令 0x06 */
```

**遊戲規則實作（S4）：**

- 計圈：`game_reset()`、`game_on_race_start()` 時 `next_cp = ZONE_CP1`，`game_on_race_start()` 記 `t_lap = now`。`ZONE_CP<n>` 且等於 `next_cp` → `next_cp` 往下一個、`cp_passed` +1（手把嗶 2 聲；`game_reset()` 歸 0）；順序不對就忽略（要回頭補過）。`ZONE_FINISH` 且 CP1、CP2 都過了、`now - t_lap >= LAP_MIN_MS` → lap +1、`t_lap = now`、`next_cp` 歸回 `ZONE_CP1`；否則忽略。到 `RACE_LAPS` 後不再加。起跑位置在終點門後方。
- 陷阱：`ZONE_TRAP` → `effects_start(FXF_SPIN)`，和香蕉一樣打轉 `FX_SPIN_MS`，燈號與手把蜂鳴器照 `FXF_SPIN`。
- 拿道具：`ZONE_ITEMBOX`，以及第 1、2 圈加圈時（第 3 圈不給）。距上次拿 < `ITEM_COOLDOWN_MS` 不給；手上沒道具 → `rand() % 3 + 1`；手上有道具 → 換成另外兩種之一（item 一定改變，手把才會嗶）；種子在 `game_on_race_start()` 用 `srand(TMR0L ^ (uint16_t)millis())`。
- 用道具：加速 → `effects_start(FXF_BOOST)`；香蕉／混亂 → `attacks_sent` +1、`last_attack = item`；用完 item = NONE。
- 被攻擊：香蕉 → SPIN（throttle 0、steer +100，蓋過其他效果）1 秒；混亂 → steer 反向 3 秒；加速 → `*pwm_cap = PWM_CAP_BOOST`。
- `game.c`／`effects.c` 不呼叫任何硬體函式。

**車主程式（S3）馬達流程：** 非比賽中或 `now - last_ctrl_ms > CAR_CTRL_TIMEOUT_MS` → `drive_stop()`；否則 t、s 取自手把封包 → `effects_apply()` → cap × `VBAT_REF_MV` / `battery_mv()`（≤ 100）→ `drive_set_cap()` → `drive_set()`。編譯選項 `UART_STUB`、`FREE_DRIVE` 在 Demo 版必須是 0。

**裁判台（S6）狀態機：** IDLE →（開始鍵）COUNTDOWN（`race_id` +1、`attack_seq` 歸 0、countdown 3→2→1，每秒亮一顆紅燈＋`SND_COUNTDOWN`）→ RUNNING（綠燈＋`SND_GO`）→ 任一車 lap ≥ 3 → FINISHED（`SND_WIN`、LCD `CARx WINS!`）→（開始鍵）IDLE。LCD 每 200 ms 更新，每次寫滿 16 字覆蓋，不用 `lcd_clear()`。

## 9. 燈號規則（車燈與手把燈相同）

燈號由上往下取第一個符合的狀況。手把蜂鳴器（#35）會累加各個新事件的提示音次數，依序播放。例如打轉時又拿到道具，燈號仍為紅色快閃，蜂鳴器共響 4 聲（打轉 3 聲＋拿道具 1 聲）。重複收到相同狀態不會再響。

| 狀況 | 燈號 | 手把蜂鳴器 |
|---|---|---|
| 手把斷線 | 白 4 Hz 閃 | — |
| `FXF_SPIN` | 紅 8 Hz 閃 | 嗶 3 聲 |
| `FXF_CHAOS` | 紫 4 Hz 閃 | 嗶 3 聲 |
| `FXF_BOOST` | 綠 8 Hz 閃 | 嗶 1 聲 |
| 持有道具 | `ITEM_COLOR(item)` 恆亮 | 拿到時嗶 1 聲 |
| 依序通過檢查點（`cp_passed` 改變） | 不影響燈號 | 嗶 2 聲 |
| 倒數中 | 紅恆亮 | — |
| 比賽中無道具 | 熄滅 | — |
| 待機或結束 | 藍恆亮 | — |

## 10. 程式撰寫規則

1. 只有一個中斷函式（`common/isr.c`），內容只有：Timer0 更新 `g_ms`、RB 變化（RB4 低 → `g_nrf_irq=1`）、INT1／INT2 設旗標與時間、UART 收與送緩衝。ISR ≤ 20 µs。
2. SPI 只在主迴圈；同時只有一個 CS 為低，函式結束前拉高；`spi_init` 前先把 `PIN_NRF_CSN`、`PIN_RFID_SS` 拉高。
3. 腳位只用 `pins.h` 名稱；設定位元只在 `config_bits.c`。
4. 主迴圈每圈 ≤ 5 ms（`nrf_send()` 例外）；不用超過 1 ms 的 `__delay_ms()`（初始化例外）。
5. 每個模組提供 `xxx_init()`，需要定時做事的提供 `xxx_task()`，`xxx_task()` 必須馬上返回。
6. 型別用 `stdint.h`；時間比較用 `(uint32_t)(now - t0) >= XXX_MS`。
7. 每個節點開機印一行自我檢查，例如 `CAR1 SELFTEST RF=OK RFID=0x92 VBAT=8.1V`。
8. 測試程式放 `test/<代號>/`，用 UART 指令（9600 8N1）操作；驗證項目與通過標準照手冊各模組第 3 節。

## 11. 常見錯誤提醒

- LM2596 出廠可能輸出 12V 以上，接任何東西前先調到 5.0V。
- 電平轉換 LV 接 3.3V、HV 接 5V，接反會燒 nRF／RC522；J7 是 3.3V。
- 電池電壓一定經過 20 kΩ／10 kΩ 分壓才進 AN2。
- J6 的 TX／RX 要交叉接；USB 轉 TTL 的 5V 不要接到核心板。
- 蜂鳴器經 S8050 電晶體驅動，不直接接 PIC 腳；每支輸出腳 ≤ 15 mA。
- 18650 只用有保護板的、用專用充電器；低於 6.8V 要充電。
