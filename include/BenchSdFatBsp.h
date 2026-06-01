#ifndef BENCH_SD_FAT_BSP_H
#define BENCH_SD_FAT_BSP_H

#include <stdint.h>

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MSD_OK 0U
#define MSD_ERROR 1U

typedef HAL_SD_CardInfoTypeDef BSP_SD_CardInfo;

uint8_t BSP_SD_Init(void);
uint8_t BSP_SD_ReadBlocks(uint32_t *pData, uint32_t ReadAddr, uint32_t NumOfBlocks, uint32_t Timeout);
uint8_t BSP_SD_WriteBlocks(uint32_t *pData, uint32_t WriteAddr, uint32_t NumOfBlocks, uint32_t Timeout);
uint8_t BSP_SD_GetCardState(void);
uint8_t BSP_SD_GetStatus(void);
void BSP_SD_GetCardInfo(BSP_SD_CardInfo *cardInfo);

#ifdef __cplusplus
}
#endif

#endif
