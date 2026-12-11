#include <xc.h>
#include "fx.h"
#include "pins.h"
#include "protocol.h"
#include "system.h"

static const uint8_t colors[] = {
    COLOR_RED, COLOR_GREEN, COLOR_YELLOW, COLOR_BLUE,
    COLOR_PURPLE, COLOR_CYAN, COLOR_WHITE
};
static const char *const names[] = {"RED", "GREEN", "YELLOW", "BLUE", "PURPLE", "CYAN", "WHITE"};
static uint8_t cycling, color_index, beep_command, blanking;
static uint8_t buzzer_probe;
static uint32_t color_time, report_time, probe_time;

static void line(const char *message)
{
    while (*message) dbg_putc(*message++);
    dbg_putc('\r');
    dbg_putc('\n');
}

static void hex_byte(uint8_t value)
{
    static const char hex[] = "0123456789ABCDEF";
    dbg_putc(hex[value >> 4]);
    dbg_putc(hex[value & 15u]);
}

static void command(int16_t key)
{
    if (key == '\r' || key == '\n') return;
    if (beep_command && key >= '0' && key <= '9') {
        beep_command = 0;
        uint8_t times = (uint8_t)((unsigned)key - (unsigned)'0');
        buzzer_probe = 0;
        line("BEEP START");
        fx_beep(times);

        return;
    }
    beep_command = 0;
    switch (key) {
    case 'b':
        beep_command = 1;
        line("BEEP: press digit");
        break;
    case 'c':
        cycling = 1;
        color_index = 0;
        blanking = 0;
        color_time = millis();
        line(names[0]);        
        fx_show(colors[0], 0);
        break;
    case 'k':
        cycling = 0;
        fx_show(COLOR_PURPLE, 4);
        line("PURPLE 4 Hz");
        break;
    case 'y':
        cycling = 0;
        line("YELLOW ON");
        fx_show(COLOR_YELLOW, 0);
        break;
    case 'u':
        cycling = 0;
        line("BLUE ON");
        fx_show(COLOR_BLUE, 0);
        break;
    case 'r':
        cycling = 0;
        fx_show(COLOR_RED, 0);
        line("RED ON");
        break;
    case 'v':
        fx_beep(0);
        buzzer_probe = 1;
        probe_time = millis();
        line("OUT4 HIGH 3s");
        PIN_OUT4 = 1;
        break;
    case 'x':
        buzzer_probe = 0;
        cycling = 0;
        fx_init();
        line("FX OFF");
        break;
    case '?':
        line("c colors, b3 beep, k blink, y yellow, u blue, r red, v OUT4 probe, x off");
        break;
    }
}

int main(void)
{
    uint8_t reset_flags = RCON;
    uint8_t stack_flags = STKPTR;
    RCONbits.nPOR = 1;
    RCONbits.nBOR = 1;
    RCONbits.nRI = 1;
    STKPTR &= 0x1Fu;
    system_init();
    fx_init();
    line("H6 TRACE V4");
    line("BOOT RCON / STKPTR:");
    hex_byte(reset_flags);
    dbg_putc(' ');
    hex_byte(stack_flags);
    line("");
    report_time = millis();
    for (;;) {
        int16_t key = dbg_getc();
        if (key >= 0) command(key);
        fx_task();
        uint32_t now = millis();
        if (buzzer_probe && (uint32_t)(now - probe_time) >= 3000u) {
            buzzer_probe = 0;
            PIN_OUT4 = 0;
            line("OUT4 LOW");
        }
        if (cycling && (uint32_t)(now - color_time) >= (blanking ? 20u : 500u)) {
            color_time = now;
            if (blanking) {
                blanking = 0;
                line(names[color_index]);
                fx_show(colors[color_index], 0);
            } else {
                fx_show(COLOR_OFF, 0);
                if (++color_index < sizeof colors / sizeof colors[0]) {
                    blanking = 1;
                } else {
                    cycling = 0;
                    line("COLOR DONE");
                }
            }
        }
        if ((uint32_t)(now - report_time) >= 1000u) {
            report_time += 1000u;
            line("FX OK");
        }
    }
}





