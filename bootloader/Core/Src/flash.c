#include "flash.h"

// Erase one page (16KB) of flash memory
HAL_StatusTypeDef FLASH_ErasePage(uint32_t pageAddress)
{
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
HAL_StatusTypeDef FLASH_Write(uint32_t address, uint8_t *data, uint32_t size)
{
    HAL_StatusTypeDef status = HAL_OK;

    // Convert byte pointer to word pointer (flash writes 4 bytes at a time)
    uint32_t *wordData = (uint32_t*)data;
    uint32_t wordCount = (size + 3) / 4;  // Round up to nearest 4 bytes

    // Unlock flash
    HAL_FLASH_Unlock();

    // Write each 4-byte word
    for (uint32_t i = 0; i < wordCount; i++)
    {
        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                                 address + (i * 4),
                                 wordData[i]);
        if (status != HAL_OK) break;
    }

    // Lock flash
    HAL_FLASH_Lock();

    return status;
}
