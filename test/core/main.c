/* test/core/main.c  Test program for the core board (H1) and common firmware (S1); corresponds to test/core in the manual.
 * UART 9600 8N1, each command runs on a single key press (no Enter needed):
 *   p pin scan  a print ADC  b measure average adc_read and spi_xfer time  e echo (Esc to leave)
 *   q toggle event messages  k toggle the 1 ms square wave on J5-3  ? help
 * Build option BENCH=1: runs no commands; for measuring the interrupt and dbg_printf with the MPLAB X simulator Stopwatch.
 * The 27 pins of the pin scan come from PIN_SCAN_LIST in pins.h; this file contains no pin numbers.
 */
#include "system.h"
#include "pins.h"

#ifndef BENCH
#define BENCH 0
#endif

#define LED_HALF_PERIOD_MS  500
#define REPORT_PERIOD_MS    1000
#define SCAN_PRINT_MS       80
#define SCAN_HOLD_MS        1000
#define KEY_ESC             0x1B
#define TIME_LOOPS          2000u

#if !BENCH
static uint8_t echo_mode, show_events = 1, gen_on;
static uint16_t n_in1, n_in2;
static uint32_t n_rb4;
static uint32_t t_led, t_report, t_gen;

static void wait_ms(uint16_t ms)
{
    while (ms--) {
        __delay_ms(1);
    }
}

static void pin_module(uint8_t kind, uint8_t on)
{
    if (kind == PINKIND_SPI) {
        SSPCON1bits.SSPEN = (on != 0);
    } else if (kind == PINKIND_UART) {
        RCSTAbits.SPEN = (on != 0);
    }
}

#define SCAN_COUNT_ENTRY(label, lat, tris, kind) + 1
enum { SCAN_COUNT = 0 PIN_SCAN_LIST(SCAN_COUNT_ENTRY) };

static void scan_one(uint8_t target)
{
    uint8_t i = 0;

#define SCAN_ENTRY(label, lat, tris, kind)                  \
    if (i++ == target) {                                    \
        uint8_t tris_old = (tris), lat_old = (lat);         \
        dbg_printf("%s\n", label);                          \
        wait_ms(SCAN_PRINT_MS);                             \
        pin_module(kind, 0);                                \
        (lat) = 1;                                          \
        (tris) = 0;                                         \
        wait_ms(SCAN_HOLD_MS);                              \
        (tris) = (tris_old != 0);                           \
        (lat) = (lat_old != 0);                             \
        pin_module(kind, 1);                                \
        return;                                             \
    }
    PIN_SCAN_LIST(SCAN_ENTRY)
#undef SCAN_ENTRY
}

static void scan_all(void)
{
    uint8_t i;

    dbg_printf("SCAN START %u pins, 1 s each\n", (unsigned)SCAN_COUNT);
    for (i = 0; i < SCAN_COUNT; i++) {
        scan_one(i);
    }
    dbg_printf("SCAN DONE\n");
    g_in1_edge = 0;
    g_in2_edge = 0;
    g_nrf_irq = 0;
    t_led = t_report = t_gen = millis();
}

static void print_adc(void)
{
    unsigned a0 = adc_read(ADC_CH_AN0);
    unsigned a1 = adc_read(ADC_CH_AN1);
    unsigned a2 = adc_read(ADC_CH_AN2);

    dbg_printf("AN0=%u AN1=%u AN2=%u\n", a0, a1, a2);
}

static void time_calls(void)
{
    volatile uint16_t sink;
    uint32_t t0, adc10, spi10;
    uint16_t i;

    t0 = millis();
    for (i = 0; i < TIME_LOOPS; i++) {
        sink = adc_read((uint8_t)(i & 1u));
    }
    adc10 = (uint32_t)(millis() - t0) * 10000u / TIME_LOOPS;
    t0 = millis();
    for (i = 0; i < TIME_LOOPS; i++) {
        sink = spi_xfer(0x55);
    }
    spi10 = (uint32_t)(millis() - t0) * 10000u / TIME_LOOPS;
    (void)sink;
    dbg_printf("adc_read %lu.%lu us, spi_xfer %lu.%lu us (avg of %u)\n",
               (unsigned long)(adc10 / 10), (unsigned long)(adc10 % 10),
               (unsigned long)(spi10 / 10), (unsigned long)(spi10 % 10), (unsigned)TIME_LOOPS);
    t_led = t_report = t_gen = millis();
}

static void print_help(void)
{
    dbg_printf("p scan  a adc  b time  e echo  q events %s  k gen %s\n",
               show_events ? "ON" : "OFF", gen_on ? "ON" : "OFF");
}

static void handle_key(char c)
{
    switch (c) {
    case 'p':
        scan_all();
        break;
    case 'a':
        print_adc();
        break;
    case 'b':
        time_calls();
        break;
    case 'e':
        echo_mode = 1;
        dbg_printf("ECHO ON (Esc to exit)\n");
        break;
    case 'q':
        show_events = !show_events;
        print_help();
        break;
    case 'k':
        gen_on = !gen_on;
        print_help();
        break;
    case '\r':
    case '\n':
    case ' ':
        break;
    default:
        print_help();
        break;
    }
}

static void step(void)
{
    uint32_t now;
    int16_t c = dbg_getc();

    if (c >= 0) {
        if (!echo_mode) {
            handle_key((char)c);
        } else if (c == KEY_ESC) {
            echo_mode = 0;
            dbg_printf("ECHO OFF\n");
        } else {
            dbg_putc((char)c);
        }
    }
    now = millis();

    if (g_in1_edge) {
        g_in1_edge = 0;
        n_in1++;
        if (show_events && !echo_mode) {
            dbg_printf("IN1 EDGE n=%u\n", n_in1);
        }
    }
    if (g_in2_edge) {
        g_in2_edge = 0;
        n_in2++;
        if (show_events && !echo_mode) {
            dbg_printf("IN2 EDGE n=%u\n", n_in2);
        }
    }
    if (g_nrf_irq) {
        g_nrf_irq = 0;
        n_rb4++;
        if (show_events && !echo_mode) {
            dbg_printf("RB4 CHANGE n=%lu\n", (unsigned long)n_rb4);
        }
    }

    if (gen_on && now != t_gen) {
        t_gen = now;
        PIN_OUT1 = !PIN_OUT1;
    }

    if ((uint32_t)(now - t_led) >= LED_HALF_PERIOD_MS) {
        t_led += LED_HALF_PERIOD_MS;
        PIN_LED_STATUS = !PIN_LED_STATUS;
    }

    if (!echo_mode && (uint32_t)(now - t_report) >= REPORT_PERIOD_MS) {
        t_report += REPORT_PERIOD_MS;
        dbg_printf("CORE OK t=%lu in1=%u in2=%u rb4=%lu\n",
                   (unsigned long)now, n_in1, n_in2, (unsigned long)n_rb4);
    }
}
#endif

#if BENCH
volatile uint16_t bench_sink;
#endif

int main(void)
{
    system_init();
    dbg_printf("CORE SELFTEST NODE=%d\n", NODE_ID);
#if BENCH
    dbg_printf("0123456789012345678901234567890123456789");
    for (;;) {
        bench_sink = adc_read(ADC_CH_AN0);
        bench_sink = spi_xfer(0x55);
    }
#else
    t_led = t_report = t_gen = millis();
    for (;;) {
        step();
    }
#endif
}
