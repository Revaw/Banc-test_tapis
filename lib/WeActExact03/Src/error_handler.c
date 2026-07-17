#include "main.h"

#ifdef Error_Handler
#undef Error_Handler
#endif

void _Error_Handler(const char *file, int line)
{
  (void)file;
  (void)line;

  while (1)
  {
    HAL_GPIO_TogglePin(E3_GPIO_Port, E3_Pin);
    HAL_Delay(200);
  }
}

void Error_Handler(void)
{
  _Error_Handler(__FILE__, __LINE__);
}
