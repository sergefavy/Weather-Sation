/**
 ******************************************************************************
 * @file    wind.speed.c
 * @brief   Implémentation du driver pour l'anémomètre Sparkfun Weather Meters
 * @note    Ce module gère le comptage des impulsions de l'anémomètre
 *          et le calcul de la vitesse du vent en km/h.
 ******************************************************************************
 */

#include "wind_speed.h"

/* ============================================================================
 * VARIABLES GLOBALES
 * ============================================================================ */

/* Compteur d'impulsions (incrémenté dans le callback TIM1 Input Capture) */
volatile uint32_t wind_pulse_count = 0;

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Réinitialise le compteur d'impulsions à zéro
 * @note   À appeler avant chaque période de mesure pour compter les nouvelles impulsions.
 *          Le compteur est incrémenté automatiquement dans le callback TIM1.
 */
void WindSpeed_ResetCounter(void)
{
    wind_pulse_count = 0;
}

/**
 * @brief  Calcule la vitesse du vent en kilomètres par heure
 * @param  duration_s Durée de mesure en secondes
 * @retval Vitesse du vent en km/h
 * @note   Formule de calcul :
 *          - Fréquence (Hz) = wind_pulse_count / duration_s
 *          - Vitesse (km/h) = Fréquence × 2.4
 *          
 *          Exemple : 5 impulsions sur 2 secondes
 *          → Fréquence = 5 / 2 = 2.5 Hz
 *          → Vitesse = 2.5 × 2.4 = 6.0 km/h
 *          
 *          Retourne 0.0 si la durée est invalide (≤ 0).
 */
float WindSpeed_Compute(float duration_s)
{
    /* Vérification de sécurité : durée valide */
    if (duration_s <= 0.0f) {
        return 0.0f;
    }
    
    /* Calcul de la fréquence : nombre d'impulsions par seconde */
    float frequency = (float)wind_pulse_count / duration_s;
    
    /* Conversion fréquence → vitesse (km/h) */
    return frequency * WIND_KMH_PER_HZ;  /* 2.4 km/h par Hz */
}
