#ifndef FLASH_H
#define FLASH_H

#include "stm32f4xx_hal.h"

// Memory addresses
#define BOOTLOADER_START    0x08000000  // Where bootloader lives
#define APPLICATION_START   0x08004000  // Where main program starts
#define FLASH_PAGE_SIZE     16384       // 16KB pages

// Function to erase flash memory
HAL_StatusTypeDef FLASH_ErasePage(uint32_t pageAddress);

// Function to write to flash
HAL_StatusTypeDef FLASH_Write(uint32_t address, uint8_t *data, uint32_t size);

#endif
