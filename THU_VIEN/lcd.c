#include "lcd.h"

// ======== HAM DELAY ms (dung TIM2) =========
static void Delay_ms(uint32_t ms) {
    // Bat clock cho TIM2 (tren bus APB1)
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    // Chia clock: 72 MHz / 72 = 1 MHz (1 tick = 1 us)
    TIM2->PSC = 72 - 1;

    // Gia tri ARR = so chu ky de tao delay
    TIM2->ARR = ms * 1000 - 1;   // ms * 1000 us

    // Reset counter
    TIM2->CNT = 0;

    // Xoa co tran
    TIM2->SR &= ~(1 << 0);

    // Bat TIM2
    TIM2->CR1 |= (1 << 0);

    // Cho den khi tran xay ra
    while (!(TIM2->SR & (1 << 0)));

    // Tat TIM2
    TIM2->CR1 &= ~(1 << 0);
}

// ======== GUI 8-BIT RA PORTA =========
static void LCD_Send8bit(uint8_t data) {
    GPIOA->ODR = (GPIOA->ODR & ~0xFFu) | (data & 0xFF);
}

// ======== KHOI TAO GPIO =========
static void GPIO_LCD_Init(void) {
    // Bat clock cho GPIOA va GPIOB
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;

    // Cau hinh PA0..PA7 lam output push-pull 2 MHz
    GPIOA->CRL = 0x22222222;

    // Cau hinh PB0..PB1 lam output push-pull 2 MHz
    GPIOB->CRL &= ~((0xFu << (LCD_RS*4)) | (0xFu << (LCD_EN*4))); 
    GPIOB->CRL |=  ((0x2u << (LCD_RS*4)) | (0x2u << (LCD_EN*4))); 
}

// ======== GUI LENH =========
void LCD_SendCmd(uint8_t cmd) {
    GPIOB->ODR &= ~(1u << LCD_RS);   // RS = 0
    LCD_Send8bit(cmd);               // Gui du lieu
    GPIOB->ODR |= (1u << LCD_EN);    // EN = 1
    Delay_ms(1);
    GPIOB->ODR &= ~(1u << LCD_EN);   // EN = 0
    Delay_ms(1);
}

// ======== GUI KY TU =========
void LCD_SendChar(char c) {
    GPIOB->ODR |= (1 << LCD_RS);     // RS = 1
    LCD_Send8bit(c);                 // Gui du lieu
    GPIOB->ODR |= (1u << LCD_EN);    // EN = 1
    Delay_ms(1);
    GPIOB->ODR &= ~(1u << LCD_EN);   // EN = 0
    Delay_ms(1);
}

// ======== GUI CHUOI =========
void LCD_SendString(char *str) {
    while (*str) {
        LCD_SendChar(*str++);
    }
}

// ======== HIEN THI SO NGUYEN =========
void LCD_PrintInt(int num) {
    char buf[12];   // du 32-bit: toi da 10 chu so + dau - + null
    int i = 0;

    // Neu so = 0
    if (num == 0) {
        LCD_SendChar('0');
        return;
    }

    // Neu so am
    if (num < 0) {
        LCD_SendChar('-');
        num = -num;
    }

    // Chuyen so -> chuoi nguoc
    while (num > 0 && i < sizeof(buf) - 1) {
        buf[i++] = (num % 10) + '0';
        num /= 10;
    }

    // In nguoc lai
    while (i > 0) {
        LCD_SendChar(buf[--i]);
    }
}

// ======== DAT CON TRO =========
void LCD_SetCursor(uint8_t row, uint8_t col) {
    uint8_t address = (row == 0) ? (0x80 + col) : (0xC0 + col);
    LCD_SendCmd(address);
}

// ======== XOA MAN HINH =========
void LCD_Clear(void) {
    LCD_SendCmd(0x01);
    Delay_ms(2);
}

// ======== KHOI TAO LCD =========
void LCD_Init(void) {
    GPIO_LCD_Init();     // Khoi tao GPIO
    Delay_ms(20);        // Cho LCD on dinh
    LCD_SendCmd(0x38);   // Che do 8-bit, 2 dong
    LCD_SendCmd(0x0C);   // Bat hien thi, tat con tro
    LCD_SendCmd(0x06);   // Tu dong dich con tro
    LCD_Clear();         // Xoa man hinh
}
