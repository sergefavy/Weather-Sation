/**
 ******************************************************************************
 * @file    weather_data.c
 * @brief   Implémentation des variables globales et fonctions de gestion des données météo
 * @note    Ce module définit et gère :
 *          - Les flags d'interruption (définis dans les callbacks)
 *          - Les compteurs d'impulsions (incrémentés dans les callbacks)
 *          - La mesure courante (mise à jour après chaque acquisition)
 *          - Le buffer circulaire d'historique (144 mesures = 12h)
 ******************************************************************************
 */

#include "weather_data.h"
#include <string.h>

/* ============================================================================
 * FLAGS D'INTERRUPTION
 * ============================================================================ */

/* Flag déclenché par TIM6 toutes les 10s pour l'acquisition I2C */
volatile uint8_t Flag_T6_I2C = 0;

/* Flag déclenché par TIM1 (Input Capture) quand une impulsion anémomètre est détectée */
volatile uint8_t Flag_T1_Speed = 0;

/* Flag déclenché par TIM3 (Input Capture) quand un basculement pluviomètre est détecté */
volatile uint8_t Flag_T3_Rain = 0;

/* Flag déclenché par TIM7 après 30s d'inactivité (timeout écran) */
volatile uint8_t Flag_T7_30s = 0;

/* Flag déclenché manuellement via le bouton "Sauvegarde" de l'IHM */
volatile uint8_t Flag_RTC_Store = 0;

/* Compteur logiciel pour compter les heures (RTC déclenche toutes les heures) */
volatile uint8_t rtc_hour_counter = 0;

/* Flag déclenché par EXTI lors d'un appui sur le bouton utilisateur */
volatile uint8_t Flag_Button = 0;

/* Flag déclenché par EXTI lors d'un appui sur l'écran tactile */
volatile uint8_t Flag_Touch = 0;

/* ============================================================================
 * COMPTEURS INPUT CAPTURE
 * ============================================================================ */

/* Compteur d'impulsions de l'anémomètre (incrémenté dans le callback TIM1) */
volatile uint32_t NB_Speed = 0;

/* Compteur de basculements du pluviomètre (incrémenté dans le callback TIM3) */
volatile uint32_t NB_Pluie = 0;

/* ============================================================================
 * DONNÉES MÉTÉO
 * ============================================================================ */

/* Mesure courante (mise à jour après chaque acquisition, puis copiée dans le buffer) */
volatile WeatherData_t current_measurement = {0};

/* Buffer circulaire pour l'historique des mesures */
/* Capacité : 144 mesures = 12h à raison d'une mesure toutes les 10s */
WeatherData_t measurement_buffer[144] = {0};  /* Tableau de 144 mesures */
uint16_t measurement_index = 0;                /* Index courant (0-143, géré en circulaire) */
uint16_t measurement_count = 0;                /* Nombre de mesures valides dans le buffer */

/* État de veille de l'écran (0 = actif, 1 = en veille) */
volatile uint8_t system_sleeping = 0;

/* ============================================================================
 * FONCTIONS
 * ============================================================================ */

/**
 * @brief  Initialise toutes les variables globales à zéro
 * @note   Remet à zéro :
 *          - Les compteurs (NB_Speed, NB_Pluie)
 *          - Tous les flags d'interruption (via WeatherData_ClearFlags)
 *          - La mesure courante (current_measurement)
 *          - L'état de veille (system_sleeping = 0)
 *          Cette fonction est appelée au démarrage dans State_Init().
 */
void WeatherData_Init(void)
{
    /* Réinitialiser les compteurs d'impulsions */
    NB_Speed = 0;
    NB_Pluie = 0;
    
    /* Réinitialiser tous les flags d'interruption */
    WeatherData_ClearFlags();
    
    /* Réinitialiser la mesure courante */
    memset((void*)&current_measurement, 0, sizeof(WeatherData_t));
    
    /* Système actif (écran allumé) */
    system_sleeping = 0;
}

/**
 * @brief  Réinitialise tous les flags d'interruption à zéro
 * @note   Remet à 0 tous les flags utilisés par la machine d'état :
 *          - Flags des timers (T6_I2C, T1_Speed, T3_Rain, T7_30s)
 *          - Flag de sauvegarde SD (RTC_Store)
 *          - Flags d'interaction utilisateur (Button, Touch)
 *          - Compteur d'heures RTC
 */
void WeatherData_ClearFlags(void)
{
    Flag_T6_I2C = 0;
    Flag_T1_Speed = 0;
    Flag_T3_Rain = 0;
    Flag_T7_30s = 0;
    Flag_RTC_Store = 0;
    Flag_Button = 0;
    Flag_Touch = 0;
    rtc_hour_counter = 0;
}

/**
 * @brief  Ajoute la mesure courante au buffer circulaire d'historique
 * @note   Cette fonction :
 *          1. Vérifie que la mesure est valide (data_valid = 1)
 *          2. Copie current_measurement dans measurement_buffer[measurement_index]
 *          3. Incrémente l'index (avec gestion du buffer circulaire : 0-143)
 *          4. Incrémente le compteur (jusqu'à 144 maximum)
 *          
 *          Le buffer peut contenir jusqu'à 144 mesures (12h à 10s d'intervalle).
 *          Quand le buffer est plein, les nouvelles mesures écrasent les anciennes.
 */
void WeatherData_AddToBuffer(void)
{
    /* Ignorer les mesures invalides */
    if (!current_measurement.data_valid) {
        return;
    }
    
    /* Copier la mesure courante dans le buffer à la position courante */
    measurement_buffer[measurement_index] = current_measurement;
    
    /* Incrémenter l'index avec gestion du buffer circulaire */
    measurement_index++;
    if (measurement_index >= 144) {
        measurement_index = 0;  /* Retour au début du buffer */
    }
    
    /* Incrémenter le compteur (ne dépasse jamais 144) */
    if (measurement_count < 144) {
        measurement_count++;
    }
}

/**
 * @brief  Récupère un pointeur vers la dernière mesure valide du buffer
 * @retval Pointeur vers WeatherData_t si une mesure existe, NULL sinon
 * @note   Retourne la mesure la plus récente du buffer circulaire.
 *          Utilisée par Print_Log() et Affichage_LCD() pour afficher les données.
 *          
 *          Calcul de l'index de la dernière mesure :
 *          - Si measurement_index = 0 → dernière position = 143
 *          - Sinon → dernière position = measurement_index - 1
 */
const WeatherData_t* WeatherData_GetLast(void)
{
    /* Vérifier qu'il y a au moins une mesure */
    if (measurement_count == 0) {
        return NULL;
    }
    
    /* Calculer l'index de la dernière mesure (gestion du buffer circulaire) */
    uint16_t last_idx = (measurement_index == 0) ? 
                        143 :  /* Si index = 0, dernière position = 143 (144 - 1) */
                        (measurement_index - 1);  /* Sinon, dernière position = index - 1 */
    
    return &measurement_buffer[last_idx];
}

/**
 * @brief  Réinitialise complètement le buffer de mesures
 * @note   Remet à zéro :
 *          - Le buffer (toutes les mesures)
 *          - L'index (retour à 0)
 *          - Le compteur (retour à 0)
 *          
 *          À appeler après une sauvegarde réussie pour libérer l'espace
 *          et permettre de nouvelles mesures.
 */
void WeatherData_ResetBuffer(void)
{
    /* Réinitialiser toutes les mesures du buffer à zéro */
    memset((void*)measurement_buffer, 0, sizeof(measurement_buffer));
    
    /* Réinitialiser les index et compteurs */
    measurement_index = 0;
    measurement_count = 0;
    
    printf("Buffer de mesures reinitialise (pret pour nouvelles mesures)\r\n");
}

