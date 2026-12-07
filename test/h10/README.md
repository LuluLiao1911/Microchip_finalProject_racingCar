# test/h10

H10 使用 H1 搭配 DFPlayer Mini。J6 的 UART（9600 8N1）專供 DFPlayer；測試從 J4-6 的按鍵操作，H1 的 RA5 狀態燈回報播放指令。

## MPLAB X 設定

- 晶片 PIC18F4520、XC8、C99。Define macros 加入 `NODE_ID=5`、`DEBUG=0`，Include directories 加入 `common` 與 `referee`。
- Source Files 加入 `test/audio/main.c`、`referee/audio.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`。這個測試專案只有一份 main。

## 上電前

- 準備不超過 32 GB 的 FAT32 microSD。在卡片根目錄建立 `mp3` 資料夾，將 [四個音檔](../../assets/sound/) 複製進去。依序是 `0001.mp3` 倒數（三聲同音）、`0002.mp3` GO（兩聲上行）、`0003.mp3` 道具（三聲高音）、`0004.mp3` 勝利（四音上行）。這四段為本專案合成的音效，各短於 3 秒。
- 斷電插卡。J1-4 接 DFPlayer VCC，J1-3 與 J6-1 共地，J6-2（PIC TX）**串 1 kΩ** 接 DFPlayer RX，DFPlayer TX 接 J6-3。8 Ω 喇叭兩端分別接 SPK1、SPK2。移除 USB–TTL 的 TXD、RXD 訊號線。

## 單板驗證

1. 放開 IN1 上電，觀察 **DFPlayer 本體**指示燈是否短亮。程式等待 1 秒後設音量為 20。
2. 短按 J4-6（IN1 接 GND）再放開，每次切到下一首，四首循環。按下、放開各穩定至少 50 ms。每次發出播放指令，RA5 短亮。逐首辨認並在距離 2 m 處試聽。
3. 在 0.3 秒內完成兩次短按，聽第二首是否打斷第一首。
4. 按住 IN1 再上電或重置，等初始化完成後放開。自動模式每 5 秒輪播一首，持續 30 分鐘觀察是否當機、有雜音或漏播。放開按鍵後重置即可回手動模式。
5. 在手動模式長按 IN1 約 1.5 秒，程式呼叫 `audio_volume(0)`，RA5 改為恆亮。放開再短按，應看到 RA5 短滅、喇叭無聲。放開按鍵重置後可確認音量恢復。

RA5 表示 PIC 已發出指令；音效是否正確仍以喇叭實際播放為準。將數值、照片與驗證 2 的影片填入 [H10 驗證紀錄](../../docs/modules/H10.md)。
