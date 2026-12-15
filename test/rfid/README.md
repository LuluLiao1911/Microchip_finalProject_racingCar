# test/rfid

H3 RFID 讀頭（`car/rfid.c`、`car/zones.c`）的測試程式（負責人：C），對應手冊的 `test/rfid`。驗證項目照手冊 H3 第 3 節。

## 硬體

自己的 H1 ＋ RF-C1（J2 接 H1，RC522 插 J7）＋ USB 轉 TTL（J6）。不用接 nRF 也能測，但 RF-C1 上的電平轉換、AMS1117 要先通過 H2 驗證 1、2。

## 建置（MPLAB X ＋ XC8，PIC18F4520）

- 檔案：`test/rfid/main.c`、`car/rfid.c`、`car/zones.c`、`common/system.c`、`common/isr.c`、`common/config_bits.c`
- Include 目錄：`common`
- 巨集：`NODE_ID` 要配合核心板，會影響 MOSI 用哪支腳，設錯會讀不到 RC522：
  - H1-C（MOSI 接 PIC 第 5 腳）：`NODE_ID=2`
  - 其他核心板（MOSI 接第 24 腳）：`NODE_ID=1`；要用 2 時另外加 `MOSI_PIN5=0`
- C 標準：C99

命令列（不開 MPLAB X 也可以；這裡是 H1-C，其他核心板把 `-DNODE_ID=2` 改成 `-DNODE_ID=1`）：

```
xc8-cc -mcpu=18F4520 -mdfp=<PIC18Fxxxx_DFP>/xc8 -std=c99 -O2 -DNODE_ID=2 -Icommon -o rfid.elf test/rfid/main.c car/rfid.c car/zones.c common/system.c common/isr.c common/config_bits.c
```

## 指令（按一個鍵就執行，不用 Enter）

| 鍵 | 作用 | 對應驗證 |
|---|---|---|
| `v` | 印 `RC522 VER=0x92 OK`（0x91、0x82 也正常，0x82 是相容晶片；0x00／0xFF = 沒接好） | 1 |
| `u` | 讀一次卡：表上的卡印 `UID=… ZONE=CP1 CARD=CP1-1`（14 張卡的編號見 `car/zones.c`）；不在表上的卡印 `UNKNOWN UID=…` 和一行可以貼進 `car/zones.c` 的程式碼 | 2、7 |
| `d` | 連讀 10 次，印 `READ n/10` | 3 |
| `c` | 開／關連續模式：每 `RFID_POLL_MS` 呼叫 `rfid_poll()`，剛進入格子時印 `ZONE FINISH t=…`（也有 `CP1`、`CP2`、`ITEMBOX`、`TRAP`） | 4、5、7 |
| `m` | 印連續模式下 `rfid_poll()` 最長執行時間（沒卡／有卡分開，單位 µs），印完歸零 | 6 |

開機訊息範例為 `RFID SELFTEST NODE=2 VER=0x82 OK`。`NODE` 依 `NODE_ID` 設定顯示。測試程式接受 `0x91`、`0x92` 和相容晶片的 `0x82`，本專案使用的兩顆讀頭實測皆為 `0x82`。
