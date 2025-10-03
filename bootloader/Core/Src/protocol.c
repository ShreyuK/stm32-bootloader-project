#include "protocol.h"
#include "flash.h"

#define SEND_STR(str) HAL_UART_Transmit(&huart2, (uint8_t*)(str), sizeof(str) - 1, 1000)

// Bootloader active flag
uint8_t bootloader_active = 0;

// Jump to the main application
void jump_to_application(void)
{
    typedef void (*ApplicationFunction)(void);
    ApplicationFunction jump;
    uint32_t stackPointer;
    uint32_t jumpAddress;

    // Read stack pointer (first 4 bytes of application)
    stackPointer = *(volatile uint32_t*)APPLICATION_START;

    // Read reset handler (next 4 bytes)
    jumpAddress = *(volatile uint32_t*)(APPLICATION_START + 4);
    jump = (ApplicationFunction)jumpAddress;

    // STM32F401RE has 96KB RAM (0x20000000 - 0x20017FFF)
    // But stack pointer can be at the end of RAM + some padding
    uint8_t validStack = 0;
    uint8_t validJump = 0;

    // Check if stack pointer is in reasonable RAM range
    if (stackPointer >= 0x20000000 && stackPointer <= 0x2001C000)
    {
        validStack = 1;
    }

    // Check if jump address is in flash range (0x08000000 - 0x0807FFFF)
    if (jumpAddress >= 0x08000000 && jumpAddress <= 0x0807FFFF)
    {
        validJump = 1;
    }

    if (validStack && validJump)
    {
        SEND_STR("Valid application found! Jumping...\r\n");

        // Turn LED OFF before jumping to application
        HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

        // Small delay for serial to finish
        HAL_Delay(10);

        // Disable interrupts
        __disable_irq();

        // Reset all peripherals to default state
        HAL_RCC_DeInit();
        HAL_DeInit();

        // Set vector table offset
        SCB->VTOR = APPLICATION_START;

        // Set new stack pointer
        __set_MSP(stackPointer);

        // Clear any pending interrupts
        for (int i = 0; i < 8; i++) {
            NVIC->ICER[i] = 0xFFFFFFFF;
            NVIC->ICPR[i] = 0xFFFFFFFF;
        }

        // Small delay
        for(volatile int i = 0; i < 1000; i++);

        // Jump to application!
        jump();

    }
    else
    {
        if (!validStack) {
        	SEND_STR("Invalid stack pointer\r\n");
        }
        if (!validJump) {
            SEND_STR("Invalid jump address\r\n");
        }
    }

    // If we get here, jump failed
    SEND_STR("Jump to application failed. Staying in bootloader.\r\n");
    bootloader_mode();
}

// Bootloader mode - wait for commands
void bootloader_mode(void)
{
    bootloader_active = 1;
    SEND_STR("\r\n=== Bootloader Mode ===\r\nEnter commands:\r\n");

    SEND_STR("1: Version\r\n2: Erase Flash\r\n4: Jump to App\r\n");

    // Turn on LED to indicate bootloader mode
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);

    // Handle incoming commands
    handle_commands();
}

// Handle serial commands
void handle_commands(void)
{
    uint8_t command;
    SEND_STR("> ");

    while (bootloader_active)
    {
        // Wait for command from serial
        if (HAL_UART_Receive(&huart2, &command, 1, 1000) == HAL_OK)
        {
        	// Echo the command back to user
			HAL_UART_Transmit(&huart2, &command, 1, 1000);  // Echo the character
			SEND_STR("\r\n");

            // Convert ASCII character to command number
            uint8_t actual_command;
            if (command == '1') {
                actual_command = CMD_GET_VERSION;
            } else if (command == '2') {
                actual_command = CMD_ERASE_FLASH;
            } else if (command == '4') {
                actual_command = CMD_JUMP_APP;
            } else {
                actual_command = command; // keep as-is for other commands
            }

            switch (actual_command)
            {
                case CMD_GET_VERSION:
                    send_version();
                    break;

                case CMD_ERASE_FLASH:
                    erase_application_area();
                    break;

                case CMD_JUMP_APP:
                    bootloader_active = 0;
                    jump_to_application();
                    break;

                default:
                	SEND_STR("Unknown command. Use 1,2,4\r\n");
                    break;
            }
            SEND_STR("> ");
        }
    }
}

void send_version(void)
{
    SEND_STR("Bootloader v1.0 (STM32F401RE)\r\n");
}

void erase_application_area(void)
{
    SEND_STR("Erasing application area...\r\n");

    if (FLASH_ErasePage(APPLICATION_START) == HAL_OK)
    {
    	SEND_STR("Flash erased successfully!\r\n");
    }
    else
    {
    	SEND_STR("Flash erase failed!\r\n");
    }
}

