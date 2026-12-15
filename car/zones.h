/* car/zones.h  負責人：C（H3）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H3 第 6 節 */
#ifndef CAR_ZONES_H
#define CAR_ZONES_H
#include <stdint.h>
#include "../common/protocol.h"

typedef struct { uint8_t uid[4]; uint8_t zone; } zone_card_t;   /* zone 放 zone_t 的值 */
#define ZONE_CARD_COUNT 14      /* 終點 4、CP1 4、CP2 3、道具格 2、陷阱 1（協定 v3，Issue #38） */
extern const zone_card_t ZONE_CARDS[ZONE_CARD_COUNT];   /* 卡片 UID 表，H11 貼卡後由 C 填入 */

#endif
