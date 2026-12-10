/* H10 audio bench: J4-6 / IN1 button, RA5 status LED, J6 to DFPlayer. */
#include "system.h"
#include "protocol.h"
#include "pins.h"
#include "audio.h"

#if DEBUG
#error "H10 uses J6 for DFPlayer commands: build with DEBUG=0"
#endif

#define AUTO_PERIOD_MS 5000u
#define LED_PULSE_MS    100u
#define MUTE_HOLD_MS   1500u
static const uint8_t sounds[] = { SND_COUNTDOWN, SND_GO, SND_ITEM, SND_WIN };
static uint8_t next_sound, pulse_active;
static uint32_t last_play;

static void play_next(uint32_t now)
{
    audio_play(sounds[next_sound]);
    if (++next_sound == sizeof sounds / sizeof sounds[0]) {
        next_sound = 0;
    }
    last_play = now;
    pulse_active = 1;
}

int main(void)
{
    system_init();
    uint8_t automatic = !PIN_IN1;
    audio_init();
    uint8_t raw = !PIN_IN1, pressed = raw, muted = 0;
    uint32_t changed = millis(), pressed_at = changed;
    last_play = changed;
    for (;;) {
        uint32_t now = millis();
        if (automatic) {
            if ((uint32_t)(now - last_play) >= AUTO_PERIOD_MS) {
                play_next(now);
            }
        } else {
            uint8_t sample = !PIN_IN1;
            if (sample != raw) {
                raw = sample;
                changed = now;
            }
            if (raw != pressed && (uint32_t)(now - changed) >= BTN_DEBOUNCE_MS) {
                pressed = raw;
                if (pressed) {
                    pressed_at = now;
                    play_next(now);
                }
            }
            if (pressed && !muted && (uint32_t)(now - pressed_at) >= MUTE_HOLD_MS) {
                audio_volume(0);
                muted = 1;
            }
        }
        if (pulse_active && (uint32_t)(now - last_play) >= LED_PULSE_MS) {
            pulse_active = 0;
        }
        PIN_LED_STATUS = muted ? !pulse_active : pulse_active;
    }
}
