# test/core

H1 CORE 核心板、S1 COMMON 共用韌體 的測試程式（負責人：A），對應手冊的 `test/core`。UART 9600 8N1，驗證項目照手冊 H1 第 3 節與 S1 第 3 節。

## 建置（MPLAB X + XC8，PIC18F4520）

- 檔案：`test/core/main.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`
- Include 目錄：`common`
- 巨集：`NODE_ID=n`，5 個 configuration 的名稱與值（5 塊板燒同一份 `test/core`，只差這個值）：

  | configuration | car1 | car2 | ctrl1 | ctrl2 | ref |
  |---|---|---|---|---|---|
  | `NODE_ID` | 1 | 2 | 3 | 4 | 5 |

- C 標準：C99
- `BENCH=1`：不跑指令，開機印一行 40 字元後反覆呼叫 `adc_read()`、`spi_xfer()`，給模擬器 Stopwatch 量時間（S1 驗證 5–7）

## 指令（按一個鍵就執行，不用 Enter）

| 鍵 | 作用 |
|---|---|
| `p` | 腳位掃描：27 支訊號腳依序輸出高電位 1 秒並印名稱 |
| `a` | 印 AN0–AN2 |
| `b` | 量 `adc_read()`、`spi_xfer()` 的平均執行時間（各呼叫 2000 次，S1 驗證 6） |
| `e` | 回音模式，Esc 離開 |
| `q` | 開關 `IN1 EDGE`、`IN2 EDGE`、`RB4 CHANGE` 訊息 |
| `k` | 開關 J5-3 的 1 ms 方波（S1 驗證 4：接到另一塊板的 J2-8，讓它的 RB4 每 1 ms 變化） |

每秒一行 `CORE OK t=… in1=… in2=… rb4=…`，狀態燈每秒閃 1 次。

## 和 CLAUDE.md 第 10 節不同的地方

`p`（每支腳停 1 秒）、`b`（連續呼叫 2000 次計時）會讓主迴圈暫時停住，超過「每圈 ≤ 5 ms」。這兩個指令本來就是量測用，不是節點正式程式。
