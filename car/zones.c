/* car/zones.c  負責人：C（H3）—— 卡片 UID 表，H11 賽道貼卡後填入 */
#include "zones.h"

const zone_card_t ZONE_CARDS[ZONE_CARD_COUNT] = {
    { {0x00, 0x00, 0x00, 0x00}, ZONE_NONE },   /* TODO：例 { {0xA1,0xB2,0xC3,0xD4}, ZONE_FINISH } */
};
