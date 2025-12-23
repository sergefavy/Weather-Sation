/**
 ******************************************************************************
 * @file    data_conversion.h
 * @brief   Fonctions de conversion des données brutes vers valeurs physiques
 * @note    Ce module convertit les données brutes des capteurs en valeurs
 *          physiques exploitables (température en °C, vitesse en km/h, etc.).
 *          
 *          Flux de données :
 *          - ADC (girouette)  → Fct_Conversion_ADC → Direction vent (wind_dir_t)
 *          - I2C (HTS221/LPS22HH) → Fct_Conversion_I2C → Temp/Hum/Pres (°C, %, hPa)
 *          - TIM1 (anémomètre) → Fct_Conversion_Speed → Vitesse vent (km/h)
 *          - TIM3 (pluviomètre) → Fct_Conversion_Pluie → Pluie (mm)
 ******************************************************************************
 */

#ifndef __DATA_CONVERSION_H
#define __DATA_CONVERSION_H

#include "weather_data.h"
#include "wind_dir.h"
#include "capteur_I2C.h"

/**
 * @brief  Convertit une valeur ADC brute en direction du vent
 * @param  adc_raw Valeur ADC brute (0-4095 pour un ADC 12 bits)
 * @retval Direction du vent sous forme d'énumération (wind_dir_t)
 * @note   Conversion en 2 étapes :
 *          1. ADC brut → tension (0-3.3V)
 *          2. Tension → direction (N, NE, E, SE, S, SW, W, NW)
 */
wind_dir_t Fct_Conversion_ADC(uint32_t adc_raw);

/**
 * @brief  Convertit les données brutes I2C en valeurs physiques
 * @param  raw_data     Pointeur vers les données brutes des capteurs I2C
 * @param  weather_data Pointeur vers la structure WeatherData_t à remplir
 * @note   Copie les valeurs déjà converties par les drivers :
 *          - temperature_hts → temperature (°C)
 *          - humidity → humidity (%)
 *          - pressure → pressure (hPa)
 *          Vérifie que les pointeurs ne sont pas NULL avant traitement.
 */
void Fct_Conversion_I2C(const CapteurI2C_Data_t *raw_data, WeatherData_t *weather_data);

/**
 * @brief  Convertit le nombre d'impulsions en vitesse du vent
 * @param  nb_speed Nombre d'impulsions comptées sur une période de 10 secondes
 * @retval Vitesse du vent en kilomètres par heure (km/h)
 * @note   Formule de conversion :
 *          - Fréquence (Hz) = nb_speed / 10.0
 *          - Vitesse (km/h) = Fréquence × 2.4
 *          
 *          Coefficient 2.4 km/h par Hz selon la documentation Sparkfun Weather Meter.
 */
float Fct_Conversion_Speed(uint32_t nb_speed);

/**
 * @brief  Convertit le nombre de basculements en quantité de pluie
 * @param  nb_pluie Nombre de basculements du pluviomètre
 * @retval Quantité de pluie en millimètres (mm)
 * @note   Formule de conversion :
 *          - Pluie (mm) = nb_pluie × 0.2794
 *          
 *          Coefficient 0.2794 mm par basculement selon la documentation
 *          Sparkfun Weather Meter (0.011 pouces = 0.2794 mm).
 */
float Fct_Conversion_Pluie(uint32_t nb_pluie);

#endif /* __DATA_CONVERSION_H */

