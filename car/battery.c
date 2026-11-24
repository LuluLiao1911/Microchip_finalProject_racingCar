/* H4：AN2 讀取 VBAT / 3，ADC 以 5 V 為參考。 */
#include "battery.h"
#include "../common/system.h"

#define BATTERY_ADC_CHANNEL 2u  /* AN2 接電池的分壓訊號 */
#define BATTERY_SAMPLES 8u     /* 取樣視窗大小 */
#define BATTERY_LOW_MV 6800u   /* 低電壓提示門檻，單位為 mV */

static uint16_t samples[BATTERY_SAMPLES]; /* 環狀保留最近 8 筆原始 ADC 值 */
static uint16_t sample_sum;               /* 8 筆 ADC 值合計，最大 8 × 1023 */
static uint8_t next_sample;               /* 下一次要替換的最舊讀值位置 */
static uint8_t low_reported;              /* 上一筆換算結果是否低於門檻 */

void battery_init(void)
{
    sample_sum = 0;
    next_sample = 0;
    low_reported = 0;

    /* 先把 8 格填滿，第一次回傳的平均值就有完整的取樣視窗。 */
    for (uint8_t i = 0; i < BATTERY_SAMPLES; ++i) {
        samples[i] = adc_read(BATTERY_ADC_CHANNEL);
        sample_sum += samples[i];
    }
}

uint16_t battery_mv(void)
{
    /* 從總和扣掉最舊的一筆，補進新讀值，然後將索引前移一格。 */
    sample_sum -= samples[next_sample];
    samples[next_sample] = adc_read(BATTERY_ADC_CHANNEL);
    sample_sum += samples[next_sample];
    next_sample = (next_sample + 1u) % BATTERY_SAMPLES;

    /* ADC 全刻度 1023 是 5000 mV。電池經 1/3 分壓，所以乘上 3 × 5000。
     * 先把總和轉為 32 位元再乘，最後才除以取樣數和 ADC 全刻度。
     */
    uint16_t mv = (uint16_t)((uint32_t)sample_sum * 15000u /
                            (BATTERY_SAMPLES * 1023u));

    /* 低壓狀態剛成立時提示一次，電壓恢復後可再次觸發提示。 */
    if (mv < BATTERY_LOW_MV && !low_reported) {
        dbg_printf("LOW BATTERY\n");
    }
    low_reported = mv < BATTERY_LOW_MV;
    return mv;
}
