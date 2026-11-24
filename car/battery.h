/* car/battery.h  負責人：B（H4）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H4 第 6 節 */
#ifndef CAR_BATTERY_H
#define CAR_BATTERY_H
#include <stdint.h>

/* 開機時呼叫一次，讀取 AN2 並填滿 8 筆取樣視窗。 */
void     battery_init(void);

/* 每次呼叫更新一筆 AN2 讀值，回傳最近 8 筆換算出的電池電壓（mV）。
 * 讀值進入低於 6800 mV 的狀態時，透過除錯輸出提示一次。
 */
uint16_t battery_mv(void);

#endif
