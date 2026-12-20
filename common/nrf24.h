/* common/nrf24.h  nRF24L01+ driver API (owner: A, S2; spec: manual S2, section 6) */
#ifndef NRF24_H
#define NRF24_H
#include <stdint.h>

#define NRF_OK       0
#define NRF_MAX_RT   1
#define NRF_TIMEOUT  2

/* nRF24L01+ register addresses (datasheet). Shared by the driver, test/rf and test/link; do not define another copy elsewhere */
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
#define NRF_CH_MAX          125     /* highest nRF24L01+ channel */

/* Register settings: manual S2, section 5. If any one of them differs between PTX and PRX, nothing is received.
 * Only used by the driver and test programs, so they live here; protocol.h must match the overview word for word, so they do not go there */
#define NRF_CFG_PTX         0x0E    /* CONFIG: power up, 2-byte CRC, transmit */
#define NRF_CFG_PRX         0x0F    /* CONFIG: same as above, plus receive */
#define NRF_EN_AA           0x3F
#define NRF_EN_RXADDR_PTX   0x01    /* pipe 0 receives the ACK */
#define NRF_EN_RXADDR_PRX   0x06    /* pipes 1 and 2 */
#define NRF_SETUP_AW        0x03    /* 5-byte address */
#define NRF_SETUP_RETR      0x23    /* 750 us delay, 3 retransmits */
#define NRF_RF_SETUP        0x06    /* 1 Mbps, 0 dBm */
#define NRF_DYNPD_PTX       0x01
#define NRF_DYNPD_PRX       0x06
#define NRF_FEATURE         0x06    /* dynamic payload length, ACK payload */

void    nrf_init_ptx(uint8_t channel, const uint8_t *addr5);   /* handset, referee */
void    nrf_init_prx(uint8_t channel);                         /* car */
void    nrf_set_channel(uint8_t channel);
uint8_t nrf_send(const void *pkt, uint8_t len, void *ack, uint8_t *ack_len);   /* blocks for <= 5 ms */
uint8_t nrf_available(uint8_t *pipe);
uint8_t nrf_read(void *buf);                                   /* returns the length */
void    nrf_set_ack(uint8_t pipe, const void *pkt, uint8_t len);
void    nrf_clear_irq(void);
uint8_t nrf_read_reg(uint8_t reg);
void    nrf_write_reg(uint8_t reg, uint8_t v);

#endif
