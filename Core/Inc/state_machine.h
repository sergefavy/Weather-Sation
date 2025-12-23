/**
 ******************************************************************************
 * @file    state_machine.h
 * @brief   Machine d'état principale de la Station Météo (implémentation Grafcet)
 * @note    Cette machine d'état gère le cycle de vie complet du système :
 *          
 *          États disponibles :
 *          - STATE_INIT  : Configuration initiale des périphériques et variables
 *          - STATE_DEBUT : Démarrage des timers et activation des interruptions
 *          - STATE_ATT   : État d'attente principal avec traitement des événements
 *          - STATE_SLEEP : Mode veille basse consommation (écran éteint)
 *          
 *          L'état ATT implémente 6 branches mutuellement exclusives avec priorités,
 *          conformément au diagramme Grafcet fourni.
 ******************************************************************************
 */

#ifndef __STATE_MACHINE_H
#define __STATE_MACHINE_H

#include "stm32f7xx_hal.h"

/**
 * @brief  Énumération des états de la machine d'état
 */
typedef enum {
    STATE_INIT = 0,   /* État initial : configuration système */
    STATE_DEBUT,      /* État démarrage : activation timers et interruptions */
    STATE_ATT,       /* État attente : traitement des événements (branches prioritaires) */
    STATE_SLEEP      /* État veille : mode basse consommation */
} SystemState_t;

/**
 * @brief  Exécute un cycle de la machine d'état
 * @note   Cette fonction doit être appelée en boucle dans la fonction main().
 *          Elle gère :
 *          - La détection tactile (si en état ATT)
 *          - L'exécution de la logique de l'état courant
 *          - La mise à jour des LEDs (clignotements)
 */
void StateMachine_Run(void);

/**
 * @brief  Récupère l'état actuel de la machine d'état
 * @retval État courant (STATE_INIT, STATE_DEBUT, STATE_ATT, ou STATE_SLEEP)
 */
SystemState_t StateMachine_GetState(void);

/**
 * @brief  Force un changement d'état (utilisé pour debug ou réinitialisation)
 * @param  new_state Nouvel état à définir
 * @note   Attention : utiliser avec précaution, peut perturber le fonctionnement normal
 */
void StateMachine_SetState(SystemState_t new_state);

#endif /* __STATE_MACHINE_H */

