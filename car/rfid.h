/* car/rfid.h  負責人：C（H3）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H3 第 6 節 */
#ifndef CAR_RFID_H
#define CAR_RFID_H
#include <stdint.h>
#include "../common/protocol.h"

void    rfid_init(void);
uint8_t rfid_version(void);              /* 0x91 或 0x92 為正常；0x82 為相容晶片，也可用 */
zone_t  rfid_poll(void);                 /* 每 RFID_POLL_MS 呼叫；只在剛進入格子時回傳，≤ 8 ms */
uint8_t rfid_last_uid(uint8_t uid[4]);

#endif
