/* car/rfid.c  Owner: C (H3) -- RC522 card reader driver
 * Spec: manual H3, sections 6 and 7. SPI is only called from the main loop (P4); CS is PIN_RFID_SS and is always driven high before a function returns.
 *
 * Flow of one rfid_poll() call (<= 8 ms):
 *   1. WUPA (7 bits) wakes the card, which answers with a 2-byte ATQA. With no card, the RC522 timer ends the wait after about 5 ms
 *   2. Anticollision (0x93 0x20) receives a 4-byte UID + 1-byte BCC; the BCC must equal the XOR of the first 4 bytes
 *      Several cards in the antenna field: resolved bit by bit from the collision position in CollReg (always choose 1 for the colliding bit)
 *   3. Send HLTA to put the card back to sleep so the next WUPA can wake it again (the same card can be read every time)
 *   4. Look up ZONE_CARDS -> zone; a zone type is only returned when it appears again after "not being seen for ZONE_DEBOUNCE_MS"
 *
 * Difference from the manual: the manual says REQA (0x26), this uses WUPA (0x52). Reason: a card that was read but not selected stays in READY,
 * and the next REQA sends it back to IDLE without an answer, so it is "only readable every other time"; WUPA + HLTA reads it every time.
 */
#include <xc.h>
#include "rfid.h"
#include "zones.h"
#include "../common/system.h"
#include "../common/pins.h"

/* ---- RC522 registers (MFRC522 datasheet, chapter 9) ---- */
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

/* ---- Commands and bits ---- */
#define CMD_IDLE            0x00
#define CMD_TRANSMIT        0x04
#define CMD_TRANSCEIVE      0x0C
#define CMD_SOFTRESET       0x0F

#define IRQ_TIMER           0x01    /* ComIrqReg: timer reached 0 (no answer from a card) */
#define IRQ_IDLE            0x10
#define IRQ_RX              0x20
#define IRQ_CLEAR_ALL       0x7F    /* Set1 = 0: clears the bits written as 1 */
#define FIFO_FLUSH          0x80
#define BITFRAMING_START    0x80    /* StartSend */
#define ERR_FATAL           0x13    /* ErrorReg: BufferOvfl | ParityErr | ProtocolErr */
#define ERR_COLL            0x08    /* ErrorReg: CollErr */
#define COLL_VALUES_AFTER   0x80    /* CollReg: ValuesAfterColl */
#define COLL_POS_INVALID    0x20
#define COLL_POS_MASK       0x1F
#define TX_ANTENNA_ON       0x03    /* TxControlReg: Tx1RFEn | Tx2RFEn */

/* ---- rfid_init() settings (table in manual H3, section 6) ---- */
#define INIT_TMODE          0x8D    /* TAuto: start the timer automatically after sending */
#define INIT_TPRESCALER     0x3E
#define INIT_TRELOADH       0x00
#define INIT_TRELOADL       0x0A    /* timeout of about 5 ms */
#define INIT_TXASK          0x40    /* 100% ASK */
#define INIT_MODE           0x3D    /* CRC initial value 0x6363 */
#define INIT_RFCFG          0x70    /* maximum receiver gain */
#define RESET_WAIT_MS       50

/* ---- ISO 14443A card commands ---- */
#define PICC_WUPA           0x52
#define PICC_SEL_CL1        0x93
#define PICC_NVB_FULL       0x20    /* send only SEL + NVB; the card answers with its full UID */
#define PICC_HLTA           0x50
#define HLTA_CRC_LO         0x57    /* CRC_A(0x50 0x00) = 0xCD57, low byte sent first */
#define HLTA_CRC_HI         0xCD
#define SHORT_FRAME_BITS    0x07    /* WUPA is a 7-bit short frame */
#define ATQA_LEN            2
#define UID_LEN             4
#define UID_BCC_LEN         5
#define UID_BITS            40      /* 4-byte UID + 1-byte BCC */

#define POLL_GUARD_MS       7       /* safety net: give up after this long if the RC522 does not respond (loose wire) */

static uint8_t  g_uid[UID_LEN];
static uint8_t  g_uid_fresh;            /* the most recent rfid_poll() read a card */
#define ZONE_KINDS          (ZONE_CP4 + 1)  /* largest zone_t value + 1 (protocol v2: 0-7) */

static uint8_t  g_seen_any[ZONE_KINDS];
static uint32_t g_seen_ms[ZONE_KINDS];          /* last time each zone type was read */

/* ---------------- SPI access (SPI address format: manual H3, section 6) ---------------- */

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

/* ---------------- Talking to the card ---------------- */

/* Put tx into the FIFO, send it, and wait for the card's answer or the RC522 timer timeout.
 * framing = value for BitFramingReg (RxAlign << 4 | TxLastBits).
 * Returns the number of bytes received, 0 = timeout; *err returns ErrorReg (0 = no error). */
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

    /* Wait for the RC522's own timer to finish (about 5 ms) instead of timing it here; POLL_GUARD_MS only guards against a badly connected RC522 */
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
    reg_write(REG_BITFRAMING, framing);     /* clear StartSend */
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

/* Send without receiving (cards do not answer HLTA, so there is no need to wait for the 5 ms timeout) */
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

/* Anticollision: read the UID of one card (5 bytes including BCC). Returns 1 on success. */
static uint8_t anticollision(uint8_t uid5[UID_BCC_LEN], uint32_t t_start)
{
    uint8_t tx[2 + UID_BCC_LEN], rx[UID_BCC_LEN];
    uint8_t known = 0;              /* number of UID bits known so far */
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
        tx[1] = (uint8_t)(((2 + bytes) << 4) | align);  /* NVB: number of bytes and bits already sent */
        for (i = 0; i < (uint8_t)(ntx - 2); i++) {
            tx[2 + i] = uid5[i];
        }
        n = transceive(tx, ntx, (uint8_t)((align << 4) | align), rx, (uint8_t)(UID_BCC_LEN - bytes), &err);
        if (n == 0) {
            return 0;
        }
        /* the first received byte starts at bit "align"; keep our known values in the lower bits */
        uid5[bytes] = (uint8_t)((uid5[bytes] & (uint8_t)((1u << align) - 1u)) |
                                (rx[0] & (uint8_t)(0xFFu << align)));
        for (i = 1; i < n && (uint8_t)(bytes + i) < UID_BCC_LEN; i++) {
            uid5[bytes + i] = rx[i];
        }
        if (!(err & ERR_COLL)) {
            return (uint8_t)((uid5[0] ^ uid5[1] ^ uid5[2] ^ uid5[3]) == uid5[4]);
        }
        /* two or more cards: choose 1 for the colliding bit and continue with the next bit */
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

/* Read the UID of one card; returns 1 if one was read. Used by rfid_poll() and also called directly by test/rfid (not in rfid.h). */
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
            continue;                       /* entry not filled in yet */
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

/* ---------------- Public API ---------------- */

void rfid_init(void)
{
    uint8_t z;

    PIN_RFID_SS = 1;
    reg_write(REG_COMMAND, CMD_SOFTRESET);
    __delay_ms(RESET_WAIT_MS);              /* init exception: delays longer than 1 ms are allowed here */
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
    /* Debounce is per "type": a zone only counts as just entered if it has not been read for ZONE_DEBOUNCE_MS.
     * Reading the 2 cards of one gate in a row counts once; a car parked on a card does not retrigger either. */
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
