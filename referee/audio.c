/* DFPlayer Mini, 9600 8N1. uart_write queues the entire frame. */
#include "audio.h"
#include "system.h"
#include "protocol.h"

#define DF_VERSION        0xFFu
#define DF_LENGTH         0x06u
#define DF_SET_VOLUME     0x06u
#define DF_PLAY_MP3       0x12u
#define DF_DEFAULT_VOLUME 20u
#define DF_MAX_VOLUME     30u
#define DF_STARTUP_MS     1000u

static void send_command(uint8_t command, uint8_t parameter)
{
    /* Feedback and parameter high byte are both zero for these commands. */
    uint16_t checksum = (uint16_t)(0u - (DF_VERSION + DF_LENGTH + command + parameter));
    uint8_t frame[] = {
        0x7E, DF_VERSION, DF_LENGTH, command, 0, 0, parameter,
        (uint8_t)(checksum >> 8), (uint8_t)checksum, 0xEF
    };
    uart_write(frame, sizeof frame);
}

void audio_init(void)
{
    uint32_t start = millis();
    while ((uint32_t)(millis() - start) < DF_STARTUP_MS) {
        /* SD card startup; system_init has enabled Timer0 and UART. */
    }
    audio_volume(DF_DEFAULT_VOLUME);
}

void audio_play(uint8_t snd)
{
    switch (snd) {
    case SND_COUNTDOWN:
    case SND_GO:
    case SND_ITEM:
    case SND_WIN:
        send_command(DF_PLAY_MP3, snd);
        break;
    }
}

void audio_volume(uint8_t v)
{
    send_command(DF_SET_VOLUME, v > DF_MAX_VOLUME ? DF_MAX_VOLUME : v);
}
