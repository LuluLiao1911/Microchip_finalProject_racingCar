# H8 JOY 第 1～4 項單板測試

將 H8 接到 H1 的 J4（搖桿、道具鍵）與 J5（共陰 RGB），J6 沿用 H1 已驗證的雙向 UART。道具鍵接 J4-7（IN2），按下時接地。這四項使用 H1 與 H8 即可操作。

## MPLAB X 設定

- 選 PIC18F4520、XC8、C99。手把 1 設 `NODE_ID=3`，手把 2 設 `NODE_ID=4`。使用 `DEBUG=1`（預設）。
- Source Files 加入 `test/joy/main.c`、`controller/input.c`、`controller/led.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`。本組態只編譯這一份 main。
- Include directories 加入 repo 的 `common`、`controller`。燒錄後打開 9600 8N1、無流量控制的終端機。

## 操作

1. **中心**：上電或重置時放開搖桿，等待 0.5 秒校正及 `JOY SELFTEST`。按小寫 `i` 讀一筆。X、Y 應各在 472～552，T、S 均為 0。
2. **方向**：依序向前、後、左、右推到底並保持，各按一次 `i`。前／後看 T（+100／−100），左／右看 S（−100／+100），容許誤差 ±5。X 固定讀 VRx（AN0），Y 固定讀 VRy（AN1）。目前設定為 Y 增加時前進、X 減少時右轉。兩支手把採用相同安裝方向與韌體設定。
3. **道具鍵**：按 `i` 記下起始 presses。按下並完整放開道具鍵共 10 次，包含快速連按；放開穩定 50 ms 後可辨識下一次。再按 `i`，次數應剛好增加 10（跨 255 時以模 256 計算）。
4. **燈色**：按小寫 `l`（英文字母 L），目視確認依序為綠、黃、紫、白，每色約二秒，最後熄滅。再按可重播。

指令不必按 Enter。兩支手把的實測數值與燈色記在 [H8 驗證紀錄](../../docs/modules/H8.md)。
