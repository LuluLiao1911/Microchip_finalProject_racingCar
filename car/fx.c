/* H6：車燈與主動式蜂鳴器，時間基準由 S1 提供。 */
#include "fx.h"
#include "../common/pins.h"
#include "../common/protocol.h"
#include "../common/system.h"

#define BEEP_PHASE_MS 100u /* 每次響聲或兩聲間的靜音時間（ms） */

static uint8_t led_color;       /* 設定的 RGB 顏色，依協定以位元表示 */
static uint8_t led_hz;          /* 閃爍頻率，0 代表持續顯示設定的顏色 */
static uint32_t led_start_ms;   /* 目前燈號開始的時刻（ms） */
static uint16_t beep_phases;    /* 整段提示音包含的響聲與靜音階段數 */
static uint32_t beep_start_ms;  /* 目前提示音開始的時刻（ms） */

/* color 的 bit 0、1、2 各代表紅、綠、藍，依序寫入 OUT1～OUT3。 */
static void set_led(uint8_t color)
{
    PIN_OUT1 = (color & COLOR_RED) != 0;
    PIN_OUT2 = (color & COLOR_GREEN) != 0;
    PIN_OUT3 = (color & COLOR_BLUE) != 0;
}

void fx_init(void)
{
    led_color = COLOR_OFF;
    led_hz = 0;
    beep_phases = 0;
    set_led(COLOR_OFF);
    PIN_OUT4 = 0;
}

void fx_show(uint8_t color, uint8_t blink_hz)
{
    /* 顏色或頻率改變時才重算起點，主迴圈重複送相同設定仍會繼續閃爍。 */
    if (led_color != color || led_hz != blink_hz) {
        led_color = color;
        led_hz = blink_hz;
        led_start_ms = millis();
    }
}

void fx_beep(uint8_t times)
{
    /* N 聲有 N 段響聲和 N-1 段靜音。非零請求從第一段響聲立刻開始。 */
    beep_phases = times != 0 ? 2u * times - 1u : 0;
    beep_start_ms = millis();
    PIN_OUT4 = times != 0;
}

void fx_task(void)
{
    uint32_t now = millis();
    uint8_t color = led_color;

    if (led_hz != 0) {
        uint32_t elapsed = now - led_start_ms;
        /* 把目前所在的閃爍週期換成 0～999 的位置。前半亮，後半滅。
         * 以整毫秒更新時，8 Hz 的明、暗時間分別為 63、62 ms。
         */
        uint16_t phase = (uint16_t)((elapsed % 1000u) * led_hz % 1000u);
        if (phase >= 500u) {
            color = COLOR_OFF;
        }
    }
    set_led(color);

    if (beep_phases != 0) {
        /* 每經過 100 ms 進到下一個階段。偶數階段響，奇數階段靜音。 */
        uint32_t phase = (uint32_t)(now - beep_start_ms) / BEEP_PHASE_MS;
        if (phase >= beep_phases) {
            beep_phases = 0;
        }
        PIN_OUT4 = beep_phases != 0 && (phase & 1u) == 0;
    }
}
