# PIC Kart 實體道具賽車

微算機期末專題。2 台車、2 支手把、1 個裁判台，共 5 顆 PIC18F4520，用 nRF24L01+ 無線通訊，車底 RC522 讀賽道上的 RFID 卡計圈、拿道具。

| 日期 | 事項 |
|---|---|
| 11/26 | 繳交提案 |
| 會議 1–4 | 暫定 11/24、12/1、12/8、12/15（見面＝整合） |
| 12/17 | Demo |
| 12/20 | 繳交報告與影片 |

## 先讀這些

1. **[手冊 PDF](docs/PIC_Kart_硬體模組手冊.pdf)**：第 1 頁目錄可點擊。先讀「總覽」的最高守則和「閱讀與開發指南」，再讀自己負責的模組。
2. **[CLAUDE.md](CLAUDE.md)**：規則、腳位、協定、API 的濃縮版，用 Claude Code 時它會自動讀。
3. **[common/protocol.h](common/protocol.h)**：通訊協定的唯一正本。

## 分工

| 人 | 硬體 | 韌體（擁有的檔案） |
|---|---|---|
| A | H1 ×2、H2 ×2 | S1、S2（`common/*`）、S6（`referee/main.c`） |
| B | H1、H4 ×2、H5 ×2、H6 ×2 | S3（`car/main.c`、`drive.c`、`battery.c`、`fx.c`） |
| C | H1、H2 ×2、H3 ×2 | S4（`car/game.c`、`effects.c`、`rfid.c`、`zones.c`） |
| D | H1、H2、H8 ×2、H9、H10 | S5（`controller/*`）、`referee/lcd.c`、`lights.c`、`audio.c` |
| E | H7 ×2、H11 | 採購、外殼、報告、影片 |

**只改自己擁有的檔案。** 要改別人的，開 Issue 或發 PR 給擁有者。

## 資料夾

```
common/      共用：設定位元、腳位、系統、中斷、協定、nRF 驅動（A）
car/         車（B、C）
controller/  手把（D）
referee/     裁判台（A、D）
test/<代號>/  各模組測試程式
docs/        手冊 PDF；docs/modules/<代號>.md 是各模組驗證紀錄
```

## 開發流程

1. 第一次：`git clone` 這個 repo，用 MPLAB X 開啟（A 會建好 MPLAB X 專案與 car1、car2、ctrl1、ctrl2、ref 五個 configuration）。
2. 每次開工前：`git checkout main && git pull`。
3. 開自己的分支：`git checkout -b 名字/模組`，例如 `c/rfid`。
4. 寫程式、照手冊第 3 節做驗證，把結果記在 `docs/modules/<代號>.md`。
5. `git push -u origin c/rfid`，到 GitHub 開 Pull Request，標題寫通過了哪些驗證，例如「H3 驗證 1–5 通過」。
6. **會議前一晚**：A 把通過驗證的 PR 合併進 `main`。見面時大家燒同一版 `main`。

改 `common/protocol.h`、`common/pins.h`、接頭腳序或任何 `.h` 的函式簽名：用「協定變更」Issue 範本提出 → A 發 PR → 用到的人都同意 → `PROTO_VERSION` +1 → 全部節點重燒。
