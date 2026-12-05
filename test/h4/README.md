# H4 車用電源驗證

上板入口為 `test/h4/main.c`，連結 A 的正式 S1、`car/battery.c` 與 `car/drive.c`。在
9600 8N1 終端機按 `b` 讀電池電壓、`f` 跑正反轉負載測試、`x` 停止。

[接線、建置與通過標準](../s3/README.md#h4-車用電源)
