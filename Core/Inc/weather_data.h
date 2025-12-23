/**
 ******************************************************************************
 * @file    weather_data.h
 * @brief   Définitions des variables globales, flags et structures de données météo
 * @note    Ce module centralise toutes les données météo et les flags d'interruption
 *          utilisés par la machine d'état pour gérer les événements.
 *          
 *          Mapping des interruptions vers flags :
 *          - TIM6 (10s)    → Flag_T6_I2C    : Acquisition périodique capteurs I2C
 *          - TIM1 (IC)     → Flag_T1_Speed  : Nouvelle impulsion anémomètre détectée
 *          - TIM3 (IC)     → Flag_T3_Rain   : Nouveau basculement pluviomètre détecté
 *          - TIM7 (30s)    → Flag_T7_30s    : Timeout écran (mise en veille)
 *          - RTC (24h)     → Flag_RTC_Store : Déclenchement sauvegarde SD (manuel)
 *          - Button (EXTI) → Flag_Button    : Appui sur le bouton utilisateur
 *          - Touch (EXTI)  → Flag_Touch     : Appui sur l'écran tactile
 ******************************************************************************
 */

#ifndef __WEATHER_DATA_H
#define __WEATHER_DATA_H

#include "stm32f7xx_hal.h"

/* ============================================================================
 * FLAGS D'INTERRUPTION
 * ============================================================================ */

/* Flag déclenché par TIM6 toutes les 10s pour l'acquisition I2C */
extern volatile uint8_t Flag_T6_I2C;

/* Flag déclenché par TIM1 (Input Capture) quand une impulsion anémomètre est détectée */
extern volatile uint8_t Flag_T1_Speed;

/* Flag déclenché par TIM3 (Input Capture) quand un basculement pluviomètre est détecté */
extern volatile uint8_t Flag_T3_Rain;

/* Flag déclenché par TIM7 après 30s d'inactivité (timeout écran) */
extern volatile uint8_t Flag_T7_30s;

/* Flag déclenché manuellement via le bouton "Sauvegarde" de l'IHM */
extern volatile uint8_t Flag_RTC_Store;

/* Compteur logiciel pour compter les heures (RTC déclenche toutes les heures) */
extern volatile uint8_t rtc_hour_counter;

/* Flag déclenché par EXTI lors d'un appui sur le bouton utilisateur */
extern volatile uint8_t Flag_Button;

/* Flag déclenché par EXTI lors d'un appui sur l'écran tactile */
extern volatile uint8_t Flag_Touch;

/* ============================================================================
 * COMPTEURS INPUT CAPTURE
 * ============================================================================ */

/* Compteur d'impulsions de l'anémomètre (incrémenté dans le callback TIM1) */
extern volatile uint32_t NB_Speed;

/* Compteur de basculements du pluviomètre (incrémenté dans le callback TIM3) */
extern volatile uint32_t NB_Pluie;

/* ============================================================================
 * STRUCTURE DE DONNÉES MÉTÉO
 * ============================================================================ */

/**
 * @brief  Structure contenant une mesure complète de la station météo
 * @note   Cette structure regroupe toutes les données d'une mesure :
 *          - Horodatage (date et heure)
 *          - Données des capteurs I2C (température, humidité, pression)
 *          - Données des capteurs Sparkfun (vent, pluie)
 *          - Flag de validité pour indiquer si la mesure est exploitable
 */
typedef struct {
    /* Horodatage de la mesure */
    RTC_TimeTypeDef time;  /* Heure (heures, minutes, secondes) */
    RTC_DateTypeDef date;  /* Date (jour, mois, année) */
    
    /* Données des capteurs I2C (HTS221 : temp/hum, LPS22HH : pression) */
    float temperature;       /* Température en degrés Celsius (°C) */
    float humidity;          /* Humidité relative en pourcentage (%) */
    float pressure;          /* Pression atmosphérique en hectopascals (hPa) */
    
    /* Données des capteurs Sparkfun Weather Meters */
    float wind_speed;        /* Vitesse du vent en kilomètres par heure (km/h) */
    uint16_t wind_direction; /* Direction du vent en degrés (0-359, 0=Nord) */
    float rainfall;          /* Quantité de pluie en millimètres (mm) */
    
    /* Flag de validité de la mesure (1 = valide, 0 = invalide) */
    uint8_t data_valid;
} WeatherData_t;

/* ============================================================================
 * VARIABLES GLOBALES
 * ============================================================================ */

/* Mesure courante (mise à jour après chaque acquisition) */
extern volatile WeatherData_t current_measurement;

/* Buffer circulaire pour l'historique des mesures (12h = 144 mesures à 10s d'intervalle) */
extern WeatherData_t measurement_buffer[144];  /* Tableau de 144 mesures */
extern uint16_t measurement_index;              /* Index courant dans le buffer (0-143) */
extern uint16_t measurement_count;              /* Nombre total de mesures valides dans le buffer */

/* État de veille de l'écran (0 = actif, 1 = en veille) */
extern volatile uint8_t system_sleeping;

/* ============================================================================
 * FONCTIONS
 * ============================================================================ */

/**
 * @brief  Initialise toutes les variables globales à zéro
 * @note   Remet à zéro :
 *          - Les compteurs (NB_Speed, NB_Pluie)
 *          - Tous les flags d'interruption
 *          - La mesure courante
 *          - L'état de veille (system_sleeping = 0)
 *          Cette fonction est appelée au démarrage dans State_Init().
 */
void WeatherData_Init(void);

/**
 * @brief  Réinitialise tous les flags d'interruption à zéro
 * @note   Remet à 0 tous les flags : Flag_T6_I2C, Flag_T1_Speed, Flag_T3_Rain,
 *          Flag_T7_30s, Flag_RTC_Store, Flag_Button, Flag_Touch, rtc_hour_counter
 */
void WeatherData_ClearFlags(void);

/**
 * @brief  Ajoute la mesure courante au buffer circulaire d'historique
 * @note   Copie current_measurement dans measurement_buffer[measurement_index]
 *          et incrémente l'index (avec gestion du buffer circulaire).
 *          Ne fait rien si data_valid = 0.
 *          
 *          Le buffer peut contenir jusqu'à 144 mesures (12h à 10s d'intervalle).
 */
void WeatherData_AddToBuffer(void);

/**
 * @brief  Récupère un pointeur vers la dernière mesure valide du buffer
 * @retval Pointeur vers WeatherData_t si une mesure existe, NULL sinon
 * @note   Retourne la mesure la plus récente du buffer circulaire.
 *          Utilisée par Print_Log() et Affichage_LCD() pour afficher les données.
 */
const WeatherData_t* WeatherData_GetLast(void);

/**
 * @brief  Réinitialise complètement le buffer de mesures
 * @note   Remet à zéro le buffer, les index et les compteurs.
 *          À appeler après une sauvegarde réussie pour libérer l'espace
 *          et permettre de nouvelles mesures.
 */
void WeatherData_ResetBuffer(void);

#endif /* __WEATHER_DATA_H */

