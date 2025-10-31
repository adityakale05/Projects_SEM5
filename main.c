/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : AD7730 SPI Communication & Continuous Read (Blocking Mode)
  ******************************************************************************
  * Author: Aditya Kale
  * Description:
  *   STM32 (Master) ↔ AD7730 (Slave) via SPI
  *   - Reset
  *   - Calibration
  *   - Continuous conversion
  *   - 24-bit ADC data read
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;

/* USER CODE BEGIN PV */
uint8_t txData[3];
uint8_t rxData[3];
uint32_t adcValue;
/* USER CODE END PV */

/* Function Prototypes -------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);

/* USER CODE BEGIN PFP */
void AD7730_Reset(void);
void AD7730_Write(uint8_t *data, uint16_t size);
void AD7730_Read(uint8_t *data, uint16_t size);
void AD7730_WaitForReady(void);
void AD7730_Init_Calibrate(void);
void AD7730_StartContinuous(void);
uint32_t AD7730_ReadData(void);
/* USER CODE END PFP */

/* USER CODE BEGIN 0 */
void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (HAL_RCC_GetHCLKFreq() / 1000000);
    while ((DWT->CYCCNT - start) < ticks);
}
/* USER CODE END 0 */

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_SPI1_Init();

  /* USER CODE BEGIN 2 */
  // Enable DWT counter for microsecond delay
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  HAL_GPIO_WritePin(RESET_GPIO_Port, RESET_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);

  AD7730_Reset();
  HAL_Delay(10);

  AD7730_Init_Calibrate();
  HAL_Delay(100);

  AD7730_StartContinuous();

  /* USER CODE END 2 */

  /* Infinite loop */
  while (1)
  {
    AD7730_WaitForReady();          // Wait for RDY low
    adcValue = AD7730_ReadData();   // Read 24-bit data
    HAL_Delay(10);
  }
}

/* System Clock Configuration */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
    Error_Handler();
}

/* SPI1 Initialization Function */
static void MX_SPI1_Init(void)
{
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;        // Master
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16; // Adjust if needed
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK) Error_Handler();
}

/* GPIO Initialization Function */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOB, RESET_Pin | CS_Pin, GPIO_PIN_RESET);

  GPIO_InitStruct.Pin = RESET_Pin | CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = RDY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(RDY_GPIO_Port, &GPIO_InitStruct);
}

/* --------------------- AD7730 FUNCTIONS ---------------------- */

void AD7730_Reset(void)
{
  // Hardware Reset Pin
  HAL_GPIO_WritePin(RESET_GPIO_Port, RESET_Pin, GPIO_PIN_RESET);
  HAL_Delay(10);
  HAL_GPIO_WritePin(RESET_GPIO_Port, RESET_Pin, GPIO_PIN_SET);
  HAL_Delay(10);

  // Software Reset via SPI (4 bytes of 0xFF)
  uint8_t resetBytes[4] = {0xFF, 0xFF, 0xFF, 0xFF};
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, resetBytes, 4, HAL_MAX_DELAY);
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);
}

void AD7730_Write(uint8_t *data, uint16_t size)
{
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, data, size, HAL_MAX_DELAY);
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);
}

void AD7730_Read(uint8_t *data, uint16_t size)
{
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_Receive(&hspi1, data, size, HAL_MAX_DELAY);
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);
}

void AD7730_WaitForReady(void)
{
  while (HAL_GPIO_ReadPin(RDY_GPIO_Port, RDY_Pin) == GPIO_PIN_SET);
}

void AD7730_Init_Calibrate(void)
{
  // Example: set communication register to write to mode register
  uint8_t modeWrite[2];
  modeWrite[0] = 0x10;   // Communication register: next access is Mode Register write
  modeWrite[1] = 0x40;   // Mode: internal zero-scale + full-scale calibration
  AD7730_Write(modeWrite, 2);
}

void AD7730_StartContinuous(void)
{
  uint8_t comm[1] = {0x58}; // Communication: continuous conversion read command
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, comm, 1, HAL_MAX_DELAY);
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);
}

uint32_t AD7730_ReadData(void)
{
  uint8_t comm = 0x38;  // Communication: read data register
  uint8_t data[3];

  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, &comm, 1, HAL_MAX_DELAY);
  HAL_SPI_Receive(&hspi1, data, 3, HAL_MAX_DELAY);
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);

  uint32_t value = ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
  return value;
}

/* ------------------------------------------------------------- */

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
    // Blink LED or debug here
  }
}
