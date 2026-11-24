/* S3 模擬器測試。由賽車的 car/main.c 進入，輸入與時鐘由下列替身提供。 */
#include "../../../common/pins.h"
#include "../../../common/system.h"
#include "../../../car/effects.h"
#include "../../../car/game.h"
#include "../../../car/rfid.h"

#if !defined(__XC8) || S3_SIM != 1 || UART_STUB != 1 || FREE_DRIVE != 0 || DEBUG != 0
#error "Use XC8 with S3_SIM=1, UART_STUB=1, FREE_DRIVE=0 and DEBUG=0"
#endif

enum {
    FAIL_IDLE = 1,
    FAIL_COUNTDOWN = 2,
    FAIL_RUNNING = 3,
    FAIL_TIMEOUT = 4,
    FAIL_LINK_LED = 5,
    SIM_PASS = 0xa5
};

volatile uint8_t s3_sim_result;  /* 0＝執行中。可在 MPLAB X 的 Watches 讀取結果。 */
static uint32_t sim_ms;

static void finish(uint8_t result)
{
    s3_sim_result = result;
    for (;;) {
        NOP();  /* 在此設中斷點，觀察 s3_sim_result。 */
    }
}

static uint8_t pwm_is_zero(void)
{
    return CCPR1L == 0 && CCPR2L == 0 &&
           CCP1CONbits.DC1B == 0 && CCP2CONbits.DC2B == 0;
}

void system_init(void)
{
    /* 讓模擬器使用本板的方向與燈號腳位。AN2 由 adc_read 替身提供。 */
    ADCON1 = 0x0f;
    LATD = 0;
    LATE = 0;
    PIN_OUT4 = 0;
    TRISD = 0;
    TRISE = 0;
    TRISBbits.TRISB0 = 0;
}

uint32_t millis(void) { return sim_ms; }
uint16_t adc_read(uint8_t channel)
{
    (void)channel;
    return 553;  /* 約 8.1 V */
}

int16_t dbg_getc(void)
{
    switch (sim_ms) {
        case   0: return 'w';
        case  60: return '1';
        case 120: return '2';
        case 350: return 'q';  /* 最後一筆手把封包在 340 ms。 */
        default:  return -1;
    }
}

void game_task(void)
{
    /* 主迴圈每次呼叫一次。在推進假時鐘之前檢查 PIC 暫存器。 */
    switch (sim_ms) {
        case 40:
            if (!pwm_is_zero() || PR2 != 199 || T2CON != 0x05 ||
                PIN_OUT1 || PIN_OUT2 || !PIN_OUT3) {
                finish(FAIL_IDLE);
            }
            break;
        case 120:
            if (!pwm_is_zero() || !PIN_OUT1 || PIN_OUT2 || PIN_OUT3) {
                finish(FAIL_COUNTDOWN);
            }
            break;
        case 330:
            /* 60 × 54% 取整為 32%，256 counts 的高 8 位為 64。 */
            if (CCPR1L != 64 || CCPR2L != 64 ||
                CCP1CONbits.DC1B != 0 || CCP2CONbits.DC2B != 0 ||
                !PIN_AIN1 || PIN_AIN2 || !PIN_BIN1 || PIN_BIN2) {
                finish(FAIL_RUNNING);
            }
            break;
        case 639:
            if (pwm_is_zero()) {
                finish(FAIL_TIMEOUT);
            }
            break;
        case 640:
            if (!pwm_is_zero()) {
                finish(FAIL_TIMEOUT);
            }
            break;
        case 650:
            finish(PIN_OUT1 && PIN_OUT2 && PIN_OUT3 ? SIM_PASS : FAIL_LINK_LED);
            break;
    }
    ++sim_ms;
}

/* 模擬器測試固定不觸發 RFID、道具和效果。 */
void rfid_init(void) {}
zone_t rfid_poll(void) { return ZONE_NONE; }
void game_reset(void) {}
void game_on_race_start(void) {}
void game_on_zone(zone_t zone) { (void)zone; }
void game_on_item_button(void) {}
void game_on_attack(uint8_t seq, uint8_t item) { (void)seq; (void)item; }
item_t game_item(void) { return ITEM_NONE; }
uint8_t game_fx_flags(void) { return 0; }
uint8_t game_new_item_event(void) { return 0; }
void effects_apply(int8_t *throttle, int8_t *steer, uint8_t *cap)
{
    (void)throttle;
    (void)steer;
    (void)cap;
}
