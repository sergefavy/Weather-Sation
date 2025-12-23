/**
 ******************************************************************************
 * @file    sd_card.h
 * @brief   Gestion de la carte SD pour sauvegarde des données météo en format CSV
 * @note    Ce module gère la sauvegarde des mesures météo sur une carte SD
 *          au format CSV (Comma-Separated Values).
 *          
 *          Format CSV :
 *          - Colonnes : Date,Heure,Temperature,Humidite,Pression,VitesseVent,DirectionVent,Pluie
 *          - Fichier : WEATHER.CSV
 *          - Fréquence : Sauvegarde manuelle via le bouton "Sauvegarde" de l'IHM
 *          
 *          La carte SD est initialisée uniquement lors de la première sauvegarde
 *          pour éviter tout blocage au démarrage.
 ******************************************************************************
 */

#ifndef __SD_CARD_H
#define __SD_CARD_H

#include "stm32f7xx_hal.h"
#include "weather_data.h"
#include "sdmmc.h"

/* ============================================================================
 * TYPES ET CONSTANTES
 * ============================================================================ */

/**
 * @brief  Énumération des statuts de retour des opérations sur la carte SD
 */
typedef enum {
    SD_CARD_OK = 0,           /* Opération réussie */
    SD_CARD_NOT_PRESENT,      /* Carte SD non présente ou non détectée */
    SD_CARD_ERROR,            /* Erreur générale */
    SD_CARD_WRITE_ERROR,      /* Erreur lors de l'écriture */
    SD_CARD_INIT_ERROR        /* Erreur lors de l'initialisation */
} SD_Card_Status_t;

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Initialise la carte SD
 * @retval SD_CARD_OK si l'initialisation est réussie
 * @retval SD_CARD_INIT_ERROR en cas d'erreur d'initialisation
 * @retval SD_CARD_NOT_PRESENT si la carte n'est pas détectée
 * @note   Cette fonction est appelée uniquement lors de la première sauvegarde
 *          pour éviter tout blocage au démarrage. Elle configure le bus SDMMC
 *          et monte le système de fichiers FATFS si disponible.
 */
SD_Card_Status_t SD_Card_Init(void);

/**
 * @brief  Vérifie si la carte SD est présente et initialisée
 * @retval SD_CARD_OK si la carte est présente et initialisée
 * @retval SD_CARD_NOT_PRESENT si la carte n'est pas détectée
 * @note   Vérifie la présence physique de la carte et son état d'initialisation
 */
SD_Card_Status_t SD_Card_IsPresent(void);

/**
 * @brief  Sauvegarde toutes les mesures du buffer dans un fichier CSV
 * @param  buffer Pointeur vers le buffer de mesures (measurement_buffer)
 * @param  count  Nombre de mesures à sauvegarder (measurement_count)
 * @retval SD_CARD_OK si la sauvegarde est réussie
 * @retval SD_CARD_WRITE_ERROR en cas d'erreur d'écriture
 * @retval SD_CARD_NOT_PRESENT si la carte n'est pas disponible
 * @note   Écrit toutes les mesures valides dans le fichier WEATHER.CSV au format CSV.
 *          Le fichier est créé ou écrasé à chaque sauvegarde.
 *          Format : Date,Heure,Température,Humidité,Pression,VitesseVent,DirectionVent,Pluie
 */
SD_Card_Status_t SD_Card_SaveData(WeatherData_t *buffer, uint16_t count);


#endif /* __SD_CARD_H */

