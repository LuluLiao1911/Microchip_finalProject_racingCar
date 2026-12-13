/* car/rfid.c  負責人：C（H3）—— RC522 讀卡驅動
 * 規格：手冊 H3 第 6、7 節。SPI 只在主迴圈呼叫（P4），CS 用 PIN_RFID_SS，函式結束前一定拉高。
 *
 * 一次 rfid_poll() 的流程（≤ 8 ms）：
 *   1. WUPA（7 bits）喚醒卡片，卡片回 ATQA 2 bytes。沒卡時靠 RC522 的計時器約 5 ms 逾時結束
 *   2. 防碰撞（0x93 0x20）收 4 bytes UID ＋ 1 byte BCC，BCC 要等於前 4 byte 的 XOR
 *      多張卡同時在天線範圍內：依 CollReg 的碰撞位置逐位元解開（碰撞位元一律選 1）
 *   3. 送 HLTA，讓卡片回到休眠，下一次 WUPA 又能叫醒它（同一張卡可以每次都讀到）
 *   4. 查 ZONE_CARDS 表 → zone；同一種 zone 只在「已經 ZONE_DEBOUNCE_MS 沒看到」後再出現才回傳
 *
 * 和手冊不同：手冊寫 REQA（0x26），這裡用 WUPA（0x52）。原因：讀完沒選卡的卡片會停在 READY，
 * 下一次 REQA 會讓它回 IDLE 而不回應，造成「隔一次才讀得到」；WUPA ＋ HLTA 每次都讀得到。
 */
#include <xc.h>
#include "rfid.h"
#include "zones.h"
#include "../common/system.h"
#include "../common/pins.h"

/* ---- RC522 暫存器（MFRC522 datasheet 第 9 章） ---- */
#define REG_COMMAND         0x01
#define REG_COMIRQ          0x04
#define REG_ERROR           0x06
#define REG_FIFODATA        0x09
#define REG_FIFOLEVEL       0x0A
#define REG_BITFRAMING      0x0D
#define REG_COLL            0x0E
#define REG_MODE            0x11
#define REG_TXCONTROL       0x14
#define REG_TXASK           0x15
#define REG_RFCFG           0x26
#define REG_TMODE           0x2A
#define REG_TPRESCALER      0x2B
#define REG_TRELOADH        0x2C
#define REG_TRELOADL        0x2D
#define REG_VERSION         0x37

/* ---- 指令與位元 ---- */
#define CMD_IDLE            0x00
#define CMD_TRANSMIT        0x04
#define CMD_TRANSCEIVE      0x0C
#define CMD_SOFTRESET       0x0F

#define IRQ_TIMER           0x01    /* ComIrqReg：計時器到 0（卡片沒回應） */
#define IRQ_IDLE            0x10
#define IRQ_RX              0x20
#define IRQ_CLEAR_ALL       0x7F    /* Set1 = 0：把寫 1 的位元清掉 */
#define FIFO_FLUSH          0x80
#define BITFRAMING_START    0x80    /* StartSend */
#define ERR_FATAL           0x13    /* ErrorReg：BufferOvfl | ParityErr | ProtocolErr */
#define ERR_COLL            0x08    /* ErrorReg：CollErr */
#define COLL_VALUES_AFTER   0x80    /* CollReg：ValuesAfterColl */
#define COLL_POS_INVALID    0x20
#define COLL_POS_MASK       0x1F
#define TX_ANTENNA_ON       0x03    /* TxControlReg：Tx1RFEn | Tx2RFEn */

/* ---- rfid_init() 設定值（手冊 H3 第 6 節的表） ---- */
#define INIT_TMODE          0x8D    /* TAuto：送完自動開始計時 */
#define INIT_TPRESCALER     0x3E
#define INIT_TRELOADH       0x00
#define INIT_TRELOADL       0x0A    /* 約 5 ms 逾時 */
#define INIT_TXASK          0x40    /* 100% ASK */
#define INIT_MODE           0x3D    /* CRC 初值 0x6363 */
#define INIT_RFCFG          0x70    /* 最大接收增益 */
#define RESET_WAIT_MS       50

/* ---- ISO 14443A 卡片指令 ---- */
#define PICC_WUPA           0x52
#define PICC_SEL_CL1        0x93
#define PICC_NVB_FULL       0x20    /* 只送 SEL ＋ NVB，要卡片回完整 UID */
#define PICC_HLTA           0x50
#define HLTA_CRC_LO         0x57    /* CRC_A(0x50 0x00) = 0xCD57，低位元組先送 */
#define HLTA_CRC_HI         0xCD
#define SHORT_FRAME_BITS    0x07    /* WUPA 是 7 bits 的短框 */
#define ATQA_LEN            2
#define UID_LEN             4
#define UID_BCC_LEN         5
#define UID_BITS            40      /* 4 bytes UID ＋ 1 byte BCC */

#define POLL_GUARD_MS       7       /* 保險：RC522 沒回應（線鬆了）時最多等這麼久就放棄 */

static uint8_t  g_uid[UID_LEN];
static uint8_t  g_uid_fresh;            /* 最近一次 rfid_poll() 有讀到卡 */
#define ZONE_KINDS          (ZONE_CP4 + 1)  /* zone_t 最大值 + 1（協定 v2：0–7） */

static uint8_t  g_seen_any[ZONE_KINDS];
static uint32_t g_seen_ms[ZONE_KINDS];          /* 每種 zone 最後一次被讀到的時間 */

/* ---------------- SPI 存取（SPI 地址格式：手冊 H3 第 6 節） ---------------- */

static void reg_write(uint8_t reg, uint8_t v)
{
    PIN_RFID_SS = 0;
    spi_xfer((uint8_t)((reg << 1) & 0x7E));
    spi_xfer(v);
    PIN_RFID_SS = 1;
}

static uint8_t reg_read(uint8_t reg)
{
    uint8_t v;

    PIN_RFID_SS = 0;
    spi_xfer((uint8_t)(((reg << 1) & 0x7E) | 0x80));
    v = spi_xfer(0);
    PIN_RFID_SS = 1;
    return v;
}

/* ---------------- 和卡片交談 ---------------- */

/* 把 tx 放進 FIFO 送出，等卡片回應或 RC522 計時器逾時。
 * framing = BitFramingReg 的值（RxAlign << 4 | TxLastBits）。
 * 回傳收到的 byte 數，0 = 逾時；*err 回傳 ErrorReg（0 = 沒錯）。 */
static uint8_t transceive(const uint8_t *tx, uint8_t ntx, uint8_t framing,
                          uint8_t *rx, uint8_t rxmax, uint8_t *err)
{
    uint32_t t0 = millis();
    uint8_t irq, n, i;

    reg_write(REG_COMMAND, CMD_IDLE);
    reg_write(REG_COMIRQ, IRQ_CLEAR_ALL);
    reg_write(REG_FIFOLEVEL, FIFO_FLUSH);
    for (i = 0; i < ntx; i++) {
        reg_write(REG_FIFODATA, tx[i]);
    }
    reg_write(REG_BITFRAMING, framing);
    reg_write(REG_COMMAND, CMD_TRANSCEIVE);
    reg_write(REG_BITFRAMING, (uint8_t)(framing | BITFRAMING_START));

    /* 等 RC522 自己的計時器結束（約 5 ms），不是自己計時；POLL_GUARD_MS 只防 RC522 沒接好 */
    for (;;) {
        irq = reg_read(REG_COMIRQ);
        if (irq & (IRQ_RX | IRQ_IDLE)) {
            break;
        }
        if ((irq & IRQ_TIMER) || (uint32_t)(millis() - t0) >= POLL_GUARD_MS) {
            reg_write(REG_BITFRAMING, framing);
            reg_write(REG_COMMAND, CMD_IDLE);
            *err = 0;
            return 0;
        }
    }
    reg_write(REG_BITFRAMING, framing);     /* 清 StartSend */
    reg_write(REG_COMMAND, CMD_IDLE);

    *err = reg_read(REG_ERROR);
    if (*err & ERR_FATAL) {
        return 0;
    }
    n = reg_read(REG_FIFOLEVEL);
    if (n > rxmax) {
        n = rxmax;
    }
    for (i = 0; i < n; i++) {
        rx[i] = reg_read(REG_FIFODATA);
    }
    return n;
}

/* 只送不收（HLTA 卡片不會回應，不用等 5 ms 逾時） */
static void transmit(const uint8_t *tx, uint8_t ntx)
{
    uint32_t t0 = millis();
    uint8_t i;

    reg_write(REG_COMMAND, CMD_IDLE);
    reg_write(REG_COMIRQ, IRQ_CLEAR_ALL);
    reg_write(REG_FIFOLEVEL, FIFO_FLUSH);
    for (i = 0; i < ntx; i++) {
        reg_write(REG_FIFODATA, tx[i]);
    }
    reg_write(REG_BITFRAMING, 0);
    reg_write(REG_COMMAND, CMD_TRANSMIT);
    while (!(reg_read(REG_COMIRQ) & IRQ_IDLE)) {
        if ((uint32_t)(millis() - t0) >= POLL_GUARD_MS) {
            break;
        }
    }
    reg_write(REG_COMMAND, CMD_IDLE);
}

/* 防碰撞：讀出一張卡的 UID（5 bytes 含 BCC）。成功回傳 1。 */
static uint8_t anticollision(uint8_t uid5[UID_BCC_LEN], uint32_t t_start)
{
    uint8_t tx[2 + UID_BCC_LEN], rx[UID_BCC_LEN];
    uint8_t known = 0;              /* 已經確定的 UID 位元數 */
    uint8_t i, n, err, coll, bytes, align, ntx;

    for (i = 0; i < UID_BCC_LEN; i++) {
        uid5[i] = 0;
    }
    reg_write(REG_COLL, (uint8_t)(reg_read(REG_COLL) & (uint8_t)~COLL_VALUES_AFTER));

    while ((uint32_t)(millis() - t_start) < POLL_GUARD_MS) {
        bytes = known / 8;
        align = known % 8;
        ntx = (uint8_t)(2 + bytes + (align ? 1 : 0));
        tx[0] = PICC_SEL_CL1;
        tx[1] = (uint8_t)(((2 + bytes) << 4) | align);  /* NVB：已送的 byte 數與位元數 */
        for (i = 0; i < (uint8_t)(ntx - 2); i++) {
            tx[2 + i] = uid5[i];
        }
        n = transceive(tx, ntx, (uint8_t)((align << 4) | align), rx, (uint8_t)(UID_BCC_LEN - bytes), &err);
        if (n == 0) {
            return 0;
        }
        /* 收到的第一個 byte 從 align 位元開始，低位元保留自己已知的值 */
        uid5[bytes] = (uint8_t)((uid5[bytes] & (uint8_t)((1u << align) - 1u)) |
                                (rx[0] & (uint8_t)(0xFFu << align)));
        for (i = 1; i < n && (uint8_t)(bytes + i) < UID_BCC_LEN; i++) {
            uid5[bytes + i] = rx[i];
        }
        if (!(err & ERR_COLL)) {
            return (uint8_t)((uid5[0] ^ uid5[1] ^ uid5[2] ^ uid5[3]) == uid5[4]);
        }
        /* 有兩張以上的卡：碰撞位元選 1，往下一位元繼續 */
        coll = reg_read(REG_COLL);
        if (coll & COLL_POS_INVALID) {
            return 0;
        }
        coll &= COLL_POS_MASK;
        if (coll == 0) {
            coll = 32;
        }
        if (coll <= known || coll > UID_BITS) {
            return 0;
        }
        known = coll;
        uid5[(coll - 1) / 8] |= (uint8_t)(1u << ((coll - 1) % 8));
    }
    return 0;
}

/* 讀一張卡的 UID，有讀到回傳 1。給 rfid_poll() 用，test/rfid 也直接呼叫（不在 rfid.h 裡）。 */
uint8_t rfid_read_raw(uint8_t uid[UID_LEN])
{
    static const uint8_t wupa[1] = { PICC_WUPA };
    static const uint8_t hlta[4] = { PICC_HLTA, 0x00, HLTA_CRC_LO, HLTA_CRC_HI };
    uint32_t t_start = millis();
    uint8_t atqa[ATQA_LEN], uid5[UID_BCC_LEN], err, i;

    if (transceive(wupa, 1, SHORT_FRAME_BITS, atqa, ATQA_LEN, &err) != ATQA_LEN) {
        return 0;
    }
    if (!anticollision(uid5, t_start)) {
        return 0;
    }
    transmit(hlta, sizeof hlta);
    for (i = 0; i < UID_LEN; i++) {
        uid[i] = uid5[i];
    }
    return 1;
}

static zone_t lookup_zone(const uint8_t uid[UID_LEN])
{
    uint8_t i, j;

    for (i = 0; i < ZONE_CARD_COUNT; i++) {
        if ((ZONE_CARDS[i].uid[0] | ZONE_CARDS[i].uid[1] | ZONE_CARDS[i].uid[2] | ZONE_CARDS[i].uid[3]) == 0) {
            continue;                       /* 還沒填的格子 */
        }
        for (j = 0; j < UID_LEN; j++) {
            if (ZONE_CARDS[i].uid[j] != uid[j]) {
                break;
            }
        }
        if (j == UID_LEN) {
            return (zone_t)ZONE_CARDS[i].zone;
        }
    }
    return ZONE_NONE;
}

/* ---------------- 公開 API ---------------- */

void rfid_init(void)
{
    uint8_t z;

    PIN_RFID_SS = 1;
    reg_write(REG_COMMAND, CMD_SOFTRESET);
    __delay_ms(RESET_WAIT_MS);              /* 初始化例外：可以用超過 1 ms 的 delay */
    reg_write(REG_TMODE, INIT_TMODE);
    reg_write(REG_TPRESCALER, INIT_TPRESCALER);
    reg_write(REG_TRELOADH, INIT_TRELOADH);
    reg_write(REG_TRELOADL, INIT_TRELOADL);
    reg_write(REG_TXASK, INIT_TXASK);
    reg_write(REG_MODE, INIT_MODE);
    reg_write(REG_RFCFG, INIT_RFCFG);
    reg_write(REG_TXCONTROL, (uint8_t)(reg_read(REG_TXCONTROL) | TX_ANTENNA_ON));

    for (z = 0; z < ZONE_KINDS; z++) {
        g_seen_any[z] = 0;
    }
    g_uid_fresh = 0;
}

uint8_t rfid_version(void)
{
    return reg_read(REG_VERSION);
}

zone_t rfid_poll(void)
{
    uint32_t now;
    zone_t z;
    uint8_t entered;

    g_uid_fresh = rfid_read_raw(g_uid);
    if (!g_uid_fresh) {
        return ZONE_NONE;
    }
    z = lookup_zone(g_uid);
    if (z == ZONE_NONE || z >= ZONE_KINDS) {
        return ZONE_NONE;
    }
    /* 防彈跳依「類型」：這種 zone 已經 ZONE_DEBOUNCE_MS 沒被讀到，才算剛進入。
     * 同一個門的 2 張卡連續讀到也只算一次；車停在卡上也不會重複觸發。 */
    now = millis();
    entered = (uint8_t)(!g_seen_any[z] || (uint32_t)(now - g_seen_ms[z]) >= ZONE_DEBOUNCE_MS);
    g_seen_any[z] = 1;
    g_seen_ms[z] = now;
    return entered ? z : ZONE_NONE;
}

uint8_t rfid_last_uid(uint8_t uid[4])
{
    uint8_t i;

    for (i = 0; i < UID_LEN; i++) {
        uid[i] = g_uid[i];
    }
    return g_uid_fresh;
}
