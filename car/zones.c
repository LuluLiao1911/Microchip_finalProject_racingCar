/* car/zones.c  Owner: C (H3) -- card UID table (protocol v3, Issue #38)
 * Order: finish F-1..F-4, checkpoints CP1-1..CP1-4 and CP2-1..CP2-3, item boxes I-A and I-B, trap T-1.
 * Finish and CP1 have 4 cards each, CP2 has 3; cards of one gate share the same zone type, and the per-type debounce in rfid.c returns it only once.
 * CP3 and CP4 from protocol v2 are no longer used: old CP3-1 and CP3-2 moved to CP1, old CP4-1 and CP4-2 moved to the finish, and the spare card moved to CP2.
 * The label originally written on the back of the card is given in parentheses.
 * How to fill in: flash test/rfid, put the card on the reader and press u; the terminal prints a line that can be pasted directly, for example
 *   { {0x4A, 0x3F, 0x1C, 0x02}, ZONE_FINISH },
 * Unfilled UIDs are 00 00 00 00 (a real card never has this value), so the lookup does not mistake them for a card.
 */
#include "zones.h"

const zone_card_t ZONE_CARDS[ZONE_CARD_COUNT] = {
    { {0xAB, 0xDE, 0xF0, 0x06}, ZONE_FINISH  },   /* F-1 */
    { {0x07, 0x30, 0xE6, 0x77}, ZONE_FINISH  },   /* F-2 */
    { {0xC7, 0x64, 0x7F, 0x77}, ZONE_FINISH  },   /* F-3 (was CP4-1) */
    { {0x27, 0xD0, 0x84, 0x77}, ZONE_FINISH  },   /* F-4 (was CP4-2) */
    { {0x27, 0x62, 0x6A, 0x77}, ZONE_CP1     },   /* CP1-1 */
    { {0xF7, 0xF3, 0xEE, 0x77}, ZONE_CP1     },   /* CP1-2 */
    { {0x97, 0x04, 0x23, 0x77}, ZONE_CP1     },   /* CP1-3 (was CP3-1) */
    { {0x7E, 0xC2, 0x03, 0x07}, ZONE_CP1     },   /* CP1-4 (was CP3-2) */
    { {0xB7, 0x92, 0x69, 0x77}, ZONE_CP2     },   /* CP2-1 */
    { {0xF7, 0xBD, 0x4A, 0x77}, ZONE_CP2     },   /* CP2-2 */
    { {0x6A, 0x3E, 0x03, 0x07}, ZONE_CP2     },   /* CP2-3 (was the spare) */
    { {0xA0, 0x70, 0xEF, 0x5C}, ZONE_ITEMBOX },   /* I-A */
    { {0x97, 0x77, 0x0C, 0x78}, ZONE_ITEMBOX },   /* I-B */
    { {0xC7, 0xA1, 0x25, 0x77}, ZONE_TRAP    },   /* T-1 */
};
