/* referee/lcd.h  Owner: D (H9). The API signatures are part of the protocol; changes must follow the P2 process. Spec: manual H9, section 6 */
#ifndef REFEREE_LCD_H
#define REFEREE_LCD_H
#include <stdint.h>
void lcd_init(void);
void lcd_clear(void);
void lcd_print_at(uint8_t row, uint8_t col, const char *s);

#endif
