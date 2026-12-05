# test/link

S2 LINK 無線協定與驅動 的雙板測試與假車（負責人：A），對應手冊的 `test/link`。UART 9600 8N1，驗證項目照手冊 S2 第 3 節。

## 建置（MPLAB X + XC8，PIC18F4520）

- 檔案：`test/link/main.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`、`common/nrf24.c`
- Include 目錄：`common`
- 巨集：`NODE_ID=n`，角色由它決定
- C 標準：C99

| `NODE_ID` | 角色 | 頻道 |
|---|---|---|
| 1、2 | 車（PRX，echo 或假車） | `RF_CH_CAR1`、`RF_CH_CAR2` |
| 3、4 | 手把（PTX，送 `ctrl_pkt_t`，20 ms 一包） | 同上 |
| 5 | 裁判台（PTX，送 `ref_cmd_t`，50 ms 一包） | `RF_CH_CAR1` |

## 指令（輸入後按 Enter）

PTX（`NODE_ID` 3、4、5）：

| 指令 | 作用 |
|---|---|
| `g`、`gN` | 開始送，共 N 包（`g` = 3000 包）；每秒印統計，結束印 `DONE …` |
| `v` | 開關每筆 ACK 顯示（`送出的 seq:ACK 帶回的 seq`） |
| `q` | 停止並印統計 |
| `cN` | 改頻道 |

統計欄位：`ok` 送出成功率、`maxrt` 重送失敗次數、`ack` 帶回 ACK payload 的比例、`badack` 上一包成功但 ACK 的 seq 不符的次數、`tmax` `nrf_send()` 最長時間（ms）。收發狀態改變時印 `LINK UP`、`LINK DOWN`（連續 3 次失敗）。

PRX（`NODE_ID` 1、2）：

| 指令 | 作用 |
|---|---|
| `m` | 切換 ACK 內容：echo（回傳收到的 seq，S2 驗證 3）／car（假車） |
| `lN` `iN` `fN` `sN` | 假車的圈數、道具、`fx_flags`、`race_state` |
| `a`、`aN` | `attacks_sent` +1（N = 2 香蕉、3 混亂，預設香蕉） |
| `z` | 假車狀態與統計歸零 |
| `p` | 印假車狀態 |
| `cN` | 改頻道 |

每秒印 `RX1 收到/應收到 RX2 收到`。假車收到 `race_id` 改變時，圈數、道具、攻擊次數歸零。
