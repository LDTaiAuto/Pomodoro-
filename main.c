#include "stm32f10x.h"
#include "lcd.h"

// ====================== Dinh nghia nut nhan ====================== //
#define BTN_START     2
#define BTN_STOP      3

// ====================== Dinh nghia LED trang thai ====================== //
#define WORK_PIN      13
#define SHORT_PIN     14
#define LONG_PIN      15


// ====================== Dinh nghia ON/OFF LED 7SEG ====================== //
#define TENS_S   		8
#define UNITS_S   		9
#define TENS_MIN      10
#define UNITS_MIN     11

// ====================== Chu ky hoat dong ====================== //
#define WORK_TIME     15  // 2 phut 
#define SHORT_TIME    6     // 6 giay 
#define LONG_TIME     12    // 12 giay 

// ====================== Bien toan cuc ====================== //

typedef enum {
    OFF = 0,
    WORK,
    SHORT_BREAK,
    LONG_BREAK
} state_t;

static state_t state = OFF;
static volatile uint8_t running = 0;
static volatile uint8_t cycles = 0;
static volatile uint32_t remaining = 0;
static volatile uint32_t current_digit = 0;

static const uint8_t led7seg_CA[10] = {
    0xC0, // 0
    0xF9, // 1
    0xA4, // 2
    0xB0, // 3
    0x99, // 4
    0x92, // 5
    0x82, // 6
    0xF8, // 7
    0x80, // 8
    0x90  // 9
};

// ====================== Nguyen mau ham ====================== //

void GPIO_Init(void);
void EXTI_PB2_Init(void);
void EXTI_PB3_Init(void);
void TIM1_Init(void);
void TIM3_Init(uint32_t ms);

void STATE_Handler(state_t current_st);
void NEXT_State(void);
void ON_Led(state_t led_st);
void DISPLAY_LCD(state_t lcd_st) ;
void WRITE_Led7SEG(uint8_t num);
void DISPLAY_7SEG(void); 
void EXTI2_IRQHandler(void); 
void EXTI3_IRQHandler(void); 
void TIM1_UP_IRQHandler(void);
void TIM3_IRQHandler(void) ;

// ====================== Khoi tao GPIO ====================== //
void GPIO_Init(void) {
    // Bat clock PORTA, PORTB, PORTC
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN;

    // PB2, PB3: Input pull-up (nut nhan)
    GPIOB->CRL &= ~((0xFu << (BTN_START * 4)) | (0xFu << (BTN_STOP * 4)));
    GPIOB->CRL |=  ((0x8u << (BTN_START * 4)) | (0x8u << (BTN_STOP * 4)));
    GPIOB->ODR |=  ((1u << BTN_START) | (1u << BTN_STOP));

   // PB13, PB14, PB15: Output push-pull 2MHz (LED trang thai)
		GPIOB->CRH &= ~((0xFu << ((WORK_PIN - 8) * 4)) |
                (0xFu << ((SHORT_PIN - 8) * 4)) |
                (0xFu << ((LONG_PIN - 8) * 4)));

		GPIOB->CRH |=  ((0x2u << ((WORK_PIN - 8) * 4)) |
                (0x2u << ((SHORT_PIN - 8) * 4)) |
                (0x2u << ((LONG_PIN - 8) * 4)));

		GPIOB->ODR &= ~((1u << WORK_PIN) | (1u << SHORT_PIN) | (1u << LONG_PIN));


    // PA8–PA15: Output push-pull 2MHz (du lieu LED 7SEG)
    GPIOA->CRH = 0x22222222;

    // PB8–PB11: Output push-pull 2MHz (chan dieu khien LED 7SEG)
    GPIOB->CRH &= ~((0xFu << ((TENS_S - 8) * 4)) |
                    (0xFu << ((UNITS_S - 8) * 4)) |
                    (0xFu << ((TENS_MIN - 8) * 4)) |
                    (0xFu << ((UNITS_MIN - 8) * 4)));
    GPIOB->CRH |=  ((0x2u << ((TENS_S - 8) * 4)) |
                    (0x2u << ((UNITS_S - 8) * 4)) |
                    (0x2u << ((TENS_MIN - 8) * 4)) |
                    (0x2u << ((UNITS_MIN - 8) * 4)));
}

// ====================== Cau hinh EXTI2 (PB2 - START) ====================== //

void EXTI_PB2_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN;

    // Chon PB2 cho EXTI2
    AFIO->EXTICR[0] &= ~(0xFu << (BTN_START * 4));
    AFIO->EXTICR[0] |=  (0x1u << (BTN_START * 4));

    // Cau hinh EXTI2
    EXTI->IMR  |= (1u << BTN_START);
    EXTI->FTSR |= (1u << BTN_START);
    EXTI->RTSR &= ~(1u << BTN_START);

    NVIC_EnableIRQ(EXTI2_IRQn);
}

// ====================== Cau hinh EXTI3 (PB3 - STOP) ====================== //
void EXTI_PB3_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN;

    // Chon PB3 cho EXTI3
    AFIO->EXTICR[0] &= ~(0xFu << (BTN_STOP * 4));
    AFIO->EXTICR[0] |=  (0x1u << (BTN_STOP * 4));

    // Cau hinh EXTI3
    EXTI->IMR  |= (1u << BTN_STOP);
    EXTI->FTSR |= (1u << BTN_STOP);
    EXTI->RTSR &= ~(1u << BTN_STOP);

    NVIC_EnableIRQ(EXTI3_IRQn);
}

// ====================== Cau hinh TIM1 ====================== //
void TIM1_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;

    TIM1->PSC = 7200 - 1;   // 72MHz/7200 = 10kHz
    TIM1->ARR = 10000 - 1;  // 10kHz/10000 = 1Hz (1s)

    TIM1->CNT = 0;
    TIM1->DIER |= TIM_DIER_UIE;
    NVIC_EnableIRQ(TIM1_UP_IRQn);
}
// ====================== Cau hinh TIM1 ====================== // 

void TIM3_Init(uint32_t ms){
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    TIM3->PSC = 72-1;    // 72MHz / 72 = 1MHz
    TIM3->ARR = ms * 1000 -1 ;  // 1MHz / 2000 = 500Hz ~ 2ms
		TIM3->CNT = 0;
    TIM3->DIER |= TIM_DIER_UIE;
    NVIC_EnableIRQ(TIM3_IRQn);
}

// ====================== Bat LED theo trang thai ====================== //
void ON_Led(state_t led_st) {
    GPIOB->ODR &= ~((1u << WORK_PIN) | (1u << SHORT_PIN) | (1u << LONG_PIN));

    if (led_st == WORK) {
        GPIOB->ODR |= (1u << WORK_PIN);
    } else if (led_st == SHORT_BREAK) {
        GPIOB->ODR |= (1u << SHORT_PIN);
    } else if (led_st == LONG_BREAK) {
        GPIOB->ODR |= (1u << LONG_PIN);
    }
}
// ====================== Xuat gia tri ra led 7 seg ====================== //
void WRITE_Led7SEG(uint8_t num)
{
	GPIOA -> ODR &=~ (0xFFu << 8); 
	GPIOA -> ODR |= ((num & 0xFFu) << 8);
}

// ====================== 7SEG hien thi ====================== //

void DISPLAY_7SEG(void)
{
	uint32_t min = (remaining ) / 60 ; 
	uint32_t seconds = (remaining) % 60 ; 

	uint32_t tens_min = min /10 ; 
	uint32_t units_min = min % 10 ; 
	
	uint32_t tens_seconds = seconds / 10 ; 
	uint32_t units_seconds = seconds % 10 ; 
	
	
	GPIOB -> ODR &=~ ((1u << TENS_S) | (1u << UNITS_S) | (1u << TENS_MIN) | (1 << UNITS_MIN));
	
	switch(current_digit)
	{
    case 0: 
        WRITE_Led7SEG(led7seg_CA[tens_seconds]); 
        GPIOB->ODR |= (1 << TENS_S); 
        break;
    case 1: 
        WRITE_Led7SEG(led7seg_CA[units_seconds]); 
        GPIOB->ODR |= (1 << UNITS_S); 
        break;
    case 2: 
        WRITE_Led7SEG(led7seg_CA[tens_min]); 
        GPIOB->ODR |= (1 << TENS_MIN); 
        break;
    case 3: 
        WRITE_Led7SEG(led7seg_CA[units_min]); 
        GPIOB->ODR |= (1 << UNITS_MIN); 
        break;
	}

	current_digit++;
	if(current_digit > 3) current_digit = 0 ;
	
}


// ====================== LCD hien thi ====================== //
void DISPLAY_LCD(state_t lcd_st) 
{
    switch (lcd_st)
		{
			case WORK:
					LCD_SendCmd(0x1);
					LCD_SetCursor(0,0); 
					LCD_SendString("ST: WORK");
					LCD_SetCursor(1,0); 
					LCD_SendString("CYCLE: ");
					LCD_PrintInt(cycles); 
				break;
			case SHORT_BREAK:
					LCD_SendCmd(0x1);
					LCD_SetCursor(0,0); 
					LCD_SendString("ST: SHORT BREAK");
					LCD_SetCursor(1,0); 
					LCD_SendString("CYCLE: ");
					LCD_PrintInt(cycles); 
				break;
			case LONG_BREAK:
					LCD_SendCmd(0x1);
					LCD_SetCursor(0,0); 
					LCD_SendString("ST: LONG BREAK");
					LCD_SetCursor(1,0); 
					LCD_SendString("CYCLE: ");
					LCD_PrintInt(cycles); 
				break;
			case OFF: 
					LCD_SendCmd(0x1);
				break;
		}
}

// ====================== Xu ly trang thai hien tai ====================== //
void STATE_Handler(state_t current_st) 
{
    state = current_st;

    switch (current_st) {
        case WORK:        remaining = WORK_TIME;  break;
        case SHORT_BREAK: remaining = SHORT_TIME; break;
        case LONG_BREAK:  remaining = LONG_TIME;  break;
        case OFF:         remaining = 0;          break;
    }

    ON_Led(current_st);
		DISPLAY_LCD(current_st); 
}

// ====================== Chuyen sang trang thai ke tiep ====================== //
void NEXT_State(void) 
{
    switch (state) {
        case WORK:
            STATE_Handler(SHORT_BREAK);
            break;
        case SHORT_BREAK:
            cycles++;
            if (cycles > 4) {
                cycles = 0;
                STATE_Handler(LONG_BREAK);
									
            } else {
                STATE_Handler(WORK);
            }
            break;
        case LONG_BREAK:
            STATE_Handler(WORK);
            break;
        case OFF:
            break;
    }
}

// ====================== ISR EXTI2 (START) ====================== //

void EXTI2_IRQHandler(void) 
{
    if (EXTI->PR & (1u << BTN_START)) {
        EXTI->PR |= (1u << BTN_START);
        if (state == OFF) {
						
						cycles = 0 ;
            running = 1;
            STATE_Handler(WORK);         // vao trang thai WORK + bat LED
            TIM1->CR1 |= TIM_CR1_CEN;    // bat Timer1
						TIM3->CR1 |= TIM_CR1_CEN;    // bat Timer3
        }
    }
}

// ====================== ISR EXTI3 (STOP) ====================== //

void EXTI3_IRQHandler(void) 
{
    if (EXTI->PR & (1u << BTN_STOP)) {
        EXTI->PR |= (1u << BTN_STOP);

        running = 0;
        current_digit = 0;

        // Tat chan LED chon so (PB8 -> PB11)
        GPIOB->ODR &=~ ((1u << TENS_S) | (1u << UNITS_S) | 
                        (1u << TENS_MIN) | (1u << UNITS_MIN));

        // Tat du lieu hien thi 7SEG (PA8 -> PA15)
        GPIOA->ODR &=~ (0xFFu << 8);

        // Dua he thong ve trang thai OFF
        STATE_Handler(OFF);

        // Dung Timer1 va Timer3
        TIM1->CR1 &= ~TIM_CR1_CEN;
        TIM3->CR1 &= ~TIM_CR1_CEN;

        // Reset bo dem CNT ve 0
        TIM1->CNT = 0;
        TIM3->CNT = 0;

        // Clear co ngat Update (UIF) de tranh ISR chay them mot lan nua
        TIM1->SR &= ~TIM_SR_UIF;
        TIM3->SR &= ~TIM_SR_UIF;
    }
}


// ====================== ISR TIM1 Update ====================== //

void TIM1_UP_IRQHandler(void) 
{
    if (TIM1->SR & TIM_SR_UIF) {
        TIM1->SR &= ~TIM_SR_UIF;
        if (running == 1 && remaining > 0) {
            remaining--;
            if (remaining == 0) NEXT_State();
        }
    }
}

// ====================== ISR TIM1 Update ====================== //

void TIM3_IRQHandler(void) 
{
    if (TIM3->SR & TIM_SR_UIF) {
        TIM3->SR &= ~TIM_SR_UIF;
						DISPLAY_7SEG();
        }
}


// ====================== Main ====================== //

int main(void) {
    LCD_Init();
    GPIO_Init();
    TIM1_Init();
		TIM3_Init(2) ;
    EXTI_PB2_Init();
    EXTI_PB3_Init();

    __enable_irq();

    while (1) {
        
    }
}
