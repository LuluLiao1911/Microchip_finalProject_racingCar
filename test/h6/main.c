/* H6 上板驗證。使用真實 S1 時鐘與 H6 RGB／蜂鳴器輸出。 */
#include "../../common/protocol.h"
#include "../../common/system.h"
#include "../../car/fx.h"

#define COLOR_STEP_MS 500u
#define REPORT_MS     1000u

static const uint8_t colors[] = {
    COLOR_RED, COLOR_GREEN, COLOR_YELLOW, COLOR_BLUE, COLOR_PURPLE, COLOR_CYAN, COLOR_WHITE
};
static uint8_t cycling, color_index, expect_beeps;
static uint32_t color_ms;

/* key 是 UART 收到的單一字元。c 用 now 啟動七色輪播。 */
static void command(int16_t key, uint32_t now)
{
    if (key < 0) {
        return;
    }
    if (expect_beeps) {
        expect_beeps = 0;
        if (key >= '0' && key <= '9') {
            fx_beep((uint8_t)(key - '0'));
            return;
        }
    }
    switch (key) {
        case 'c':
            cycling = 1;
            color_index = 0;
            color_ms = now;
            fx_show(colors[color_index], 0);
            break;
        case 'b': expect_beeps = 1; break; /* b 後接次數，例如 b3 */
        case 'k':
            cycling = 0;
            fx_show(COLOR_PURPLE, 4);
            break;
        case 'r':
            cycling = 0;
            fx_show(COLOR_RED, 0); /* 量 OUT1 電流時使用 */
            break;
        case 'x':
            cycling = 0;
            fx_show(COLOR_OFF, 0);
            fx_beep(0);
            break;
        default: break;
    }
}

void main(void)
{
    system_init();
    fx_init();
    uint32_t last_report = millis();
    dbg_printf("BOOT H6  c=colors b3=beep k=4Hz r=red x=off\n");
    for (;;) {
        uint32_t now = millis();
        command(dbg_getc(), now);
        if (cycling && (uint32_t)(now - color_ms) >= COLOR_STEP_MS) {
            color_ms = now;
            ++color_index;
            cycling = color_index < sizeof colors;
            fx_show(cycling ? colors[color_index] : COLOR_OFF, 0);
        }
        fx_task();
        if ((uint32_t)(now - last_report) >= REPORT_MS) {
            last_report = now;
            dbg_printf("H6 t=%lu\n", (unsigned long)now);
        }
    }
}
