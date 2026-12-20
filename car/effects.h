/* car/effects.h  Owner: C (S4). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual S4, section 6 */
#ifndef CAR_EFFECTS_H
#define CAR_EFFECTS_H
#include <stdint.h>
void    effects_start(uint8_t fx);   /* FXF_BOOST / FXF_SPIN / FXF_CHAOS; repeating the same effect restarts its timer;
                                        0 = clear all effects (only for game_reset()) */
void    effects_apply(int8_t *throttle, int8_t *steer, uint8_t *pwm_cap);
uint8_t effects_flags(void);
void    effects_task(void);

#endif
