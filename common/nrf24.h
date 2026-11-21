/* common/nrf24.h  nRF24L01+ 驅動 API（負責人：A，S2，規格見手冊 S2 第 6 節） */
#ifndef NRF24_H
#define NRF24_H
#include <stdint.h>

#define NRF_OK       0
#define NRF_MAX_RT   1
#define NRF_TIMEOUT  2

void    nrf_init_ptx(uint8_t channel, const uint8_t *addr5);   /* 手把、裁判台 */
void    nrf_init_prx(uint8_t channel);                         /* 車 */
void    nrf_set_channel(uint8_t channel);
uint8_t nrf_send(const void *pkt, uint8_t len, void *ack, uint8_t *ack_len);   /* 阻塞 ≤ 5 ms */
uint8_t nrf_available(uint8_t *pipe);
uint8_t nrf_read(void *buf);                                   /* 回傳長度 */
void    nrf_set_ack(uint8_t pipe, const void *pkt, uint8_t len);
void    nrf_clear_irq(void);
uint8_t nrf_read_reg(uint8_t reg);
void    nrf_write_reg(uint8_t reg, uint8_t v);

#endif
