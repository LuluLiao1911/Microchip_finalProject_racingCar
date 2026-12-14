# test/s5

## MPLAB X 實板設定

- PIC18F4520、XC8、C99，Include directories 加入 `common` 和 `controller`。
- Source Files 加入 `controller/main.c`、`controller/input.c`、`controller/led.c`、`controller/beep.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`、`common/nrf24.c`。
- 手把 1 設 `NODE_ID=3`，手把 2 設 `NODE_ID=4`，UART 統計使用預設的 `DEBUG=1`。自動傳送，終端機設為 9600 8N1。

## 單機與雙板操作

1. 接 H1＋RF-D1＋JOY-1，開機時放開搖桿。手把 1 應印 `CTRL1 SELFTEST RF=OK CH=76`；手把 2 應為 `CTRL2 SELFTEST RF=OK CH=100`。RF 表示本機讀回暫存器成功。
2. 車端關閉時，觀察白燈 4 Hz 與每秒一行的 `TX/s`、`ACK`、`VALID`。三欄分別是本秒傳送次數、無線傳送獲 ACK 的次數、收到正確車況封包的次數。單機預期 49～51、0、0。
3. 推動搖桿並保持到出現下一行 `TX`，比對 T、S 與 H8 的實測值；按一下道具鍵，下一筆 presses 應增加 1。每秒顯示一筆實際發送的封包供觀察。
4. 雙板測試使用 [A 的假車程式](../link/README.md)。另一塊板燒 `test/link`，手把 1 配 `NODE_ID=1`、手把 2 配 `NODE_ID=2`。在假車終端機確認已切入 car 模式（`m` 切換）。依序送 `s2`、`i2`、`l1`，各按 Enter。比對手把的 `STATUS` 取樣行，應可看到 `type=11 item=2 fx=00 lap=1 state=2` 及黃燈。後續用 `f2` 驗證打轉紅閃，以 `f0` 清除效果。
5. 實車整合時，留存 60 個連續完整統計窗，以「ACK 合計 ÷ TX/s 合計 × 100%」計成功率；另存延遲影片並記錄斷線與恢復時間。逐項結果填入 [S5 驗證紀錄](../../docs/modules/S5.md)。
