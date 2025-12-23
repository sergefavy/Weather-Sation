/**
 ******************************************************************************
 * @file    data_conversion.c
 * @brief   Implémentation des fonctions de conversion des données brutes
 * @note    Ce module convertit les données brutes des capteurs en valeurs
 *          physiques exploitables avec les bonnes unités.
 ******************************************************************************
 */

#include "data_conversion.h"
#include <math.h>

/**
 * @brief  Convertit une valeur ADC brute en direction du vent
 * @param  adc_raw Valeur ADC brute (0-4095 pour un ADC 12 bits)
 * @retval Direction du vent sous forme d'énumération (wind_dir_t)
 * @note   Conversion en 2 étapes :
 *          1. ADC brut → tension (0-3.3V) via WindDir_RawToVoltage()
 *          2. Tension → direction (N, NE, E, SE, S, SW, W, NW) via WindDir_GetDirection()
 */
wind_dir_t Fct_Conversion_ADC(uint32_t adc_raw)
{
    /* Étape 1 : Conversion ADC brut → tension (0-3.3V) */
    float voltage = WindDir_RawToVoltage(adc_raw);
    
    /* Étape 2 : Conversion tension → direction du vent */
    return WindDir_GetDirection(voltage);
}

/**
 * @brief  Convertit les données brutes I2C en valeurs physiques
 * @param  raw_data     Pointeur vers les données brutes des capteurs I2C
 * @param  weather_data Pointeur vers la structure WeatherData_t à remplir
 * @note   Les valeurs sont déjà converties par les drivers I2C (HTS221/LPS22HH).
 *          Cette fonction copie simplement les valeurs dans la structure WeatherData_t.
 *          
 *          Vérifie que les pointeurs ne sont pas NULL avant traitement.
 */
void Fct_Conversion_I2C(const CapteurI2C_Data_t *raw_data, WeatherData_t *weather_data)
{
    /* Vérification de sécurité : pointeurs non NULL */
    if (raw_data == NULL || weather_data == NULL) {
        return;
    }
    
    /* Copie des valeurs déjà converties par les drivers */
    weather_data->temperature = raw_data->temperature_hts;  /* Température en °C */
    weather_data->humidity = raw_data->humidity;            /* Humidité en % */
    weather_data->pressure = raw_data->pressure;            /* Pression en hPa */
}

/**
 * @brief  Convertit le nombre d'impulsions en vitesse du vent
 * @param  nb_speed Nombre d'impulsions comptées sur une période de 10 secondes
 * @retval Vitesse du vent en kilomètres par heure (km/h)
 * @note   Formule de conversion :
 *          - Fréquence (Hz) = nb_speed / 10.0 (nombre d'impulsions par seconde)
 *          - Vitesse (km/h) = Fréquence × 2.4
 *          
 *          Coefficient 2.4 km/h par Hz selon la documentation Sparkfun Weather Meter.
 *          Le compteur nb_speed est remis à zéro après chaque lecture.
 */
float Fct_Conversion_Speed(uint32_t nb_speed)
{
    /* Calcul de la fréquence : nombre d'impulsions par seconde */
    float frequency = (float)nb_speed / 10.0f;  /* Hz sur une période de 10s */
    
    /* Conversion fréquence → vitesse (km/h) */
    return frequency * 2.4f;  /* 2.4 km/h par Hz */
}

/**
 * @brief  Convertit le nombre de basculements en quantité de pluie
 * @param  nb_pluie Nombre de basculements du pluviomètre
 * @retval Quantité de pluie en millimètres (mm)
 * @note   Formule de conversion :
 *          - Pluie (mm) = nb_pluie × 0.2794
 *          
 *          Coefficient 0.2794 mm par basculement selon la documentation
 *          Sparkfun Weather Meter (0.011 pouces = 0.2794 mm).
 *          Le compteur nb_pluie est remis à zéro après chaque lecture.
 */
float Fct_Conversion_Pluie(uint32_t nb_pluie)
{
    /* Conversion basculements → millimètres */
    return (float)nb_pluie * 0.2794f;  /* 0.2794 mm par basculement */
}

