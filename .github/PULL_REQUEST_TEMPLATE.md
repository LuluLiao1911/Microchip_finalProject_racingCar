## 模組

<!-- 例：H3 RFID 讀頭 -->

## 通過的驗證（手冊第 3 節）

- [ ] 驗證 1：
- [ ] 驗證 2：

驗證紀錄已更新在 `docs/modules/<代號>.md`：☐

## 自我檢查

- [ ] 只改了自己擁有的檔案（要改別人的已另開 Issue）
- [ ] 沒有改 `common/protocol.h`、`common/pins.h` 或任何 `.h` 的函式簽名（有的話請改用「協定變更」流程）
- [ ] 沒有魔術數字：常數都來自 `protocol.h`、腳位都來自 `pins.h`
- [ ] 中斷裡只設旗標；SPI 只在主迴圈
- [ ] 每個 configuration 都能編譯（car1、car2、ctrl1、ctrl2、ref）
