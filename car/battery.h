/* car/battery.h  Owner: B (H4). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H4, section 6 */
#ifndef CAR_BATTERY_H
#define CAR_BATTERY_H
#include <stdint.h>
void     battery_init(void);
uint16_t battery_mv(void);   /* adc_read(2) * 15000 / 1023, average of 8 samples; prints LOW BATTERY below 6800 */

#endif
