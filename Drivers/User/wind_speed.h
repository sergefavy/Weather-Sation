/**
 ******************************************************************************
 * @file    wind_speed.h
 * @brief   Driver pour l'anémomètre Sparkfun Weather Meters (vitesse du vent)
 * @note    L'anémomètre génère une impulsion par rotation complète.
 *          Le comptage des impulsions se fait via TIM1 en mode Input Capture.
 *          
 *          Principe de calcul :
 *          - Fréquence (Hz) = nombre d'impulsions / durée de mesure (s)
 *          - Vitesse (km/h) = Fréquence × 2.4
 *          
 *          Coefficient 2.4 km/h par Hz selon la documentation Sparkfun Weather Meter.
 ******************************************************************************
 */

#ifndef __WIND_SPEED_H
#define __WIND_SPEED_H

#include "stm32f7xx_hal.h"

/* ============================================================================
 * CONSTANTES
 * ============================================================================ */

/* Coefficient de calibration Sparkfun : vitesse en km/h par Hz */
#define WIND_KMH_PER_HZ  2.4f  /* 2.4 km/h par Hz */

/* ============================================================================
 * VARIABLES GLOBALES
 * ============================================================================ */

/* Compteur d'impulsions (incrémenté dans le callback TIM1) */
extern volatile uint32_t wind_pulse_count;

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Réinitialise le compteur d'impulsions à zéro
 * @note   À appeler avant chaque période de mesure pour compter les nouvelles impulsions
 */
void WindSpeed_ResetCounter(void);

/**
 * @brief  Calcule la vitesse du vent en kilomètres par heure
 * @param  duration_s Durée de mesure en secondes
 * @retval Vitesse du vent en km/h
 * @note   Formule : vitesse = (wind_pulse_count / duration_s) × 2.4
 *          
 *          Exemple : 5 impulsions sur 2 secondes
 *          → Fréquence = 5 / 2 = 2.5 Hz
 *          → Vitesse = 2.5 × 2.4 = 6.0 km/h
 */
float WindSpeed_Compute(float duration_s);

#endif /* __WIND_SPEED_H */
