# test/s3

S3 CAR 賽車主程式 的測試程式（負責人：B）。用 UART 9600 8N1 操作，驗證項目照手冊 S3 第 3 節。

## Windows／VS Code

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

## Linux／macOS

在 repo 根目錄執行（需 C99 編譯器）：

```sh
sh test/s3/run-host.sh
```

## 測試範圍

測試編譯同一份 `car/main.c`、`drive.c`、`battery.c`、`fx.c`，用假時鐘及暫存器模擬 PIC，
並提供 S1、S2、RFID 與 S4 的替身。它會跑車 1、車 2 的無線收包路徑，以及 UART 替身和
`FREE_DRIVE` 組態。輸出 `PASS` 代表軟體斷言通過。

韌體與桌面測試都用 `common/pins.h` 取得腳位映射。桌面腳本的 `-Itest/s3/host`
會選入只提供模擬暫存器的 `xc.h`。MPLAB X 的 PIC18F4520 組態使用 XC8 裝置套件的 `xc.h`。
若 XC8 的 include 路徑選到桌面用標頭，該標頭會回報編譯錯誤。

- H4、H5、H6：8 筆 ADC 滾動平均、死區、左右輪混合、PWM 上限、10 ms 斜坡、換向經過 0、LED 閃燈、蜂鳴器。
- S3：待機、倒數與開跑、封包驗證、ACK 欄位、道具鍵與場次回繞去重、攻擊序號替身回繞、裁判台與手把逾時、`millis()` 溢位。

腳位電位、PWM 頻率、馬達方向、電壓補償後的行駛距離、真實無線延遲和 PIC 主迴圈時間，
需上板測量。測試中的 `LOOP_MAX=0 ms` 反映固定的模擬時鐘。

## 從 VS Code 到 MPLAB X IDE

Git 儲存庫的根目錄是開啟後可直接看到 `car/`、`common/`、`test/` 和 `README.md` 的資料夾。
在 VS Code 編輯並儲存這裡的 `car/*.c`。在 MPLAB X 透過 **Source Files → Add Existing Item**
加入同一個 Git 工作目錄裡的原始檔。兩個 IDE 因此讀取同一份程式，後續只需重建。

### 在 Simulator 驗證賽車端

1. 建立獨立的 **Standalone Project**，例如 `S3-simulator.X`。Device 選 **PIC18F4520**，
   Tool 選 **Simulator**，Compiler 選 **XC8**，使用 C99。
2. 在 **Source Files** 加入 `car/main.c`、`car/drive.c`、`car/battery.c`、`car/fx.c`、
   `common/config_bits.c` 和 `test/s3/mplab/sim_stubs.c`。測試替身會提供固定 ADC 值、
   模擬時鐘、UART 指令及所需的遊戲 API。標頭檔使用原始碼的相對路徑和 XC8 提供的 `xc.h`。
3. 在 **Project Properties → XC8 Compiler → Preprocessing and messages** 新增以下巨集。
   車 2 的測試將 `NODE_ID` 設為 `2`，其他設定相同。

   | 巨集 | 值 |
   |---|---:|
   | `NODE_ID` | 1 |
   | `S3_SIM` | 1 |
   | `UART_STUB` | 1 |
   | `FREE_DRIVE` | 0 |
   | `DEBUG` | 0 |

4. 在 `sim_stubs.c` 的 `finish()` 裡，對 `NOP();` 那一行設中斷點，執行 **Debug Project**。
   暫停後在 **Watches** 查看 `s3_sim_result`。輸入會自動送出，結果如下。

   | `s3_sim_result` | 結果 |
   |---|---|
   | `0xA5`（十進位 165） | 全部通過 |
   | `1` | 待機的 PWM、Timer2 設定或藍燈不符 |
   | `2` | 倒數的 PWM 或紅燈不符 |
   | `3` | 開跑後的 PWM 或前進方向不符 |
   | `4` | 斷線前後的 PWM 不符 |
   | `5` | 斷線後的白燈不符 |

### 小組整合

小組的正式 MPLAB X 專案使用 `car1` 或 `car2` configuration，`NODE_ID` 分別為 `1`、`2`。
正式建置選用 `common/` 的 S1／S2 實作與 `car/` 的 RFID／S4 實作，Demo 設
`UART_STUB=0`、`FREE_DRIVE=0`。這個分支的完整整合連結仍需要組員補齊這些模組。
PWM 波形、實車停車時間和真實無線延遲由接上硬體後量測。

## 上板後的 UART 替身

MPLAB X 設 `NODE_ID=1` 或 `2`、`UART_STUB=1`、`DEBUG=1`。此模式仍需要 S1 和
可連結的 RFID、S4 實作或替身。終端機使用 9600 8N1：

| 鍵 | 動作 |
|---|---|
| `0`／`1`／`2`／`3` | 切到待機／倒數／比賽／結束 |
| `w`／`s`／`a`／`d`／空白 | 前進／後退／左轉／右轉／將搖桿歸零。每 20 ms 重送 |
| `q` | 停止送手把封包。車在最後一筆有效控制封包後 300 ms 歸零 PWM |
| `i`／`n`／`b`／`c` | 增加道具鍵計數／開新場次／模擬香蕉／模擬混亂 |
| `m` | 印出以毫秒量到的最長主迴圈時間 |

`FREE_DRIVE=1` 在沒有裁判台時略過比賽狀態檢查。Demo 組態使用 `UART_STUB=0` 和
`FREE_DRIVE=0`。
