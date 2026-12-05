/* common/nrf24.h  nRF24L01+ 驅動 API（負責人：A，S2，規格見手冊 S2 第 6 節） */
#ifndef NRF24_H
#define NRF24_H
#include <stdint.h>

#define NRF_OK       0
#define NRF_MAX_RT   1
#define NRF_TIMEOUT  2

/* nRF24L01+ 暫存器位址（資料手冊）。驅動與 test/rf、test/link 共用，不要在別處再定義一份 */
#define NRF_REG_CONFIG      0x00
#define NRF_REG_EN_AA       0x01
#define NRF_REG_EN_RXADDR   0x02
#define NRF_REG_SETUP_AW    0x03
#define NRF_REG_SETUP_RETR  0x04
#define NRF_REG_RF_CH       0x05
#define NRF_REG_RF_SETUP    0x06
#define NRF_REG_STATUS      0x07
#define NRF_REG_RX_ADDR_P0  0x0A
#define NRF_REG_RX_ADDR_P1  0x0B
#define NRF_REG_RX_ADDR_P2  0x0C
#define NRF_REG_TX_ADDR     0x10
#define NRF_REG_DYNPD       0x1C
#define NRF_REG_FEATURE     0x1D
#define NRF_CH_MAX          125     /* nRF24L01+ 的頻道上限 */

/* 暫存器設定值：手冊 S2 第 5 節。PTX 與 PRX 只要有一項不同就收不到。
 * 只有驅動與測試程式用，所以放在這裡；protocol.h 要和總覽一字不差，不放 */
#define NRF_CFG_PTX         0x0E    /* CONFIG：開機、CRC 2 bytes、發送 */
#define NRF_CFG_PRX         0x0F    /* CONFIG：同上再加接收 */
#define NRF_EN_AA           0x3F
#define NRF_EN_RXADDR_PTX   0x01    /* pipe 0 收 ACK */
#define NRF_EN_RXADDR_PRX   0x06    /* pipe 1、2 */
#define NRF_SETUP_AW        0x03    /* 5 bytes 位址 */
#define NRF_SETUP_RETR      0x23    /* 間隔 750 µs、重送 3 次 */
#define NRF_RF_SETUP        0x06    /* 1 Mbps、0 dBm */
#define NRF_DYNPD_PTX       0x01
#define NRF_DYNPD_PRX       0x06
#define NRF_FEATURE         0x06    /* 動態長度、ACK payload */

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
