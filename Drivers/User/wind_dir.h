/**
 ******************************************************************************
 * @file    wind_dir.h
 * @brief   Driver pour la girouette Sparkfun Weather Meters (direction du vent)
 * @note    La girouette utilise un diviseur de tension avec résistances.
 *          La tension de sortie (0-3.3V) indique la direction du vent parmi 8 directions.
 *          
 *          Principe de fonctionnement :
 *          1. Lecture ADC brute (0-4095 pour ADC 12 bits)
 *          2. Conversion ADC → tension (0-3.3V)
 *          3. Conversion tension → direction (8 directions selon seuils)
 ******************************************************************************
 */

#ifndef __WIND_DIR_H
#define __WIND_DIR_H

#include "stm32f7xx_hal.h"

/**
 * @brief  Énumération des 8 directions du vent possibles
 */
typedef enum {
    WIND_N,   /* Nord (0°) */
    WIND_NE,  /* Nord-Est (45°) */
    WIND_E,   /* Est (90°) */
    WIND_SE,  /* Sud-Est (135°) */
    WIND_S,   /* Sud (180°) */
    WIND_SW,  /* Sud-Ouest (225°) */
    WIND_W,   /* Ouest (270°) */
    WIND_NW   /* Nord-Ouest (315°) */
} wind_dir_t;

/**
 * @brief  Lit la valeur brute de l'ADC pour la girouette
 * @param  hadc Pointeur vers le handle ADC (ADC3)
 * @retval Valeur ADC brute (0-4095 pour un ADC 12 bits)
 * @note   Démarre une conversion ADC, attend la fin, lit la valeur, puis arrête l'ADC.
 *          Utilise le mode polling (HAL_ADC_PollForConversion).
 */
uint32_t WindDir_ReadRaw(ADC_HandleTypeDef *hadc);

/**
 * @brief  Convertit une valeur ADC brute en tension
 * @param  raw Valeur ADC brute (0-4095)
 * @retval Tension en Volts (0.0-3.3V)
 * @note   Formule : tension = (raw × 3.3) / 4095
 *          Référence ADC standard STM32 : 3.3V
 */
float WindDir_RawToVoltage(uint32_t raw);

/**
 * @brief  Détermine la direction du vent à partir de la tension
 * @param  voltage Tension de la girouette en Volts (0.0-3.3V)
 * @retval Direction du vent (wind_dir_t)
 * @note   Utilise des seuils de tension pour déterminer la direction :
 *          - N  : < 0.20V
 *          - NE : 0.20-0.42V
 *          - E  : 0.42-0.62V
 *          - SE : 0.62-0.83V
 *          - S  : 0.83-1.04V
 *          - SW : 1.04-1.25V
 *          - W  : 1.25-1.46V
 *          - NW : > 1.46V
 *          
 *          Seuils convertis depuis la documentation Sparkfun (référence 5V)
 *          vers la référence STM32 (3.3V).
 */
wind_dir_t WindDir_GetDirection(float voltage);

/**
 * @brief  Convertit une direction du vent en chaîne de caractères
 * @param  dir Direction du vent (wind_dir_t)
 * @retval Pointeur vers une chaîne constante ("N", "NE", "E", "SE", "S", "SW", "W", "NW")
 * @note   Retourne "?" si la direction n'est pas reconnue.
 */
const char* WindDir_ToString(wind_dir_t dir);

#endif /* __WIND_DIR_H */
