#include "protocol.h"

#include "flash.h"

#define SEND_STR(str) \
    HAL_UART_Transmit(&huart2, (uint8_t*)(str), sizeof(str) - 1, 1000)

// Bootloader active flag
uint8_t bootloader_active = 0;

// Helper function to print 32-bit value as hex
void print_hex_32(uint32_t value) {
    char hex_chars[] = "0123456789ABCDEF";

    for (int j = 28; j >= 0; j -= 4) {
        uint8_t nibble = (value >> j) & 0x0F;
        HAL_UART_Transmit(&huart2, (uint8_t*)&hex_chars[nibble], 1, 1000);
    }
}

// Send ACK/NACK responses
void send_ack(void) {
    uint8_t ack = ACK_BYTE;
    HAL_UART_Transmit(&huart2, &ack, 1, 1000);
}

void send_nack(void) {
    uint8_t nack = NACK_BYTE;
    HAL_UART_Transmit(&huart2, &nack, 1, 1000);
}

// Calculate simple checksum (XOR of all bytes)
uint8_t calculate_checksum(uint8_t* data, uint32_t size) {
    uint8_t checksum = 0;
    for (uint32_t i = 0; i < size; i++) {
        checksum ^= data[i];
    }
    return checksum;
}

// Jump to the main application
void jump_to_application(void) {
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
    if (stackPointer >= 0x20000000 && stackPointer <= 0x2001C000) {
        validStack = 1;
    }

    // Check if jump address is in flash range (0x08000000 - 0x0807FFFF)
    if (jumpAddress >= 0x08000000 && jumpAddress <= 0x0807FFFF) {
        validJump = 1;
    }

    if (validStack && validJump) {
        SEND_STR("Jumping...\r\n");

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
        for (volatile int i = 0; i < 1000; i++)
            ;

        // Jump to application!
        jump();
    }

    SEND_STR("Jump failed\r\n");
    bootloader_mode();
}

// Bootloader mode
void bootloader_mode(void) {
    bootloader_active = 1;
    SEND_STR("\r\nBOOTLOADER MODE\r\n");
    SEND_STR(
        "1: Version\r\n2: Erase Flash\r\n4: Jump to App\r\n5: Read Flash\r\n");

    // Turn on LED to indicate bootloader mode
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);

    // Handle incoming commands
    handle_commands();
}

// Handle serial commands
void handle_commands(void) {
    uint8_t command;
    SEND_STR("> ");

    while (bootloader_active) {
        // Wait for command from serial
        if (HAL_UART_Receive(&huart2, &command, 1, 1000) == HAL_OK) {
            if (command != CMD_WRITE_FLASH && command != CMD_VERIFY_FLASH) {
                // Echo back command
                HAL_UART_Transmit(&huart2, &command, 1, 1000);
                SEND_STR("\r\n");
            }

            // Convert ASCII character to command number
            uint8_t actual_command;
            if (command == '1') {
                actual_command = CMD_GET_VERSION;
            } else if (command == '2') {
                actual_command = CMD_ERASE_FLASH;
            } else if (command == '4') {
                actual_command = CMD_JUMP_APP;
            } else if (command == '5') {
                actual_command = CMD_READ_FLASH;
            } else {
                actual_command = command;
            }

            switch (actual_command) {
                case CMD_GET_VERSION:
                    send_version();
                    break;

                case CMD_ERASE_FLASH:
                    erase_application_area();
                    break;

                case CMD_WRITE_FLASH:
                    write_flash_handler();
                    break;

                case CMD_READ_FLASH:
                    read_flash_handler();
                    break;

                case CMD_VERIFY_FLASH:
                    verify_flash_handler();
                    break;

                case CMD_JUMP_APP:
                    bootloader_active = 0;
                    jump_to_application();
                    break;

                default:
                    SEND_STR("Unknown command. Use 1,2,4,5\r\n");
                    break;
            }
            if (actual_command != CMD_WRITE_FLASH &&
                actual_command != CMD_VERIFY_FLASH) {
                SEND_STR("> ");
            }
        }
    }
}

void send_version(void) {
    SEND_STR("Bootloader v1.0 (STM32F401RE)\r\n");
}

void erase_application_area(void) {
    if (FLASH_ErasePage(APPLICATION_START) == HAL_OK) {
        SEND_STR("Flash erased successfully!\r\n");
    } else {
        SEND_STR("Flash erase failed!\r\n");
    }
}

// Handle flashing writing
void write_flash_handler(void) {
    static uint8_t buffer[FLASH_WRITE_SIZE];
    uint32_t address = APPLICATION_START;
    uint32_t total_size = 0;
    uint8_t size_bytes[4];

    // Send ACK
    send_ack();

    // Receive file size (4 bytes - little endian)
    if (HAL_UART_Receive(&huart2, size_bytes, 4, 5000) != HAL_OK) {
        send_nack();  // Just send NACK, no text
        return;
    }

    // Convert bytes to 32-bit integer
    total_size = size_bytes[0] | (size_bytes[1] << 8) | (size_bytes[2] << 16) |
                 (size_bytes[3] << 24);

    // Send ACK for file size
    send_ack();

    // Calculate number of chunks
    uint32_t num_chunks =
        (total_size + FLASH_WRITE_SIZE - 1) / FLASH_WRITE_SIZE;

    for (uint32_t chunk = 0; chunk < num_chunks; chunk++) {
        uint32_t chunk_size = FLASH_WRITE_SIZE;

        // Last chunk might be smaller
        if (chunk == num_chunks - 1) {
            chunk_size = total_size - (chunk * FLASH_WRITE_SIZE);
        }

        // Receive data chunk
        if (HAL_UART_Receive(&huart2, buffer, chunk_size, 5000) != HAL_OK) {
            send_nack();
            return;
        }

        // Write to flash
        if (FLASH_Write(address, buffer, chunk_size) != HAL_OK) {
            send_nack();
            return;
        }

        address += chunk_size;
        send_ack();  // ACK after each successful chunk
    }

    // Final ACK to indicate complete success
    send_ack();
}

// Handle flash reading
void read_flash_handler(void) {
    uint32_t* word_ptr = (uint32_t*)APPLICATION_START;
    uint32_t word_count = 16;  // 64 bytes / 4 = 16 words

    // Clear input buffer
    uint8_t dummy;
    while (HAL_UART_Receive(&huart2, &dummy, 1, 100) == HAL_OK) {
    }

    for (uint32_t i = 0; i < word_count; i++) {
        uint32_t data = word_ptr[i];

        if (i % 4 == 0) {
            SEND_STR("\r\n0x");
            print_hex_32(APPLICATION_START + (i * 4));
            SEND_STR(": ");
        }

        print_hex_32(data);
        HAL_UART_Transmit(&huart2, (uint8_t*)" ", 1, 1000);
    }
    SEND_STR("\r\n\r\n");
}

// Verify flash content
void verify_flash_handler(void) {
    uint32_t address = APPLICATION_START;
    uint32_t total_size = 0;
    uint8_t size_bytes[4];
    uint8_t received_checksum, calculated_checksum;

    // Send ACK to indicate ready
    send_ack();

    // Receive file size (4 bytes - little endian)
    if (HAL_UART_Receive(&huart2, size_bytes, 4, 5000) != HAL_OK) {
        send_nack();
        return;
    }

    total_size = size_bytes[0] | (size_bytes[1] << 8) | (size_bytes[2] << 16) |
                 (size_bytes[3] << 24);

    // Send ACK for file size
    send_ack();

    // Receive checksum (1 byte)
    if (HAL_UART_Receive(&huart2, &received_checksum, 1, 5000) != HAL_OK) {
        send_nack();
        return;
    }

    // Calculate checksum of flashed firmware
    calculated_checksum = calculate_checksum((uint8_t*)address, total_size);

    if (received_checksum == calculated_checksum) {
        send_ack();  // Checksums match - verification passed
    } else {
        send_nack();  // Checksums don't match - verification failed
    }
}
