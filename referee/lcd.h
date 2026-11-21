/* referee/lcd.h  負責人：D（H9）。API 簽名屬於協定，修改要走 P2 流程。規格見手冊 H9 第 6 節 */
#ifndef REFEREE_LCD_H
#define REFEREE_LCD_H
#include <stdint.h>
void lcd_init(void);
void lcd_clear(void);
void lcd_print_at(uint8_t row, uint8_t col, const char *s);

#endif
