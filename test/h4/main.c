/* H4 上板驗證。共用 S1 計時／ADC 與 H5 馬達驅動。 */
#include "../../common/pins.h"
#include "../../common/system.h"
#include "../../car/battery.h"
#include "../../car/drive.h"

#define SAMPLE_MS       20u
#define FULL_HOLD_MS    1000u
#define REACH_FULL_MS   3000u
#define STRESS_CYCLES   20u

static uint8_t active, leg, holding;
static uint32_t leg_ms, hold_ms;

/* 讀取 H5 寫出的雙路 PWM 與方向，抵達指定方向的滿佔空比時回傳 1。 */
static uint8_t at_full_speed(void)
{
    uint16_t full = (uint16_t)PR2 + 1u;
    return CCPR1L == full && CCPR2L == full &&
           ((leg & 1u) ? (PIN_AIN2 && PIN_BIN2) : (PIN_AIN1 && PIN_BIN1));
}

/* now 是毫秒時刻。開始正或反向這一段，由 H5 負責斜坡與換向經過零。 */
static void start_leg(uint32_t now)
{
    leg_ms = now;
    holding = 0;
    drive_set((leg & 1u) ? -100 : 100, 0);
}

/* 推進負載測試。每個方向在滿佔空比維持 1 秒，做滿 20 組後立即停止。 */
static void stress_task(uint32_t now)
{
    if (!active) {
        return;
    }
    if (!holding) {
        if (at_full_speed()) {
            holding = 1;
            hold_ms = now;
        } else if ((uint32_t)(now - leg_ms) >= REACH_FULL_MS) {
            active = 0;
            drive_stop();
            dbg_printf("STRESS STOP: PWM did not reach full\n");
        }
        return;
    }
    if ((uint32_t)(now - hold_ms) >= FULL_HOLD_MS) {
        ++leg;
        if (leg == 2u * STRESS_CYCLES) {
            active = 0;
            drive_stop();
            dbg_printf("STRESS DONE cycles=%u\n", (unsigned)STRESS_CYCLES);
        } else {
            start_leg(now);
        }
    }
}

void main(void)
{
    system_init();
    drive_init();
    battery_init();
    uint16_t mv = battery_mv();
    uint32_t last_sample = millis();
    dbg_printf("BOOT H4  b=VBAT f=stress x=stop\n");

    for (;;) {
        uint32_t now = millis();
        int16_t key = dbg_getc();
        if (key == 'x') {
            active = 0;
            drive_stop();
            dbg_printf("STOP\n");
        } else if (key == 'f' && !active) {
            active = 1;
            leg = 0;
            drive_set_cap(100);
            start_leg(now);
            dbg_printf("STRESS START\n");
        }

        /* 背景取樣保持 8 筆平均更新，按 b 印出目前電壓。 */
        if ((uint32_t)(now - last_sample) >= SAMPLE_MS) {
            last_sample = now;
            mv = battery_mv();
        }
        if (key == 'b') {
            unsigned centivolts = (unsigned)((mv + 5u) / 10u);
            dbg_printf("VBAT=%u.%02uV\n", centivolts / 100u, centivolts % 100u);
        }
        drive_task();
        stress_task(now);
    }
}
