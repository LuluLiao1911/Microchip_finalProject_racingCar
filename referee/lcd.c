/* LCD1602, 4-bit write-only interface (RW wired to GND). */
#include "lcd.h"
#include "system.h"
#include "pins.h"

#define LCD_COLUMNS 16u
#define LCD_SECOND_ROW 0x40u
#define LCD_SET_ADDRESS 0x80u

static void write_nibble(uint8_t bits)
{
    PIN_LCD_D4 = (bits & 1u) != 0;
    PIN_LCD_D5 = (bits & 2u) != 0;
    PIN_LCD_D6 = (bits & 4u) != 0;
    PIN_LCD_D7 = (bits & 8u) != 0;
    __delay_us(1);
    PIN_LCD_E = 1;
    __delay_us(1);
    PIN_LCD_E = 0;
    __delay_us(1);
}

static void write_byte(uint8_t data_mode, uint8_t value)
{
    PIN_LCD_RS = data_mode;
    write_nibble(value >> 4);
    write_nibble(value);
    __delay_us(50);
}

void lcd_clear(void)
{
    write_byte(0, 0x01);  /* Clear display and reset the address. */
    __delay_us(1000);
    __delay_us(1000);
}

void lcd_init(void)
{
    PIN_LCD_E = 0;
    PIN_LCD_RS = 0;
    __delay_ms(40);
    /* Restore a known bus state, including after a PIC-only reset. */
    write_nibble(3);
    __delay_ms(5);
    write_nibble(3);
    __delay_us(150);
    write_nibble(3);
    __delay_us(150);
    write_nibble(2);
    __delay_us(50);

    write_byte(0, 0x28);  /* 4-bit bus, two rows, 5x8 font */
    write_byte(0, 0x08);  /* Display off during setup */
    lcd_clear();
    write_byte(0, 0x06);  /* Increment cursor, no display shift */
    write_byte(0, 0x0C);  /* Display on, cursor and blink off */
}

void lcd_print_at(uint8_t row, uint8_t col, const char *s)
{
    if (row > 1 || col >= LCD_COLUMNS || !s) {
        return;
    }
    uint8_t address = (row == 0 ? 0u : LCD_SECOND_ROW) + col;
    write_byte(0, LCD_SET_ADDRESS | address);
    while (col < LCD_COLUMNS && *s) {
        write_byte(1, (uint8_t)*s++);
        col++;
    }
}
