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

- H4、H5、H6：8 筆 ADC 滾動平均、死區、左右輪混合、PWM 上限、10 ms 斜坡、換向經過 0、LED 閃燈、蜂鳴器。
- S3：先經過待機和倒數再開車、封包驗證、ACK 欄位、道具鍵去重、1000 ms 裁判台逾時、300 ms 手把逾時、`millis()` 溢位。

腳位電位、PWM 頻率、馬達方向、電壓補償後的行駛距離、真實無線延遲和 PIC 主迴圈時間，
需上板測量。測試中的 `LOOP_MAX=0 ms` 反映固定的模擬時鐘。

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
