/* referee/lights.h  負責人：D（H9）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H9 第 6 節 */
#ifndef REFEREE_LIGHTS_H
#define REFEREE_LIGHTS_H
#include <stdint.h>
#define LIGHT_RED1   0x01
#define LIGHT_RED2   0x02
#define LIGHT_RED3   0x04
#define LIGHT_GREEN  0x08

void lights_init(void);
void lights_set(uint8_t mask);

#endif
