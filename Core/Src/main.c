/* USER CODE BEGIN Header */
/**
  **************************
  * @file           : main.c
  * @brief          : Main program body
  **************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  **************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "dma2d.h"
#include "fatfs.h"
#include "i2c.h"
#include "ltdc.h"
#include "rtc.h"
#include "sdmmc.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"
#include "fmc.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "weather_data.h"
#include "state_machine.h"
#include "capteur_I2C.h"
#include "data_conversion.h"

#ifdef __GNUC__
/* With GCC, small printf (option LD Linker->Libraries->Small printf
   set to 'Yes') calls __io_putchar() */
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#else
#define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
#endif /* __GNUC__ */
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_DMA2D_Init();
  MX_FMC_Init();
  MX_I2C1_Init();
  MX_LTDC_Init();
  MX_USART1_UART_Init();
  MX_ADC3_Init();
  MX_I2C3_Init();
  MX_RTC_Init();
  MX_SDMMC1_SD_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_TIM6_Init();
  MX_TIM7_Init();
  MX_FATFS_Init();
  /* USER CODE BEGIN 2 */
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    StateMachine_Run();
    /* USER CODE END 3 */
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 12;
  RCC_OscInitStruct.PLL.PLLN = 192;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 8;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Activate the Over-Drive mode
  */
  if (HAL_PWREx_EnableOverDrive() != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_6) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

PUTCHAR_PROTOTYPE
{
  /* Place your implementation of fputc here */
  /* e.g. write a character to the USART1 and Loop until the end of transmission */
  HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, 100);
  return ch;
}

/**
 * @brief  Callback HAL TIM Input Capture
 * @note   TIM1: Anémomètre → NB_Speed
 *         TIM3: Pluviomètre → NB_Pluie
 */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim) {
  if (htim->Instance == TIM1) {
    /* Anémomètre - chaque impulsion = une rotation */
    NB_Speed++;
    
    /* Affichage détaillé à chaque clic */
    float speed_kmh = Fct_Conversion_Speed(NB_Speed);
    uint32_t capture_value = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);
    
    printf("\r\n=== ANEMOMETRE - CLIC DETECTE ===\r\n");
    printf("  Compteur total: %lu clics\r\n", NB_Speed);
    printf("  Vitesse estimee: %.2f km/h\r\n", speed_kmh);
    printf("  Valeur capture TIM1: %lu\r\n", capture_value);
    printf("  Temps depuis demarrage: %lu ms\r\n", HAL_GetTick());
    printf("===================================\r\n\r\n");
  }
  else if (htim->Instance == TIM3) {
    /* Pluviomètre - chaque impulsion = un basculement = 0.2794 mm */
    NB_Pluie++;
    
    /* Lire l'état actuel de PB4 pour vérification */
    GPIO_PinState pin_state = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4);
    
    /* Affichage détaillé à chaque clic */
    float rain_mm = Fct_Conversion_Pluie(NB_Pluie);
    uint32_t capture_value = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);
    
    printf("\r\n=== PLUVIOMETRE - CLIC DETECTE ===\r\n");
    printf("  Compteur total: %lu clics\r\n", NB_Pluie);
    printf("  Pluie cumulee: %.2f mm\r\n", rain_mm);
    printf("  Valeur capture TIM3: %lu\r\n", capture_value);
    printf("  Etat PB4 actuel: %s\r\n", 
           (pin_state == GPIO_PIN_SET) ? "HIGH (3.3V)" : "LOW (0V)");
    printf("  Temps depuis demarrage: %lu ms\r\n", HAL_GetTick());
    printf("  Status TIM3: 0x%08lX\r\n", htim->Instance->SR);
    printf("=====================================\r\n\r\n");
  }
}

/**
 * @brief  Callback HAL TIM Period Elapsed (pour TIM6 et TIM7)
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
  if (htim->Instance == TIM6) {
    /* Timer 10s - Lecture I2C */
    Flag_T6_I2C = 1;
  }
  else if (htim->Instance == TIM7) {
    /* Timer 30s - Timeout écran */
    Flag_T7_30s = 1;
  }
}

/**
 * @brief  Callback HAL I2C - Fin de transmission DMA
 */
void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance == I2C1) {
        I2C_DMA_Sync_t *sync = CapteurI2C_GetDMASync();
        sync->complete = 1;
        sync->status = HAL_OK;
        /* Debug: callback TX appelé - DMA transfert terminé */
    }
}

/**
 * @brief  Callback HAL I2C - Fin de réception DMA
 */
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance == I2C1) {
        I2C_DMA_Sync_t *sync = CapteurI2C_GetDMASync();
        sync->complete = 1;
        sync->status = HAL_OK;
        /* Debug: callback RX appelé - DMA réception terminée */
    }
}

/**
 * @brief  Callback HAL I2C - Erreur DMA
 */
void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance == I2C1) {
        I2C_DMA_Sync_t *sync = CapteurI2C_GetDMASync();
        sync->complete = 1;
        sync->status = HAL_ERROR;
        /* Debug: callback ERROR appelé - Erreur I2C DMA détectée */
    }
}

/**
 * @brief  Callback HAL RTC - Réveil périodique (toutes les heures)
 * @note   COMPLETEMENT DESACTIVE: 
 *         - L'interruption RTC est désactivée au niveau NVIC dans State_Init()
 *         - Le handler d'interruption ne appelle pas ce callback (stm32f7xx_it.c)
 *         - La sauvegarde SD est déclenchée uniquement par le bouton "Sauvegarde" de l'écran tactile
 *         
 *         Pour tester la carte SD, on utilise le bouton car :
 *         - Pas de pile de backup pour le RTC (date/heure non persistante)
 *         - Évite d'attendre 24h pour tester la sauvegarde automatique
 *         
 *         Pour réactiver une sauvegarde automatique toutes les 24h :
 *         1. Réactiver l'interruption RTC dans State_Init() : HAL_NVIC_EnableIRQ(RTC_WKUP_IRQn)
 *         2. Décommenter HAL_RTCEx_WakeUpTimerIRQHandler() dans stm32f7xx_it.c
 *         3. Configurer WakeUpCounter correctement dans rtc.c (ex: 3599 pour 1h)
 *         4. Décommenter le code ci-dessous
 */
/*
void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *hrtc)
{
    extern volatile uint8_t rtc_hour_counter;
    extern volatile uint8_t Flag_RTC_Store;
    
    rtc_hour_counter++;
    
    if (rtc_hour_counter >= 24) {
        rtc_hour_counter = 0;
        Flag_RTC_Store = 1;
        printf("RTC: Sauvegarde SD automatique declenchee (24h atteint)\r\n");
    } else {
        printf("RTC: Compteur heure = %d/24\r\n", rtc_hour_counter);
    }
}
*/

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
