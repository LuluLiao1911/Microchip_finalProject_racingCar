/* car/battery.h  負責人：B（H4）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H4 第 6 節 */
#ifndef CAR_BATTERY_H
#define CAR_BATTERY_H
#include <stdint.h>
void     battery_init(void);
uint16_t battery_mv(void);   /* adc_read(2) × 15000 / 1023，8 次平均；< 6800 印 LOW BATTERY */

#endif
