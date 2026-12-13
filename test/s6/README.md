# test/s6

S6 REF 裁判台主程式 的測試方式（負責人：A）。S6 沒有獨立的測試程式：直接燒 `referee/main.c` 的終端機版，搭配另一塊板子燒 `test/link` 的假車。UART 9600 8N1，驗證項目照手冊 S6 第 3 節。

## 建置（MPLAB X + XC8，PIC18F4520）

- 檔案：`referee/main.c`、`referee/lcd.c`、`referee/lights.c`、`referee/audio.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`、`common/nrf24.c`
- Include 目錄：`common`
- C 標準：C99

| 版本 | 巨集 | UART 接 |
|---|---|---|
| 正式版 | `NODE_ID=5`、`DEBUG=0` | DFPlayer |
| 終端機版（在家驗證） | `NODE_ID=5`、`DEBUG=1`、`REF_STUB=1` | USB 轉 TTL |

其他組合會在編譯時報錯。

假車：另一塊 H1＋RF 燒 `test/link`，`NODE_ID=1`（假車 1）或 `2`（假車 2），開機後送 `m` 切到 car 模式。

## 終端機版的輸出

| 輸出 | 意思 |
|---|---|
| `REF SELFTEST RF=OK` | 開機自我檢查 |
| `LCD0 \|…\|`、`LCD1 \|…\|` | LCD 第 1、2 行（內容有變才印） |
| `LIGHT R1 R2 R3 GO` | 起跑燈，沒亮的印 `--` |
| `SND n` | 播音效 n（`SND_*`） |
| `STAT C1 tx=… ok=… C2 tx=… ok=…` | 每秒對兩台車的送出次數與成功次數 |

送 `s` 等於按開始鍵。

## 驗證步驟

| # | 裁判台 | 假車（`test/link`） | 看什麼 |
|---|---|---|---|
| 1 | 開機 | — | `REF SELFTEST RF=OK`、`LCD1 \|PRESS START     \|` |
| 2 | 送 `s` | — | `LIGHT R1 -- -- --`＋`SND 1`＋`LCD1 \|3…\|` → 每秒多亮一顆（`R1 R2`、`R1 R2 R3`，LCD 第 2 行 2、1，各＋`SND 1`）→ `LIGHT -- -- -- GO`＋`SND 2`；每步 1.00 ± 0.05 秒 |
| 3 | 比賽中 | `l1`、`l2`、`l3` | 圈數更新 ≤ 0.2 秒；`l3` 後 `CAR1 WINS!`＋`SND 4` |
| 4 | 比賽中 | `a2`，等 2 秒（約 40 次回報）；只有一台假車時再送 `z`、`c100` 假裝成車 2 | 車 2 收到的 `REF … aseq=1 aitem=2`，不是 40 |
| 5 | 結束後送 `s` 兩次 | 看 `REF` 那行 | `id` +1、`aseq=0` |
| 6 | — | 拔電 | 該車顯示 `C1 --` ≤ 0.5 秒；裁判台不當機 |
| 7 | 看 `STAT` | — | 每台 `tx` 20 ± 1 |
