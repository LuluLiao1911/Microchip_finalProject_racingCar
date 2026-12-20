/* car/game.h  Owner: C (S4). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual S4, section 6 */
#ifndef CAR_GAME_H
#define CAR_GAME_H
#include <stdint.h>
#include "../common/protocol.h"

void    game_reset(void);
void    game_on_race_start(void);
void    game_on_zone(zone_t z);
void    game_on_item_button(void);
void    game_on_attack(uint8_t seq, uint8_t item);
void    game_task(void);
uint8_t game_lap(void);
item_t  game_item(void);
uint8_t game_attacks_sent(void);
uint8_t game_last_attack(void);
uint8_t game_fx_flags(void);
uint8_t game_new_item_event(void);
uint8_t game_cp_passed(void);          /* protocol v4: number of checkpoints passed in order so far in this race */

#endif
