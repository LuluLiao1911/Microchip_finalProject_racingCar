/* car/game.h  負責人：C（S4）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 S4 第 6 節 */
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
uint8_t game_cp_passed(void);          /* 協定 v4：這場累計依序通過的檢查點次數 */

#endif
