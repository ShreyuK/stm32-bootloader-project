#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "main.h"

// Command definitions
#define CMD_GET_VERSION     0x01
#define CMD_ERASE_FLASH     0x02
#define CMD_JUMP_APP        0x04

// External variables
extern uint8_t bootloader_active;
extern UART_HandleTypeDef huart2;

// Function prototypes
void bootloader_mode(void);
void handle_commands(void);
void send_version(void);
void erase_application_area(void);
void jump_to_application(void);

#endif
