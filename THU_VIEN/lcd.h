#ifndef __LCD_H
#define __LCD_H

#include "stm32f10x.h"
#include "stdint.h"

// ======== DINH NGHIA CHAN KET NOI ========
#define LCD_RS   0   // PB0 -> RS
#define LCD_EN   1   // PB1 -> EN

// ======== NGUYEN MAU HAM ========
void LCD_Init(void);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t row, uint8_t col);
void LCD_SendCmd(uint8_t cmd);
void LCD_SendChar(char c);
void LCD_SendString(char *str);
void LCD_PrintInt(int num);

#endif
