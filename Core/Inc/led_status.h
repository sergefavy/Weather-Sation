/**
 ******************************************************************************
 * @file    led_status.h
 * @brief   Gestion des LEDs RGB externes selon l'état du système
 * @note    Ce module gère 3 LEDs RGB externes connectées sur le port GPIO H :
 *          - PH9  : LED_BLEU
 *          - PH10 : LED_VERTE
 *          - PH11 : LED_ROUGE
 *          
 *          Les couleurs sont simulées par combinaisons de LEDs et clignotements :
 *          - LED_STATE_ACQUISITION : LED bleue clignotante (1s) - Acquisition en cours
 *          - LED_STATE_OK : LED verte fixe - Tout OK
 *          - LED_STATE_SAVE_SUCCESS : LED verte clignotante (1s) - Sauvegarde réussie
 *          - LED_STATE_ERROR : LED rouge clignotante (200ms) - Erreur
 ******************************************************************************
 */

#ifndef __LED_STATUS_H
#define __LED_STATUS_H

#include "stm32f7xx_hal.h"

/**
 * @brief  Énumération des états possibles des LEDs
 */
typedef enum {
    LED_STATE_OFF = 0,        /* Toutes les LEDs éteintes */
    LED_STATE_ACQUISITION,    /* LED bleue clignotante (1s) - Acquisition en cours */
    LED_STATE_OK,             /* LED verte fixe - Tout OK */
    LED_STATE_SAVE_SUCCESS,   /* LED verte clignotante (1s) - Sauvegarde réussie */
    LED_STATE_ERROR           /* LED rouge clignotante (200ms) - Erreur */
} LED_State_t;

/**
 * @brief  Initialise le système de LEDs RGB
 * @note   Éteint toutes les LEDs. Les GPIO sont déjà configurées dans MX_GPIO_Init().
 *          Cette fonction est appelée au démarrage dans State_Init().
 */
void LED_Status_Init(void);

/**
 * @brief  Change l'état des LEDs
 * @param  state Nouvel état (LED_STATE_OFF, LED_STATE_ACQUISITION, LED_STATE_OK,
 *                LED_STATE_SAVE_SUCCESS, ou LED_STATE_ERROR)
 * @note   Pour les états fixes (OFF, OK), les LEDs sont positionnées immédiatement.
 *          Pour les états clignotants (ACQUISITION, SAVE_SUCCESS, ERROR), les LEDs
 *          sont gérées par LED_Status_Update() qui doit être appelée périodiquement.
 */
void LED_Status_Set(LED_State_t state);

/**
 * @brief  Met à jour les LEDs (gestion des clignotements)
 * @note   Cette fonction doit être appelée périodiquement dans la boucle principale
 *          (dans StateMachine_Run()). Elle gère les clignotements selon l'état courant :
 *          - ACQUISITION : LED bleue clignotante (période 1s)
 *          - SAVE_SUCCESS : LED verte clignotante (période 1s)
 *          - ERROR : LED rouge clignotante (période 200ms)
 */
void LED_Status_Update(void);

#endif /* __LED_STATUS_H */

