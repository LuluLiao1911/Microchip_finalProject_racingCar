# test/game

S4 遊戲邏輯（`car/game.c`、`car/effects.c`）的測試程式（負責人：C），對應手冊的 `test/game`。驗證項目照手冊 S4 第 3 節。不需要車，只要 H1 ＋ USB 轉 TTL。

## 建置（MPLAB X ＋ XC8，PIC18F4520）

- 檔案：`test/game/main.c`、`car/game.c`、`car/effects.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`
- Include 目錄：`common`
- 巨集：`NODE_ID=2`
- C 標準：C99

## 指令（按一個鍵就執行，大小寫都可以）

| 鍵 | 模擬 | 印出 |
|---|---|---|
| `G` | 開跑（`game_on_race_start()`） | `RACE START t=…` |
| `1`、`2` | 過檢查點 CP1、CP2（`ZONE_CP1`、`ZONE_CP2`） | 狀態；順序對時 `NEXT=` 往下一個，順序不對不變 |
| `F` | 過終點（`ZONE_FINISH`） | `NEXT=… LAP=… ITEM=… ATTACKS_SENT=… LAST=… FX=..`，滿 3 圈加 ` FINISHED`；CP1、CP2 沒依序過完（`NEXT` 不是 `FINISH`）或單圈不到 5 秒不加圈。第 1、2 圈加圈時先印 `LAP ITEM=…（was …）`：手上沒道具就隨機給，手上有道具就換成另外兩種之一；距上次拿道具不到 2 秒不給 |
| `X` | 踩陷阱（`ZONE_TRAP`） | `FX SPIN ON`，約 1 秒後 `FX SPIN OFF` |
| `I` | 道具格（`ZONE_ITEMBOX`） | `ITEM=BANANA`，沒拿到印 `ITEM=… (no new item)`；手上有道具會換成另外兩種之一（Issue #38），距上次拿不到 2 秒不給 |
| `U` | 道具鍵 | 加速會先印 `FX BOOST ON`，再印狀態 |
| `B`、`C` | 被香蕉／混亂打中（`attack_seq` +1，255 之後回到 1） | `ATTACK seq=…`，接著 `FX SPIN ON`／`FX CHAOS ON` |
| `S` | 同一個 `seq` 再送 5 次 | `RESEND seq=… x5: no new effect` |
| `R` | 新的一場（`game_reset()`） | `RESET` ＋ 狀態 |
| `T` | 「拿道具 → 用掉 → 等 2 秒」300 次（約 10 分鐘，`R` 可中止） | 每 50 次印進度，最後 `STATS BOOST=… BANANA=… CHAOS=…` |
| `P` | 印目前狀態 | |

效果開始和結束時印 `FX xxx ON t=…`／`FX xxx OFF t=… (… ms)`，並印 `effects_apply()` 對測試輸入（t=50、s=40、cap=60）的改變，例如加速期間 `t 50->75 cap 60->90`、打轉 `t 50->0 s 40->100`、混亂 `s 40->-40`。

狀態最前面的 `NEXT=CP1`、`CP2` 是下一個該過的檢查點，都過了印 `NEXT=FINISH`（協定 v3，Issue #38）。一圈的正確按法：`1` `2` `F`（`G` 之後至少 5 秒）。`CPS=` 是這場依序通過檢查點的累計次數（協定 v4），每次加 1 時手把會嗶 2 聲；順序不對時不變，`R` 歸 0。
