# test/h9

H9 單板驗證使用自己的 H1 和接好的 H9。LCD 接 J3，開始鍵接 J4-6 與 GND，四顆起跑燈依序接 J5-3～6。J6 接 USB–TTL 作雙向終端機，H10 留待整合時再接。

## MPLAB X 設定

- 選 PIC18F4520、XC8、C99。Define macros 加入 `NODE_ID=5`、`DEBUG=1`，Include directories 加入 `common`、`referee`。
- Source Files 加入 `test/panel/main.c`、`referee/lcd.c`、`referee/lights.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`。測試專案只選這一份 main。
- 燒錄後開啟 9600 8N1、無流量控制的終端機。開機會印出 `PANEL SELFTEST`。小寫 `g`、`t` 都是單鍵指令。

## 實板驗證

1. 上電調 LCD 對比。LCD 尚未初始化時可看到第一行方塊；已燒錄面板程式時，直接將對比調到字元清楚。
2. 第一行應為 `PIC KART v1`，第二行從 0 開始每秒加 1。連續觀察 10 分鐘，兩行都應穩定清楚。
3. 按 `g` 開始。第 1、2、3 秒依序累加三顆紅燈，第 4 秒紅燈全滅、綠燈亮並保持。再按可重測。對照實際燈色與四行 `LIGHT n dt=… ms`，記錄間隔是否均在 950～1050 ms。
4. 按開始鍵再放開，共 10 次。終端機應恰好出現 10 行 `START`，按住時只計一次。
5. 按 `t`，程式在第二行以當前內容覆寫滿 16 格。終端顯示最後一次的毫秒讀值，以及 32 次取樣的平均微秒估計。計時來源 `millis()` 的解析度為 1 ms，接近 2 ms 門檻時，可用 MPLAB Stopwatch（設 32 MHz）量一次完整呼叫確認。

將實際時間與照片填入 [H9 驗證紀錄](../../docs/modules/H9.md)。
