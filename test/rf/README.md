# test/rf

H2 RF 無線板 的測試程式，對應手冊的 `test/rf`。UART 9600 8N1，驗證項目照手冊 H2 第 3 節。

## 建置（MPLAB X + XC8，PIC18F4520）

- 檔案：`test/rf/main.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`、`common/nrf24.c`
- Include 目錄：`common`
- 巨集：`NODE_ID=3`（只是讓 `system.h` 通過編譯，不影響行為）
- C 標準：C99

## 指令（輸入後按 Enter）

| 指令 | 作用 |
|---|---|
| `r` | 寫入再讀回 CONFIG、RF_CH 並比對 |
| `s` | 印 STATUS |
| `t` | 送 1 包，印結果與耗時、IRQ 是否變低 |
| `tN` | 每 20 ms 送 1 包，共 N 包 |
| `x` | 接收模式，每秒印 `RX 收到/應收到` |
| `cN` | 改到頻道 N（0–125），接收統計歸零 |

開機印 `RF SELFTEST RF=OK CH=76`。
