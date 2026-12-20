/* referee/audio.h  Owner: D (H10). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H10, section 6 */
#ifndef REFEREE_AUDIO_H
#define REFEREE_AUDIO_H
#include <stdint.h>
/* DFPlayer command format: 7E FF 06 CMD 00 PH PL CHK_H CHK_L EF */
void audio_init(void);               /* wait 1 second, volume 20 */
void audio_play(uint8_t snd);        /* use SND_*, command 0x12 */
void audio_volume(uint8_t v);        /* 0-30, command 0x06 */

#endif
