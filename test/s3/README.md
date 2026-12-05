# 負責人 B 上板驗證

順序為 **H1 → H4 → H5 → H6 → S3**。先完成車 1，再用 `NODE_ID=2` 驗證車 2 的 H4、H5、H6 與 S3。準備電表、PICkit、USB 轉 TTL、終端機和可架高車輪的支撐物。依手冊總覽確認接頭方向。 [硬體模組手冊](../../docs/PIC_Kart_硬體模組手冊.pdf)

## MPLAB X 建置與燒錄

1. 在 Windows 的 VS Code 專案目錄同步 `b/s3-host-validation`。在 MPLAB X 建立 **Standalone Project**，裝置選 **PIC18F4520**，編譯器選 **XC8** 和 C99，使用你的 PICkit。
2. 用 **Source Files → Add Existing Item** 引用下表的原始碼。每個專案都加入真實 S1 的 `common/config_bits.c`、`common/system.c`、`common/isr.c`。選一列的入口，設定 include 目錄為 `common`。
3. 在 **Project Properties → XC8 Compiler → Preprocessing and messages** 設 `NODE_ID` 和 `DEBUG=1`，S3 再依表格設它的測試巨集。按 **Clean and Build**，成功後用 **Make and Program Device** 燒錄。
4. 目標用外接 5 V 時，PICkit 的 **Power target from tool** 設為關閉。USB 轉 TTL 接 **J6-1 GND**、**J6-2 PIC TX → 轉接器 RX**、**J6-3 PIC RX ← 轉接器 TX**，電源由該階段指定的供電端提供。終端機選正確 COM 埠、**9600 8N1**、關閉流量控制。下列操作是單鍵或連續字元，按鍵會直接送出。

| 要燒的程式 | 加在 S1 三個共用檔案之外的檔案 | 巨集 |
|---|---|---|
| H1 核心板 | `test/core/main.c` | `NODE_ID=1` |
| H4 電源 | `test/h4/main.c`、`car/battery.c`、`car/drive.c` | `NODE_ID=1` 或 `2` |
| H5 馬達 | `test/h5/main.c`、`car/drive.c` | `NODE_ID=1` 或 `2` |
| H6 燈與蜂鳴器 | `test/h6/main.c`、`car/fx.c` | `NODE_ID=1` 或 `2` |
| S3 車端實體無線試車 | `car/main.c`、`car/battery.c`、`car/drive.c`、`car/fx.c`、`common/nrf24.c` | `NODE_ID=1` 或 `2`，`S3_DRIVE_ONLY=1`，`FREE_DRIVE=1` 或 `0` |
| S3 手把封包發射測試 | `test/s3/radio_tx.c`、`common/nrf24.c` | `NODE_ID=3` 送車 1，`NODE_ID=4` 送車 2 |
| S3 裁判台封包發射測試 | `test/s3/radio_tx.c`、`common/nrf24.c` | `NODE_ID=5`，`S3_TEST_CAR=1` 或 `2` |

S3 車端的 UART 提供 `m` 診斷，所有操控指令都經實體無線板。原本設了 `UART_STUB=1` 的 XC8 組態，需要移除該巨集再建置。

## H1 核心板

燒 A 的 `test/core`。先單獨供電給 H1，J2～J5 的周邊排線先拔開。PIC 的 11、32 腳接 5 V，12、31 腳接 GND，MCLR 以 10 kΩ 上拉。腳序與量測點以手冊第 31～34 頁及 J 接頭說明為準。 [A 的核心板測試](../core/README.md)

| 項次 | 動作 | 通過標準 |
|---|---|---|
| 1 | 量兩組 PIC 電源腳對 GND。 | 兩組均在 4.75～5.25 V。 |
| 2 | 上電，觀察 RA5 狀態燈。 | 每秒閃一次。 |
| 3 | 讀多行 `CORE OK t=…`。 | 相鄰行的 `t` 差是 1000 ± 5 ms。 |
| 4 | 按 `p`，對照終端機逐支量 J2～J6 的訊號腳。送出 `p` 後先拔下轉接器 TX 至 J6-3 的線，保留轉接器 RX 及 GND。 | 列出的 27 支訊號腳全在指定位置，各輸出高電位約 1 秒。 |
| 5 | 掃描完成後接回轉接器 TX。J4-3 先接 5 V、再換到 GND，各按一次 `a`。 | `AN0` 分別 ≥ 1015、≤ 8。 |
| 6 | J4-6、J4-7、J2-8 各短碰 GND 10 次，每次鬆開再碰。 | `IN1 EDGE`、`IN2 EDGE`、`RB4 CHANGE` 各至少 10 次。 |
| 7 | 按 `e`，貼上 100 個字元，輸出比對完成後按 Esc。 | 100 個字元完整回傳。關閉終端機的本地回音以便比對。 |

記錄兩組電壓、連續 `CORE OK` 的差值、27 腳掃描結果及回音截圖。A 的 Lab 10 實驗板紀錄可用來比對輸出。

## H4 車用電源

1. 讓 LM2596 輸出端空載，先調到 **5.00 ± 0.05 V**。斷電後把輸出接到 **J1-2 5 V、J1-1 GND**。
2. 兩顆有保護板的 18650 串聯。電池至 H5 的 VM 走電池電壓，核心板用 LM2596 的 5 V。把 **20 kΩ／10 kΩ 的分壓點接 J4-5 AN2**，各模組共地。
3. 接 H1、H2、H5，輪子懸空。先保持馬達停止，量 J1 的 5 V。通過範圍為 **4.90～5.10 V**。
4. 燒 H4 測試，開機應印 `BOOT H4`。按 `b` 讀 `VBAT`，同時用電表量電池端。約 **8.4 V** 與 **7.2 V** 各量一次，兩次程式值和電表值差都應 **≤ 0.2 V**。低於 6.8 V 會有一次 `LOW BATTERY` 提示。
5. **H4 負載測試需要 H5 馬達。** 先確認馬達接法與低速方向，再在 H4 程式按 `f`。兩輪按照 H5 斜坡換向，每次達到全速後保持 1 秒，正反轉共 20 組，約 1 分鐘。電表用 MIN/MAX 量 5 V 軌。應見 `STRESS DONE cycles=20`，全程 `BOOT H4` 僅一次，5 V 的最低讀值 **≥ 4.75 V**。按 `x` 可停止。若還在確認 H5，可先完成本節的空載、靜態、電壓讀值與開關，完成 H5 基本動作後回補本項。
6. 關閉電池盒開關，驗證全車斷電及裝殼後開關可從外部操作。兩塊 H4 用同一組電池比對，5 V 讀值差 **≤ 0.05 V**，`VBAT` 差 **≤ 0.1 V**。

## H5 馬達驅動

斷電接 TB6612FNG。J3-1／2 接 GND／VCC，J3-3～7 依序接 AIN1、AIN2、BIN1、BIN2、STBY，J3-9／10 接 PWMA／PWMB，VM 接 H4 的電池輸出。先架高兩輪。開機應印 `BOOT H5`，兩輪保持停止。

| 指令 | 驗證與通過標準 |
|---|---|
| `w`、`s`、`a`、`d`、空白 | 前進、後退、原地左轉、原地右轉、停止。單輪方向反了就依手冊對調該輪的馬達兩線。首次可先輸入 `C30` 限制輸出。 |
| `1`～`9`、`0` | 依序設定 10%～90% 並前進，`0` 停止。記下左右輪各自開始轉動的最低 PWM，可用 `Cnn` 加 `w` 細調。 |
| `r` | 從 0 開始，UART 每 10 ms 印一列左右 PWM 計數。100% 為 800。起轉下限生效後觀察它向上推進，約 **250 ms** 到達 800。 |
| `z` | 命令油門 7、轉向 −7。兩輪保持不動，`p` 應讀到 0%。 |
| 全速後按 `x` | 直接呼叫 `drive_stop()`。用慢動作或 PWM 量測記錄，依手冊檢查停車 **≤ 50 ms**。PWM 歸零與輪子慣性停止可分兩欄記錄。 |
| `C50` 再按 `w`，等穩定後按 `p` | 印 `PWM L=50% R=50%`。 |

兩台車用相同電池狀態與設定，在地面直線跑 2 秒，記錄距離差 **≤ 10%**、直線偏移 **≤ 10 cm**。依實測值調整 `DRIVE_MIN_PWM` 和兩輪 trim，保留原始量測。

## H6 車燈及蜂鳴器

斷電接 J5，J5-1／2 為 GND／5 V。J5-3、4、5 經各自的 330 Ω 接共陰 RGB 的紅、綠、藍，J5-6 依手冊經 S8050 驅動 5 V 主動蜂鳴器。

| 指令 | 通過標準 |
|---|---|
| `c` | 紅、綠、黃、藍、紫、青、白依序顯示，各約 0.5 秒。 |
| `b3` | 聽到三聲，每聲 100 ms，間隔 100 ms。 |
| `k` | 紫色每秒閃 4 次，終端機仍每秒印 `H6 t=…`。 |
| `r` | 紅燈恆亮，以電表串入紅燈支路量 OUT1 電流，**≤ 15 mA**。 |
| `x` | 熄燈並關蜂鳴器。 |

## S3 實體無線

### 車端和發射端配對

1. 車 1 的 H1 接 H2、H4、H5、H6，燒 S3 車端 `NODE_ID=1 S3_DRIVE_ONLY=1 FREE_DRIVE=1`。架高車輪。開機應看見 `CAR1 SELFTEST RF=OK RFID=SKIP VBAT=…`，先比對電壓和 H4 量測。若 RF 顯示 `FAIL`，先用 A 的測試程式按 `r` 檢查讀回設定。 [H2 無線板測試](../rf/README.md)
2. 在另一塊實體 H1＋H2 燒 `radio_tx.c`、`NODE_ID=3`，終端機應見 `S3 TX NODE=3 RF=OK CH=76`。在發射端按空白開始中立送包，再按 `p`。多按幾次，`TX`、`OK` 和 `ACK` 應增加。確認有實際收到回報後才開始轉輪。
3. 在發射端依序按 `w`、`a`、`s`、`d`、空白，核對前進、左轉、後退、右轉及回到零。車 2 改用車端 `NODE_ID=2` 和發射端 `NODE_ID=4`，頻道為 100。

### 斷線、裁判台和輸出紀錄

| 驗證 | 操作與判準 |
|---|---|
| 手把失聯 | 發射端按 `w` 待車輪穩定後按 `q`。拍到發射端狀態燈熄滅及車端停車，或用示波器看 PWM。車端在最後一筆有效封包後 **300 ms** 清零 PWM，車燈隨後白色 4 Hz。按手冊量 **10 次**，每次實際停車 **≤ 0.35 秒**。整合時再以真實手把關機驗證會議 2 的 0.3 秒門檻。 |
| 待機、倒數、開跑 | 車端重燒 `FREE_DRIVE=0`，第三塊 H1＋H2 燒 `NODE_ID=5 S3_TEST_CAR=1`。手把發射端保持送包。裁判台發射端按 `0`，應藍燈且車不動。按 `1`，應紅燈且車不動。按 `2`，應開始依手把指令轉輪。按 `3`，應停止。開跑後可按裁判台的 `q`，保持手把送包，確認裁判台逾時 **1,000 ms** 後進入待機。 |
| 電壓補償 | 在相同場地、起點和組態，以約 8.4 V 與 7.2 V 各做一次。發射端按 `f` 送約 2 秒滿油門，接著送中立。用相同計時方式量兩段行駛距離，距離差 **≤ 10%**。 |
| 主迴圈時間 | 正常收包試開時，在**車端** UART 按 `m`，記下 `LOOP_MAX=… ms`。手冊在家驗證門檻為 **≤ 10 ms**，另記錄與總覽 5 ms 目標的差異。 |

完成實體鏈路後，在正式手把上驗證搖桿到車動 **≤ 100 ms** 和連開 **5 分鐘**。完整比賽先整合 H3、S4、S5、S6，車端來源再加入 `car/rfid.c`、`car/zones.c`、`car/game.c`、`car/effects.c`，使用 `S3_DRIVE_ONLY=0 FREE_DRIVE=0`。屆時逐項驗證 RFID 版本與計圈、道具／車燈、兩台車控制隔離、裁判台倒數與 GO。正式的通過紀錄填入 [S3 驗證表](../../docs/modules/S3.md)。

## 桌面回歸測試

1. 安裝 Git for Windows、VS Code 和 [MSYS2](https://www.msys2.org/)。
2. 開啟 **MSYS2 UCRT64** 終端機，執行 `pacman -S --needed mingw-w64-ucrt-x86_64-gcc`。
   若 MSYS2 請你先更新套件，照安裝說明完成更新後再執行。
3. 把 MSYS2 的 `ucrt64\bin` 加入 Windows 使用者的 `Path`。預設位置是
   `C:\msys64\ucrt64\bin`。重新開啟 VS Code，在 PowerShell 終端機確認 `gcc --version`。
4. 用 VS Code 開啟 repo 根目錄，以 `Ctrl+Shift+B` 執行 **PIC Kart: S3 host tests**。
   若從命令選擇區啟動，選 `Tasks: Run Task`，再選同名工作。

可在 VS Code 直接編輯 `car/` 下 B 負責的程式。也可在 repo 根目錄從 Windows PowerShell 執行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\test\s3\run-host.ps1
```

若 GCC 不在 `Path`，可在指令末尾附上 `-Compiler 'C:\msys64\ucrt64\bin\gcc.exe'`。
編譯產物會放在暫存目錄，測試結束後自動清除。

### Linux／macOS

在 repo 根目錄執行（需 C99 編譯器）：

```sh
sh test/s3/run-host.sh
```

桌面腳本測兩台車的正式程式路徑、一般試車和免裁判台試車。模擬暫存器及 API 只在 `test/s3/host` 的建置中使用。
