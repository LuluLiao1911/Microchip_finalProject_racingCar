# test/h6

H6 FX 車燈蜂鳴器板由 B 負責。測試入口為 [test/fx/main.c](../fx/main.c)，實測結果填入 [H6.md](../../docs/modules/H6.md)。

## MPLAB X 設定

1. 選 PIC18F4520、XC8、C99。車 1 定義 `NODE_ID=1`，車 2 定義 `NODE_ID=2`，兩者都用 `DEBUG=1`。
2. Include directories 加入 `common`、`car`。Source Files 選 `test/fx/main.c`、`car/fx.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`，專案只啟用這一個 main。
3. 斷電將 H6 接至 H1 的 J5。J5-1 接共地，J5-2 供應 5 V；J5-3～5 分別經 330 Ω 接共陰 RGB 的紅、綠、藍腳。J5-6 經 1 kΩ 接 S8050 基極，射極接地，集極接 5 V 主動式蜂鳴器負極，蜂鳴器正極接 5 V。
4. 燒錄後開啟終端機（9600 8N1）。開機應顯示 `FX SELFTEST NODE=1` 或 `NODE=2`，接著每秒印一行 `FX t=...`（毫秒）。

## 實板操作

| 驗證 | 終端機輸入 | 觀察或量測 |
|---|---|---|
| #1 | `c` | 紅、綠、黃、藍、紫、青、白依序各亮 0.5 秒，最後熄滅。 |
| #2 | `b3` | 終端機回覆 `BEEP 3` 表示已收到指令。實板須聽到三聲清楚的嗶聲，每聲 100 ms、間隔 100 ms。 |
| #3 | `k` | 確認紫燈每秒閃 4 次，同時終端機每秒繼續印時間。 |
| #4 | `r` | 紅燈恆亮，量 OUT1 電流，記錄 mA 值，須 ≤15 mA。 |

量 #4 時先斷電，將電表切到直流電流檔並使用對應插孔，拆開 J5-3 到紅色限流電阻的連線，把電表串接在中間，保留 330 Ω。重新供電後送 `r` 讀值。電流檔不可跨接 OUT1 與 GND。
