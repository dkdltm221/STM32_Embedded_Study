#include "main.h"

void EXTI0_IRQHandler(void)
{
  if (EXTI_SET->PR & (1UL << 0))
  {
    EXTI_SET->PR = (1UL << 0);
    GPIOC_SET->BSRR = 0X1UL;
  }
}
void EXTI1_IRQHandler(void)
{
  if (EXTI_SET->PR & (1UL << 1))
  {
    EXTI_SET->PR = (1UL << 1);
    GPIOC_SET->BSRR = (1UL << 16);
  }
}

int main(void)
{
  // clock 동기화
  RCC_AHB1ENR |= ((1UL << 2) | (1UL << 1));
  RCC_APB2ENR |= (1UL << 14);

  GPIOB_SET->MODER &= ~((0x3UL << 0) | (0x3UL << 2));
  GPIOB_SET->PUPDR |= ((1UL << 0) | (1 << 2));

  // OTYPER은 자동으로 PUSH-PULL
  GPIOC_SET->MODER |= (1UL << 0);
  GPIOC_SET->OSPEEDR &= ~(0x3UL << 0);
  GPIOC_SET->PUPDR &= ~(0x3UL << 0);

  GPIOC_SET->BSRR = (1UL << 16);

  SYSCFG_SET->EXTICR1 |= (1UL << 0) | (1UL << 4);

  EXTI_SET->IMR &= ~((1UL << 0) | (1UL << 1));
  NVIC->ICER[0] = (1UL << EXTI0_IRQ) | (1UL << EXTI1_IRQ);

  EXTI_SET->RTSR &= ~((1UL << 0) | (1UL << 1));
  EXTI_SET->FTSR |= (1UL << 0) | (1UL << 1);

  EXTI_SET->PR = (1UL << 0) | (1UL << 1);
  NVIC->ICPR[0] = (1UL << EXTI0_IRQ) | (1UL << EXTI1_IRQ);

  NVIC->IP[EXTI0_IRQ] = (1U << 6) | (1U << 4);
  NVIC->IP[EXTI1_IRQ] = (1U << 6) | (1U << 5);

  EXTI_SET->IMR |= ((1UL << 0) | (1UL << 1));
  NVIC->ISER[0] = (1UL << EXTI0_IRQ) | (1UL << EXTI1_IRQ);
}