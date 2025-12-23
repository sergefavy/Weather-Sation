/**
 ******************************************************************************
 * @file    rain_reg.c
 * @brief   Implémentation du driver pour le pluviomètre Sparkfun Weather Meters
 * @note    Ce module gère le comptage des basculements du pluviomètre
 *          et le calcul de la quantité de pluie en millimètres.
 ******************************************************************************
 */

#include "rain_reg.h"

/* ============================================================================
 * VARIABLES GLOBALES
 * ============================================================================ */

/* Compteur de basculements (incrémenté dans le callback TIM3 Input Capture) */
volatile uint32_t rain_counter = 0;

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Réinitialise le compteur de basculements à zéro
 * @note   À appeler pour remettre à zéro le compteur avant une nouvelle période de mesure.
 *          Le compteur est incrémenté automatiquement dans le callback TIM3.
 */
void Rain_ResetCounter(void)
{
    rain_counter = 0;
}

/**
 * @brief  Retourne le nombre de basculements depuis le dernier reset
 * @retval Nombre de basculements comptés
 * @note   Retourne la valeur actuelle du compteur sans le remettre à zéro.
 *          Utile pour lire le compteur sans le modifier.
 */
uint32_t Rain_GetPulseCount(void)
{
    return rain_counter;
}

/**
 * @brief  Calcule la quantité de pluie en mm et remet le compteur à zéro
 * @retval Précipitation en millimètres (mm)
 * @note   Formule de calcul :
 *          - Pluie (mm) = rain_counter × 0.2794
 *          
 *          Exemple : 10 basculements
 *          → Pluie = 10 × 0.2794 = 2.794 mm
 *          
 *          Le compteur est automatiquement remis à zéro après la lecture
 *          pour permettre de nouvelles mesures.
 */
float Rain_GetRainfall_mm(void)
{
    /* Lire la valeur actuelle du compteur */
    uint32_t ticks = rain_counter;
    
    /* Remettre le compteur à zéro après lecture */
    rain_counter = 0;
    
    /* Calculer la quantité de pluie en mm */
    return ticks * RAIN_MM_PER_TICK;  /* 0.2794 mm par basculement */
}
