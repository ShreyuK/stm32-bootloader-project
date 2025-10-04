#include "flash.h"

// Erase one page (16KB) of flash memory
HAL_StatusTypeDef FLASH_ErasePage(uint32_t pageAddress) {
    HAL_StatusTypeDef status;
    FLASH_EraseInitTypeDef eraseInit;
    uint32_t pageError;

    // Calculate which page to erase
    uint32_t pageNumber = (pageAddress - BOOTLOADER_START) / FLASH_PAGE_SIZE;

    // Unlock the flash memory
    HAL_FLASH_Unlock();

    // Setup erase parameters
    eraseInit.TypeErase = FLASH_TYPEERASE_SECTORS;
    eraseInit.Sector = pageNumber;
    eraseInit.NbSectors = 1;
    eraseInit.VoltageRange = FLASH_VOLTAGE_RANGE_3;

    // Do the actual erase
    status = HAL_FLASHEx_Erase(&eraseInit, &pageError);

    // Lock the flash memory
    HAL_FLASH_Lock();

    return status;
}

// Write data to flash memory
HAL_StatusTypeDef FLASH_Write(uint32_t address, uint8_t* data, uint32_t size) {
    HAL_StatusTypeDef status = HAL_OK;
    uint32_t words_to_write = size / 4;
    uint32_t* word_data = (uint32_t*)data;

    HAL_FLASH_Unlock();

    // Write complete words
    for (uint32_t i = 0; i < words_to_write && status == HAL_OK; i++) {
        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address + (i * 4),
                                   word_data[i]);
    }

    // Write remaining bytes (if any)
    uint32_t bytes_written = words_to_write * 4;
    if (status == HAL_OK && bytes_written < size) {
        uint32_t remaining_bytes = size - bytes_written;
        uint32_t last_word = 0;

        // Read existing word from flash
        last_word = *(volatile uint32_t*)(address + bytes_written);

        // Modify only the required bytes
        uint8_t* last_word_bytes = (uint8_t*)&last_word;
        for (uint32_t i = 0; i < remaining_bytes; i++) {
            last_word_bytes[i] = data[bytes_written + i];
        }

        // Write the modified word back
        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                                   address + bytes_written, last_word);
    }

    // Lock flash
    HAL_FLASH_Lock();

    return status;
}
