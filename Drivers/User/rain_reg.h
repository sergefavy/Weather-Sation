/**
 ******************************************************************************
 * @file    rain_reg.h
 * @brief   Driver pour le pluviomètre Sparkfun Weather Meters
 * @note    Le pluviomètre utilise un mécanisme à bascule (tipping bucket).
 *          Chaque basculement génère une impulsion détectée par TIM3
 *          en mode Input Capture et représente 0.2794 mm de précipitation.
 *          
 *          Principe de calcul :
 *          - Pluie (mm) = nombre de basculements × 0.2794
 *          
 *          Coefficient 0.2794 mm par basculement selon la documentation
 *          Sparkfun Weather Meter (0.011 pouces = 0.2794 mm).
 ******************************************************************************
 */

#ifndef __RAIN_REG_H
#define __RAIN_REG_H

#include "stm32f7xx_hal.h"

/* ============================================================================
 * CONSTANTES
 * ============================================================================ */

/* Coefficient de calibration Sparkfun : quantité de pluie en mm par basculement */
#define RAIN_MM_PER_TICK  0.2794f  /* 0.2794 mm par basculement (0.011 pouces) */

/* ============================================================================
 * VARIABLES GLOBALES
 * ============================================================================ */

/* Compteur de basculements (incrémenté dans le callback TIM3 Input Capture) */
extern volatile uint32_t rain_counter;

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Réinitialise le compteur de basculements à zéro
 * @note   À appeler pour remettre à zéro le compteur avant une nouvelle période de mesure
 */
void Rain_ResetCounter(void);

/**
 * @brief  Retourne le nombre de basculements depuis le dernier reset
 * @retval Nombre de basculements comptés
 * @note   Retourne la valeur actuelle du compteur sans le remettre à zéro
 */
uint32_t Rain_GetPulseCount(void);

/**
 * @brief  Calcule la quantité de pluie en mm et remet le compteur à zéro
 * @retval Précipitation en millimètres (mm)
 * @note   Formule : pluie = rain_counter × 0.2794
 *          
 *          Exemple : 10 basculements
 *          → Pluie = 10 × 0.2794 = 2.794 mm
 *          
 *          Le compteur est automatiquement remis à zéro après la lecture.
 */
float Rain_GetRainfall_mm(void);

#endif /* __RAIN_REG_H */
