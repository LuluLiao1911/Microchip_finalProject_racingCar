/* referee/lights.h  Owner: D (H9). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H9, section 6 */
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
