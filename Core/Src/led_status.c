/**
 ******************************************************************************
 * @file    led_status.c
 * @brief   Implémentation de la gestion des LEDs RGB externes
 * @note    Ce module gère 3 LEDs RGB externes connectées sur le port GPIO H :
 *          - PH9  : LED_BLEU
 *          - PH10 : LED_VERTE
 *          - PH11 : LED_ROUGE
 *          
 *          Les couleurs sont simulées par combinaisons de LEDs et clignotements
 *          pour indiquer l'état du système à l'utilisateur.
 ******************************************************************************
 */

#include "led_status.h"
#include "main.h"   /* Pour Led_Bleu_Pin / Led_Verte_Pin / Led_Rouge_Pin */

/* ============================================================================
 * VARIABLES PRIVÉES
 * ============================================================================ */

/* État actuel des LEDs */
static LED_State_t led_state = LED_STATE_OFF;  /* État courant des LEDs */
static uint32_t last_led_toggle = 0;           /* Timestamp du dernier clignotement */

/* ============================================================================
 * CONSTANTES
 * ============================================================================ */

/* Périodes de clignotement (en millisecondes) */
static const uint32_t led_acquisition_period = 1000;  /* 1s = clignotement lent (bleu, vert) */
static const uint32_t led_error_period = 200;         /* 200ms = clignotement rapide (rouge) */

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Initialise le système de LEDs RGB
 * @note   Éteint toutes les LEDs. Les GPIO sont déjà configurées dans MX_GPIO_Init().
 *          Cette fonction est appelée au démarrage dans State_Init().
 */
void LED_Status_Init(void)
{
    /* Éteindre toutes les LEDs (les GPIO sont déjà configurées dans MX_GPIO_Init()) */
    HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin|Led_Verte_Pin|Led_Rouge_Pin, GPIO_PIN_RESET);
    led_state = LED_STATE_OFF;
}

/**
 * @brief  Change l'état des LEDs
 * @param  state Nouvel état (LED_STATE_OFF, LED_STATE_ACQUISITION, LED_STATE_OK,
 *                LED_STATE_SAVE_SUCCESS, ou LED_STATE_ERROR)
 * @note   Pour les états fixes (OFF, OK), les LEDs sont positionnées immédiatement.
 *          Pour les états clignotants (ACQUISITION, SAVE_SUCCESS, ERROR), les LEDs
 *          sont initialisées éteintes et seront gérées par LED_Status_Update().
 */
void LED_Status_Set(LED_State_t state)
{
    led_state = state;

    /* Adapter immédiatement les sorties pour OFF / OK */
    switch (state) {
    case LED_STATE_OFF:
        /* Tout éteint */
        HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin|Led_Verte_Pin|Led_Rouge_Pin, GPIO_PIN_RESET);
        break;

    case LED_STATE_OK:
        /* Vert fixe = tout OK */
        HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin|Led_Rouge_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOH, Led_Verte_Pin, GPIO_PIN_SET);
        break;

    case LED_STATE_ACQUISITION:
    case LED_STATE_SAVE_SUCCESS:
    case LED_STATE_ERROR:
    default:
        /* Les modes clignotants seront gérés dans LED_Status_Update() */
        /* Initialiser toutes les LEDs éteintes pour éviter les mélanges */
        HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin|Led_Verte_Pin|Led_Rouge_Pin, GPIO_PIN_RESET);
        break;
    }
}

/**
 * @brief  Met à jour les LEDs (gestion des clignotements)
 * @note   Cette fonction doit être appelée périodiquement dans la boucle principale
 *          (dans StateMachine_Run()). Elle gère les clignotements selon l'état courant :
 *          - ACQUISITION : LED bleue clignotante (période 1s)
 *          - SAVE_SUCCESS : LED verte clignotante (période 1s)
 *          - ERROR : LED rouge clignotante (période 200ms)
 *          
 *          Les autres LEDs sont éteintes pour éviter les mélanges de couleurs.
 */
void LED_Status_Update(void)
{
    uint32_t now = HAL_GetTick();
    
    switch (led_state) {
    case LED_STATE_ACQUISITION:
        /* LED bleue clignotante : acquisition en cours (période 1s) */
        if ((now - last_led_toggle) >= led_acquisition_period) {
            HAL_GPIO_TogglePin(GPIOH, Led_Bleu_Pin);
            /* S'assurer que les autres LEDs restent éteintes */
            HAL_GPIO_WritePin(GPIOH, Led_Verte_Pin|Led_Rouge_Pin, GPIO_PIN_RESET);
            last_led_toggle = now;
        }
        break;

    case LED_STATE_OK:
        /* LED verte fixe : tout OK (déjà positionnée dans LED_Status_Set) */
        break;

    case LED_STATE_SAVE_SUCCESS:
        /* LED verte clignotante : sauvegarde réussie (période 1s) */
        if ((now - last_led_toggle) >= led_acquisition_period) {
            HAL_GPIO_TogglePin(GPIOH, Led_Verte_Pin);
            /* S'assurer que les autres LEDs restent éteintes */
            HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin|Led_Rouge_Pin, GPIO_PIN_RESET);
            last_led_toggle = now;
        }
        break;

    case LED_STATE_ERROR:
        /* LED rouge clignotante : erreur (période 200ms) */
        if ((now - last_led_toggle) >= led_error_period) {
            HAL_GPIO_TogglePin(GPIOH, Led_Rouge_Pin);
            /* S'assurer que les autres LEDs restent éteintes */
            HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin|Led_Verte_Pin, GPIO_PIN_RESET);
            last_led_toggle = now;
        }
        break;

    case LED_STATE_OFF:
    default:
        /* Toutes les LEDs éteintes */
        HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin|Led_Verte_Pin|Led_Rouge_Pin, GPIO_PIN_RESET);
        break;
    }
}

