/* car/fx.h  Owner: B (H6). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H6, section 6 */
#ifndef CAR_FX_H
#define CAR_FX_H
#include <stdint.h>
void fx_init(void);
void fx_show(uint8_t color, uint8_t blink_hz);   /* color uses COLOR_* */
void fx_beep(uint8_t times);
void fx_task(void);

#endif
