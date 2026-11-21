/* referee/audio.h  負責人：D（H10）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H10 第 6 節 */
#ifndef REFEREE_AUDIO_H
#define REFEREE_AUDIO_H
#include <stdint.h>
/* DFPlayer 指令格式：7E FF 06 CMD 00 PH PL CHK_H CHK_L EF */
void audio_init(void);               /* 等 1 秒、音量 20 */
void audio_play(uint8_t snd);        /* 用 SND_*，指令 0x12 */
void audio_volume(uint8_t v);        /* 0–30，指令 0x06 */

#endif
