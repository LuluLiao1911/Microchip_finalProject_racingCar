/* car/zones.c  負責人：C（H3）—— 卡片 UID 表（協定 v3，Issue #38）
 * 順序：終點 F-1…F-4，檢查點 CP1-1…CP1-4、CP2-1…CP2-3，道具格 I-A、I-B，陷阱 T-1。
 * 終點與 CP1 各貼 4 張、CP2 貼 3 張；同一個門的卡是同一種 zone，rfid.c 依類型防彈跳只回傳一次。
 * 協定 v2 的 CP3、CP4 不用了：原 CP3-1、CP3-2 改到 CP1，原 CP4-1、CP4-2 改到終點，備品卡改到 CP2。
 * 括號裡是卡片背面原本寫的編號。
 * 填法：燒 test/rfid，把卡片放在讀頭上按 u，終端機會印出可以直接貼上的一行，例如
 *   { {0x4A, 0x3F, 0x1C, 0x02}, ZONE_FINISH },
 * 還沒填的 UID 是 00 00 00 00（真的卡片不會是這個值），查表時不會被誤認。
 */
#include "zones.h"

const zone_card_t ZONE_CARDS[ZONE_CARD_COUNT] = {
    { {0xAB, 0xDE, 0xF0, 0x06}, ZONE_FINISH  },   /* F-1 */
    { {0x07, 0x30, 0xE6, 0x77}, ZONE_FINISH  },   /* F-2 */
    { {0xC7, 0x64, 0x7F, 0x77}, ZONE_FINISH  },   /* F-3（原 CP4-1） */
    { {0x27, 0xD0, 0x84, 0x77}, ZONE_FINISH  },   /* F-4（原 CP4-2） */
    { {0x27, 0x62, 0x6A, 0x77}, ZONE_CP1     },   /* CP1-1 */
    { {0xF7, 0xF3, 0xEE, 0x77}, ZONE_CP1     },   /* CP1-2 */
    { {0x97, 0x04, 0x23, 0x77}, ZONE_CP1     },   /* CP1-3（原 CP3-1） */
    { {0x7E, 0xC2, 0x03, 0x07}, ZONE_CP1     },   /* CP1-4（原 CP3-2） */
    { {0xB7, 0x92, 0x69, 0x77}, ZONE_CP2     },   /* CP2-1 */
    { {0xF7, 0xBD, 0x4A, 0x77}, ZONE_CP2     },   /* CP2-2 */
    { {0x6A, 0x3E, 0x03, 0x07}, ZONE_CP2     },   /* CP2-3（原備品） */
    { {0xA0, 0x70, 0xEF, 0x5C}, ZONE_ITEMBOX },   /* I-A */
    { {0x97, 0x77, 0x0C, 0x78}, ZONE_ITEMBOX },   /* I-B */
    { {0xC7, 0xA1, 0x25, 0x77}, ZONE_TRAP    },   /* T-1 */
};
