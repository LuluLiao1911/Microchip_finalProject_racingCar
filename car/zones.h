/* car/zones.h  Owner: C (H3). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H3, section 6 */
#ifndef CAR_ZONES_H
#define CAR_ZONES_H
#include <stdint.h>
#include "../common/protocol.h"

typedef struct { uint8_t uid[4]; uint8_t zone; } zone_card_t;   /* zone holds a zone_t value */
#define ZONE_CARD_COUNT 14      /* finish 4, CP1 4, CP2 3, item boxes 2, trap 1 (protocol v3, Issue #38) */
extern const zone_card_t ZONE_CARDS[ZONE_CARD_COUNT];   /* card UID table, filled in by C after the H11 cards are placed */

#endif
