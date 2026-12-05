/* H5 上板驗證。UART 操作只控制同一份 car/drive.c。 */
#include "../../common/pins.h"
#include "../../common/system.h"
#include "../../car/drive.h"

#define LOG_STEP_MS     10u
#define LOG_WINDOW_MS   300u

static uint8_t logging, cap_digits, cap_tens;
static uint32_t log_start_ms, last_log_ms;

/* 左右路各由高 8 位與低 2 位組成，回傳已寫入的 PWM 計數。 */
static uint16_t left_counts(void) { return (uint16_t)((uint16_t)CCPR1L * 4u + CCP1CONbits.DC1B); }
static uint16_t right_counts(void) { return (uint16_t)((uint16_t)CCPR2L * 4u + CCP2CONbits.DC2B); }

/* key 是 S1 UART 收到的單一字元。now 供 r 指令開始定時記錄。 */
static void command(int16_t key, uint32_t now)
{
    /* x／空白在任何時候都立即停止，包含正在輸入 Cnn 時。 */
    if (key == 'x' || key == ' ' || (key == '0' && cap_digits == 0)) {
        cap_digits = 0;
        logging = 0;
        drive_stop();
        dbg_printf("STOP\n");
        return;
    }
    if (key < 0) {
        return;
    }
    if (cap_digits != 0) {
        if (key < '0' || key > '9') {
            cap_digits = 0;
        } else if (cap_digits == 2) {
            cap_tens = (uint8_t)(key - '0');
            cap_digits = 1;
        } else {
            uint8_t cap = (uint8_t)(10u * cap_tens + (uint8_t)(key - '0'));
            cap_digits = 0;
            drive_set_cap(cap);
            dbg_printf("CAP=%u%%\n", (unsigned)cap);
        }
        return;
    }
    if (key >= '1' && key <= '9') {
        /* 以滿油門套用各級上限。即使上限低於起轉值，輸出也受上限保護。 */
        drive_set_cap((uint8_t)(10u * (uint8_t)(key - '0')));
        drive_set(100, 0);
        return;
    }
    switch (key) {
        case 'w': drive_set(100, 0); break;
        case 's': drive_set(-100, 0); break;
        case 'a': drive_set(0, -100); break;
        case 'd': drive_set(0, 100); break;
        case 'z':
            drive_stop();
            drive_set(7, -7); /* 兩軸都在死區，兩輪應保持零 */
            break;
        case 'C': cap_digits = 2; break; /* 接著收兩位數，C50 設上限 50% */
        case 'r':
            drive_stop();
            drive_set_cap(100);
            drive_set(100, 0);
            log_start_ms = last_log_ms = now;
            logging = 1;
            dbg_printf("L,R counts per 10 ms\n0,0\n");
            break;
        case 'p': {
            uint16_t full = 4u * ((uint16_t)PR2 + 1u);
            unsigned left = (unsigned)((uint32_t)left_counts() * 100u / full);
            unsigned right = (unsigned)((uint32_t)right_counts() * 100u / full);
            dbg_printf("PWM L=%u%% R=%u%%\n", left, right);
            break;
        }
        default: break;
    }
}

void main(void)
{
    system_init();
    drive_init();
    dbg_printf("BOOT H5  w/a/s/d z x r p 1-9 Cnn\n");
    for (;;) {
        uint32_t now = millis();
        command(dbg_getc(), now);
        drive_task();
        if (logging && (uint32_t)(now - last_log_ms) >= LOG_STEP_MS) {
            last_log_ms = now;
            /* 最長 9 bytes（含 CRLF），可在 9600 8N1 每 10 ms 送出。 */
            dbg_printf("%u,%u\n", (unsigned)left_counts(), (unsigned)right_counts());
            if ((uint32_t)(now - log_start_ms) >= LOG_WINDOW_MS) {
                logging = 0;
            }
        }
    }
}
