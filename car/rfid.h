/* car/rfid.h  Owner: C (H3). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H3, section 6 */
#ifndef CAR_RFID_H
#define CAR_RFID_H
#include <stdint.h>
#include "../common/protocol.h"

void    rfid_init(void);
uint8_t rfid_version(void);              /* 0x91 or 0x92 is normal; 0x82 is a compatible chip and also works */
zone_t  rfid_poll(void);                 /* call every RFID_POLL_MS; only returns a zone when it has just been entered, <= 8 ms */
uint8_t rfid_last_uid(uint8_t uid[4]);

#endif
