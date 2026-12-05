/*
 * STM8S105 register definitions (project-local, no ST SPL).
 *
 * Addresses from the STM8S105 datasheet (DS5855) and reference manual (RM0016).
 * Only the peripherals used by this project are listed; add more as needed.
 */
#ifndef STM8S105_H
#define STM8S105_H

#include <stdint.h>

#define REG8(addr)  (*(volatile uint8_t *)(addr))

/* ---- CPU helpers ------------------------------------------------------- */

#define enable_interrupts()   __asm__("rim")
#define disable_interrupts()  __asm__("sim")
#define nop()                 __asm__("nop")
#define wfi()                 __asm__("wfi")
#define halt()                __asm__("halt")

/* ---- GPIO --------------------------------------------------------------- */

#define PA_ODR  REG8(0x5000)
#define PA_IDR  REG8(0x5001)
#define PA_DDR  REG8(0x5002)
#define PA_CR1  REG8(0x5003)
#define PA_CR2  REG8(0x5004)

#define PB_ODR  REG8(0x5005)
#define PB_IDR  REG8(0x5006)
#define PB_DDR  REG8(0x5007)
#define PB_CR1  REG8(0x5008)
#define PB_CR2  REG8(0x5009)

#define PC_ODR  REG8(0x500A)
#define PC_IDR  REG8(0x500B)
#define PC_DDR  REG8(0x500C)
#define PC_CR1  REG8(0x500D)
#define PC_CR2  REG8(0x500E)

#define PD_ODR  REG8(0x500F)
#define PD_IDR  REG8(0x5010)
#define PD_DDR  REG8(0x5011)
#define PD_CR1  REG8(0x5012)
#define PD_CR2  REG8(0x5013)

#define PE_ODR  REG8(0x5014)
#define PE_IDR  REG8(0x5015)
#define PE_DDR  REG8(0x5016)
#define PE_CR1  REG8(0x5017)
#define PE_CR2  REG8(0x5018)

#define PF_ODR  REG8(0x5019)
#define PF_IDR  REG8(0x501A)
#define PF_DDR  REG8(0x501B)
#define PF_CR1  REG8(0x501C)
#define PF_CR2  REG8(0x501D)

#define PG_ODR  REG8(0x501E)
#define PG_IDR  REG8(0x501F)
#define PG_DDR  REG8(0x5020)
#define PG_CR1  REG8(0x5021)
#define PG_CR2  REG8(0x5022)

/* ---- Flash / EEPROM ----------------------------------------------------- */

#define FLASH_CR1    REG8(0x505A)
#define FLASH_CR2    REG8(0x505B)
#define FLASH_NCR2   REG8(0x505C)
#define FLASH_FPR    REG8(0x505D)
#define FLASH_NFPR   REG8(0x505E)
#define FLASH_IAPSR  REG8(0x505F)
#define FLASH_PUKR   REG8(0x5062)
#define FLASH_DUKR   REG8(0x5064)

#define FLASH_IAPSR_DUL    (1u << 3)
#define FLASH_IAPSR_EOP    (1u << 2)
#define FLASH_IAPSR_PUL    (1u << 1)
#define FLASH_IAPSR_WR_PG_DIS (1u << 0)

/* ---- External interrupt control ----------------------------------------- */

#define EXTI_CR1  REG8(0x50A0)
#define EXTI_CR2  REG8(0x50A1)

/* ---- Reset status ------------------------------------------------------- */

#define RST_SR  REG8(0x50B3)

/* ---- Clock control ------------------------------------------------------ */

#define CLK_ICKR      REG8(0x50C0)
#define CLK_ECKR      REG8(0x50C1)
#define CLK_CMSR      REG8(0x50C3)
#define CLK_SWR       REG8(0x50C4)
#define CLK_SWCR      REG8(0x50C5)
#define CLK_CKDIVR    REG8(0x50C6)
#define CLK_PCKENR1   REG8(0x50C7)
#define CLK_CSSR      REG8(0x50C8)
#define CLK_CCOR      REG8(0x50C9)
#define CLK_PCKENR2   REG8(0x50CA)
#define CLK_HSITRIMR  REG8(0x50CC)
#define CLK_SWIMCCR   REG8(0x50CD)

#define CLK_ICKR_HSIRDY   (1u << 1)
#define CLK_ICKR_HSIEN    (1u << 0)
#define CLK_ECKR_HSERDY   (1u << 1)
#define CLK_ECKR_HSEEN    (1u << 0)
#define CLK_SWCR_SWIF     (1u << 3)
#define CLK_SWCR_SWIEN    (1u << 2)
#define CLK_SWCR_SWEN     (1u << 1)
#define CLK_SWCR_SWBSY    (1u << 0)

#define CLK_SOURCE_HSI    0xE1
#define CLK_SOURCE_LSI    0xD2
#define CLK_SOURCE_HSE    0xB4

/* PCKENR1 bits */
#define CLK_PCKENR1_TIM1   (1u << 7)
#define CLK_PCKENR1_TIM3   (1u << 6)
#define CLK_PCKENR1_TIM2   (1u << 5)
#define CLK_PCKENR1_TIM4   (1u << 4)
#define CLK_PCKENR1_UART2  (1u << 3)
#define CLK_PCKENR1_SPI    (1u << 1)
#define CLK_PCKENR1_I2C    (1u << 0)
/* PCKENR2 bits */
#define CLK_PCKENR2_ADC    (1u << 3)
#define CLK_PCKENR2_AWU    (1u << 2)

/* ---- Watchdogs ---------------------------------------------------------- */

#define WWDG_CR   REG8(0x50D1)
#define WWDG_WR   REG8(0x50D2)

#define IWDG_KR   REG8(0x50E0)
#define IWDG_PR   REG8(0x50E1)
#define IWDG_RLR  REG8(0x50E2)

#define IWDG_KEY_ENABLE   0xCC
#define IWDG_KEY_REFRESH  0xAA
#define IWDG_KEY_ACCESS   0x55

/* ---- Beeper ------------------------------------------------------------- */

#define BEEP_CSR  REG8(0x50F3)

/* ---- UART2 -------------------------------------------------------------- */

#define UART2_SR    REG8(0x5240)
#define UART2_DR    REG8(0x5241)
#define UART2_BRR1  REG8(0x5242)
#define UART2_BRR2  REG8(0x5243)
#define UART2_CR1   REG8(0x5244)
#define UART2_CR2   REG8(0x5245)
#define UART2_CR3   REG8(0x5246)
#define UART2_CR4   REG8(0x5247)
#define UART2_CR5   REG8(0x5248)
#define UART2_CR6   REG8(0x5249)
#define UART2_GTR   REG8(0x524A)
#define UART2_PSCR  REG8(0x524B)

#define UART_SR_TXE    (1u << 7)
#define UART_SR_TC     (1u << 6)
#define UART_SR_RXNE   (1u << 5)
#define UART_SR_OR     (1u << 3)
#define UART_CR2_TIEN  (1u << 7)
#define UART_CR2_TCIEN (1u << 6)
#define UART_CR2_RIEN  (1u << 5)
#define UART_CR2_TEN   (1u << 3)
#define UART_CR2_REN   (1u << 2)

/* ---- TIM1 (advanced 16-bit timer) --------------------------------------- */

#define TIM1_CR1    REG8(0x5250)
#define TIM1_CR2    REG8(0x5251)
#define TIM1_SMCR   REG8(0x5252)
#define TIM1_ETR    REG8(0x5253)
#define TIM1_IER    REG8(0x5254)
#define TIM1_SR1    REG8(0x5255)
#define TIM1_SR2    REG8(0x5256)
#define TIM1_EGR    REG8(0x5257)
#define TIM1_CCMR1  REG8(0x5258)
#define TIM1_CCMR2  REG8(0x5259)
#define TIM1_CCMR3  REG8(0x525A)
#define TIM1_CCMR4  REG8(0x525B)
#define TIM1_CCER1  REG8(0x525C)
#define TIM1_CCER2  REG8(0x525D)
#define TIM1_CNTRH  REG8(0x525E)
#define TIM1_CNTRL  REG8(0x525F)
#define TIM1_PSCRH  REG8(0x5260)
#define TIM1_PSCRL  REG8(0x5261)
#define TIM1_ARRH   REG8(0x5262)
#define TIM1_ARRL   REG8(0x5263)
#define TIM1_RCR    REG8(0x5264)
#define TIM1_CCR1H  REG8(0x5265)
#define TIM1_CCR1L  REG8(0x5266)
#define TIM1_CCR2H  REG8(0x5267)
#define TIM1_CCR2L  REG8(0x5268)
#define TIM1_CCR3H  REG8(0x5269)
#define TIM1_CCR3L  REG8(0x526A)
#define TIM1_CCR4H  REG8(0x526B)
#define TIM1_CCR4L  REG8(0x526C)
#define TIM1_BKR    REG8(0x526D)
#define TIM1_DTR    REG8(0x526E)
#define TIM1_OISR   REG8(0x526F)

#define TIM1_BKR_MOE   (1u << 7)

/* ---- TIM2 (general purpose 16-bit timer) -------------------------------- */

#define TIM2_CR1    REG8(0x5300)
#define TIM2_IER    REG8(0x5301)
#define TIM2_SR1    REG8(0x5302)
#define TIM2_SR2    REG8(0x5303)
#define TIM2_EGR    REG8(0x5304)
#define TIM2_CCMR1  REG8(0x5305)
#define TIM2_CCMR2  REG8(0x5306)
#define TIM2_CCMR3  REG8(0x5307)
#define TIM2_CCER1  REG8(0x5308)
#define TIM2_CCER2  REG8(0x5309)
#define TIM2_CNTRH  REG8(0x530A)
#define TIM2_CNTRL  REG8(0x530B)
#define TIM2_PSCR   REG8(0x530C)
#define TIM2_ARRH   REG8(0x530D)
#define TIM2_ARRL   REG8(0x530E)
#define TIM2_CCR1H  REG8(0x530F)
#define TIM2_CCR1L  REG8(0x5310)
#define TIM2_CCR2H  REG8(0x5311)
#define TIM2_CCR2L  REG8(0x5312)
#define TIM2_CCR3H  REG8(0x5313)
#define TIM2_CCR3L  REG8(0x5314)

/* ---- TIM3 (general purpose 16-bit timer) -------------------------------- */

#define TIM3_CR1    REG8(0x5320)
#define TIM3_IER    REG8(0x5321)
#define TIM3_SR1    REG8(0x5322)
#define TIM3_SR2    REG8(0x5323)
#define TIM3_EGR    REG8(0x5324)
#define TIM3_CCMR1  REG8(0x5325)
#define TIM3_CCMR2  REG8(0x5326)
#define TIM3_CCER1  REG8(0x5327)
#define TIM3_CNTRH  REG8(0x5328)
#define TIM3_CNTRL  REG8(0x5329)
#define TIM3_PSCR   REG8(0x532A)
#define TIM3_ARRH   REG8(0x532B)
#define TIM3_ARRL   REG8(0x532C)
#define TIM3_CCR1H  REG8(0x532D)
#define TIM3_CCR1L  REG8(0x532E)
#define TIM3_CCR2H  REG8(0x532F)
#define TIM3_CCR2L  REG8(0x5330)

/* ---- TIM4 (basic 8-bit timer) ------------------------------------------- */

#define TIM4_CR1   REG8(0x5340)
#define TIM4_IER   REG8(0x5341)
#define TIM4_SR    REG8(0x5342)
#define TIM4_EGR   REG8(0x5343)
#define TIM4_CNTR  REG8(0x5344)
#define TIM4_PSCR  REG8(0x5345)
#define TIM4_ARR   REG8(0x5346)

/* Common timer bits */
#define TIM_CR1_ARPE  (1u << 7)
#define TIM_CR1_CEN   (1u << 0)
#define TIM_IER_UIE   (1u << 0)
#define TIM_SR1_UIF   (1u << 0)
#define TIM_EGR_UG    (1u << 0)
/* Output compare mode in CCMRx (bits 6:4) and preload enable (bit 3). */
#define TIM_CCMR_OCM_PWM1  (6u << 4)
#define TIM_CCMR_OCM_LOW   (4u << 4)    /* force inactive level */
#define TIM_CCMR_OCPE      (1u << 3)
/* TIM2/TIM3 CCER1: channel 1 in bits 1:0, channel 2 in bits 5:4. */
#define TIM_CCER1_CC1E     (1u << 0)
#define TIM_CCER1_CC2E     (1u << 4)

/* ---- ADC1 --------------------------------------------------------------- */

#define ADC1_DB_BASE  0x53E0   /* data buffer, 2 bytes per channel */
#define ADC1_CSR      REG8(0x5400)
#define ADC1_CR1      REG8(0x5401)
#define ADC1_CR2      REG8(0x5402)
#define ADC1_CR3      REG8(0x5403)
#define ADC1_DRH      REG8(0x5404)
#define ADC1_DRL      REG8(0x5405)
#define ADC1_TDRH     REG8(0x5406)
#define ADC1_TDRL     REG8(0x5407)

/* Data buffer register x: high byte at base + 2x, low byte at base + 2x + 1. */
#define ADC1_DBRH(x)  REG8(ADC1_DB_BASE + 2u * (x))
#define ADC1_DBRL(x)  REG8(ADC1_DB_BASE + 2u * (x) + 1u)

#define ADC1_CSR_EOC    (1u << 7)
#define ADC1_CSR_EOCIE  (1u << 5)
#define ADC1_CR1_SPSEL_DIV8   (4u << 4)    /* fADC = fMASTER / 8 */
#define ADC1_CR1_SPSEL_DIV18  (7u << 4)    /* fADC = fMASTER / 18 */
#define ADC1_CR1_CONT   (1u << 1)
#define ADC1_CR1_ADON   (1u << 0)
#define ADC1_CR2_ALIGN  (1u << 3)
#define ADC1_CR2_SCAN   (1u << 1)

/* ---- CPU / interrupt controller ----------------------------------------- */

#define CFG_GCR    REG8(0x7F60)
#define ITC_SPR1   REG8(0x7F70)
#define ITC_SPR2   REG8(0x7F71)
#define ITC_SPR3   REG8(0x7F72)
#define ITC_SPR4   REG8(0x7F73)
#define ITC_SPR5   REG8(0x7F74)
#define ITC_SPR6   REG8(0x7F75)
#define ITC_SPR7   REG8(0x7F76)
#define ITC_SPR8   REG8(0x7F77)

/* ---- Interrupt vector numbers (for SDCC __interrupt(n)) ----------------- */

#define IRQ_TLI        0
#define IRQ_AWU        1
#define IRQ_CLK        2
#define IRQ_EXTI_PA    3
#define IRQ_EXTI_PB    4
#define IRQ_EXTI_PC    5
#define IRQ_EXTI_PD    6
#define IRQ_EXTI_PE    7
#define IRQ_SPI        10
#define IRQ_TIM1_UPD   11
#define IRQ_TIM1_CC    12
#define IRQ_TIM2_UPD   13
#define IRQ_TIM2_CC    14
#define IRQ_TIM3_UPD   15
#define IRQ_TIM3_CC    16
#define IRQ_I2C        19
#define IRQ_UART2_TX   20
#define IRQ_UART2_RX   21
#define IRQ_ADC1       22
#define IRQ_TIM4_UPD   23
#define IRQ_FLASH      24

#endif /* STM8S105_H */
