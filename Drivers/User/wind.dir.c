/**
 ******************************************************************************
 * @file    wind.dir.c
 * @brief   Implémentation du driver pour la girouette Sparkfun Weather Meters
 * @note    Ce module gère la lecture et la conversion de la direction du vent
 *          depuis la girouette connectée à l'ADC3.
 ******************************************************************************
 */

#include "wind_dir.h"

/**
 * @brief  Lit la valeur brute de l'ADC pour la girouette
 * @param  hadc Pointeur vers le handle ADC (ADC3)
 * @retval Valeur ADC brute (0-4095 pour un ADC 12 bits)
 * @note   Démarre une conversion ADC, attend la fin en mode polling,
 *          lit la valeur, puis arrête l'ADC.
 */
uint32_t WindDir_ReadRaw(ADC_HandleTypeDef *hadc)
{
    HAL_ADC_Start(hadc);
    HAL_ADC_PollForConversion(hadc, HAL_MAX_DELAY);
    uint32_t value = HAL_ADC_GetValue(hadc);
    HAL_ADC_Stop(hadc);
    return value;
}

/**
 * @brief  Convertit une valeur ADC brute en tension
 * @param  raw Valeur ADC brute (0-4095)
 * @retval Tension en Volts (0.0-3.3V)
 * @note   Formule : tension = (raw × 3.3) / 4095
 *          Référence ADC standard STM32 : 3.3V
 *          
 *          Exemples :
 *          - raw = 2479 → (2479 × 3.3) / 4095 = 1.995V
 *          - raw = 2048 → (2048 × 3.3) / 4095 = 1.65V
 */
float WindDir_RawToVoltage(uint32_t raw)
{
    /* ADC 12-bit (0-4095) vers tension (0-3.3V) */
    /* Référence ADC standard STM32: 3.3V */
    return (raw * 3.3f) / 4095.0f;
}

/**
 * @brief  Détermine la direction du vent à partir de la tension
 * @param  voltage Tension de la girouette en Volts (0.0-3.3V)
 * @retval Direction du vent (wind_dir_t)
 * @note   Utilise des seuils de tension pour déterminer la direction parmi 8 possibilités.
 *          
 *          Seuils (référence STM32 3.3V, convertis depuis Sparkfun 5V) :
 *          - N  : < 0.20V    (Nord, 0°)
 *          - NE : 0.20-0.42V (Nord-Est, 45°)
 *          - E  : 0.42-0.62V (Est, 90°)
 *          - SE : 0.62-0.83V (Sud-Est, 135°)
 *          - S  : 0.83-1.04V (Sud, 180°)
 *          - SW : 1.04-1.25V (Sud-Ouest, 225°)
 *          - W  : 1.25-1.46V (Ouest, 270°)
 *          - NW : > 1.46V    (Nord-Ouest, 315°)
 *          
 *          Conversion depuis référence Sparkfun (5V) : seuils × (3.3 / 5.0) = seuils × 0.66
 */
wind_dir_t WindDir_GetDirection(float voltage)
{
    /* Seuils officiels Sparkfun convertis pour référence 3.3V */
    if (voltage < 0.20f) return WIND_N;
    else if (voltage < 0.42f) return WIND_NE;
    else if (voltage < 0.62f) return WIND_E;
    else if (voltage < 0.83f) return WIND_SE;
    else if (voltage < 1.04f) return WIND_S;
    else if (voltage < 1.25f) return WIND_SW;
    else if (voltage < 1.46f) return WIND_W;
    else return WIND_NW;
}

/**
 * @brief  Convertit une direction du vent en chaîne de caractères
 * @param  dir Direction du vent (wind_dir_t)
 * @retval Pointeur vers une chaîne constante ("N", "NE", "E", "SE", "S", "SW", "W", "NW")
 * @note   Retourne "?" si la direction n'est pas reconnue.
 *          Utilisée pour l'affichage sur LCD et l'UART.
 */
const char* WindDir_ToString(wind_dir_t dir)
{
    switch (dir)
    {
        case WIND_N:  return "N";
        case WIND_NE: return "NE";
        case WIND_E:  return "E";
        case WIND_SE: return "SE";
        case WIND_S:  return "S";
        case WIND_SW: return "SW";
        case WIND_W:  return "W";
        case WIND_NW: return "NW";
        default: return "?";
    }
}
