/**
  ******************************************************************************
  * @file    BenchSdFatBsp.h
  * @brief   BSP-style SD card API required by STM32duino FatFs.
  ******************************************************************************
  */

#ifndef BENCH_SD_FAT_BSP_H
#define BENCH_SD_FAT_BSP_H

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MSD_OK 0U
#define MSD_ERROR 1U

typedef HAL_SD_CardInfoTypeDef BSP_SD_CardInfo;

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  Initialize the SDMMC1-backed microSD block device.
  */
uint8_t BSP_SD_Init(void);

/**
  * @brief  Read one or more 512-byte blocks from microSD.
  */
uint8_t BSP_SD_ReadBlocks(uint32_t *pData, uint32_t ReadAddr, uint32_t NumOfBlocks, uint32_t Timeout);

/**
  * @brief  Write one or more 512-byte blocks to microSD.
  */
uint8_t BSP_SD_WriteBlocks(uint32_t *pData, uint32_t WriteAddr, uint32_t NumOfBlocks, uint32_t Timeout);

/**
  * @brief  Return the current SD card transfer state.
  */
uint8_t BSP_SD_GetCardState(void);

/**
  * @brief  Return SD device status using FatFs BSP convention.
  */
uint8_t BSP_SD_GetStatus(void);

/**
  * @brief  Fill card information structure from the HAL SD handle.
  */
void BSP_SD_GetCardInfo(BSP_SD_CardInfo *cardInfo);

#ifdef __cplusplus
}
#endif

#endif
