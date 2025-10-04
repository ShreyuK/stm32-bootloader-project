#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "main.h"

// Command definitions
#define CMD_GET_VERSION     0x01  // Get Bootloader version
#define CMD_ERASE_FLASH     0x02  // Erase Flash
#define CMD_WRITE_FLASH     0x03  // Write firmware data
#define CMD_JUMP_APP        0x04  // Jump to application
#define CMD_READ_FLASH      0x05  // Read back firmware
#define CMD_VERIFY_FLASH    0x06  // Verify checksum

// Protocol constants
#define FLASH_WRITE_SIZE    256   // Data chunk size for writing
#define ACK_BYTE            0x79  // Acknowledge byte
#define NACK_BYTE           0x1F  // Not Acknowledge byte

// External variables
extern uint8_t bootloader_active;
extern UART_HandleTypeDef huart2;

// Function prototypes
void bootloader_mode(void);
void handle_commands(void);
void send_version(void);
void erase_application_area(void);
void jump_to_application(void);

// Flash programming functions
void write_flash_handler(void);
void read_flash_handler(void);
void verify_flash_handler(void);
uint8_t calculate_checksum(uint8_t *data, uint32_t size);

// Helper functions
void print_hex_32(uint32_t value);

#endif
