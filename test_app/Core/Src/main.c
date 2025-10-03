#include "stm32f4xx.h"

int main(void)
{
    // Enable GPIOA clock
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    // Configure PA5 as output (LED)
    GPIOA->MODER |= (1 << 10);  // MODER5 = 01 (Output)
    GPIOA->OTYPER &= ~(1 << 5); // Push-pull
    GPIOA->OSPEEDR |= (1 << 10); // Medium speed
    GPIOA->PUPDR &= ~(0x3 << 10); // No pull-up/pull-down

    // Simple LED blinker
    while (1)
    {
        GPIOA->ODR ^= (1 << 5);  // Toggle PA5
        for(volatile int i = 0; i < 1000000; i++); // Simple delay
    }
}
