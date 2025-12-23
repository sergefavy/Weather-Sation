/**
 ******************************************************************************
 * @file    capteur_I2C.h
 * @brief   Driver pour les capteurs I2C HTS221 (température/humidité) et LPS22HH (pression)
 * @note    Ce module gère la communication I2C avec les capteurs :
 *          - HTS221 : Température et humidité relative
 *          - LPS22HH : Pression atmosphérique
 *          
 *          Les capteurs sont connectés sur le bus I2C1 et utilisent
 *          des fonctions de lecture/écriture de registres via HAL.
 ******************************************************************************
 */

#ifndef CAPTEUR_I2C_H
#define CAPTEUR_I2C_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include <stdint.h>

/* ============================================================================
 * TYPES ET STRUCTURES
 * ============================================================================ */

/**
 * @brief  Structure contenant toutes les mesures des capteurs I2C
 */
typedef struct {
    float temperature_hts;  /* Température mesurée par HTS221 en degrés Celsius (°C) */
    float humidity;         /* Humidité relative mesurée par HTS221 en pourcentage (%) */
    float pressure;         /* Pression atmosphérique mesurée par LPS22HH en hectopascals (hPa) */
} CapteurI2C_Data_t;

/**
 * @brief  Énumération des statuts de retour des opérations sur les capteurs
 */
typedef enum {
    CAPTEUR_OK = 0,          /* Opération réussie */
    CAPTEUR_ERROR,           /* Erreur de communication I2C */
    CAPTEUR_NOT_DETECTED     /* Capteur non détecté (pas de réponse I2C) */
} CapteurI2C_Status_t;

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Initialise les capteurs I2C (HTS221 et LPS22HH)
 * @param  hi2c Pointeur vers le handle I2C (I2C_HandleTypeDef)
 * @retval CAPTEUR_OK si les deux capteurs sont détectés et initialisés
 * @retval CAPTEUR_NOT_DETECTED si un capteur n'est pas détecté
 * @retval CAPTEUR_ERROR en cas d'erreur de communication I2C
 * @note   Configure les registres des capteurs pour activer les mesures
 *          et calibre les fonctions d'interpolation linéaire (HTS221).
 */
CapteurI2C_Status_t CapteurI2C_Init(I2C_HandleTypeDef *hi2c);

/**
 * @brief  Lit toutes les mesures des capteurs I2C en une seule fois
 * @param  data Pointeur vers la structure CapteurI2C_Data_t à remplir
 * @retval CAPTEUR_OK si toutes les lectures sont réussies
 * @retval CAPTEUR_ERROR en cas d'erreur de communication
 * @note   Lit successivement :
 *          - Température depuis HTS221
 *          - Humidité depuis HTS221
 *          - Pression depuis LPS22HH
 *          Cette fonction est appelée toutes les 10s par la machine d'état.
 */
CapteurI2C_Status_t CapteurI2C_ReadAll(CapteurI2C_Data_t *data);

/**
 * @brief  Lit uniquement la température depuis HTS221
 * @param  temperature Pointeur pour stocker la valeur en degrés Celsius (°C)
 * @retval CAPTEUR_OK si la lecture est réussie
 * @retval CAPTEUR_ERROR en cas d'erreur de communication
 */
CapteurI2C_Status_t CapteurI2C_ReadTemperatureHTS(float *temperature);

/**
 * @brief  Lit uniquement l'humidité depuis HTS221
 * @param  humidity Pointeur pour stocker la valeur en pourcentage (%)
 * @retval CAPTEUR_OK si la lecture est réussie
 * @retval CAPTEUR_ERROR en cas d'erreur de communication
 */
CapteurI2C_Status_t CapteurI2C_ReadHumidity(float *humidity);

/**
 * @brief  Lit uniquement la pression depuis LPS22HH
 * @param  pressure Pointeur pour stocker la valeur en hectopascals (hPa)
 * @retval CAPTEUR_OK si la lecture est réussie
 * @retval CAPTEUR_ERROR en cas d'erreur de communication
 */
CapteurI2C_Status_t CapteurI2C_ReadPressure(float *pressure);

/* ============================================================================
 * STRUCTURE DE SYNCHRONISATION DMA (pour les callbacks HAL)
 * ============================================================================ */

/**
 * @brief  Structure de synchronisation pour les transferts DMA I2C
 */
typedef struct {
    volatile uint8_t complete;      /* Flag de complétion du transfert */
    HAL_StatusTypeDef status;        /* Statut HAL du transfert */
    uint32_t timeout;               /* Timeout du transfert */
} I2C_DMA_Sync_t;

/**
 * @brief  Récupère un pointeur vers la structure de synchronisation DMA
 * @retval Pointeur vers I2C_DMA_Sync_t (utilisé par les callbacks HAL)
 * @note   Permet aux callbacks HAL d'accéder à la structure de synchronisation
 */
I2C_DMA_Sync_t* CapteurI2C_GetDMASync(void);


#ifdef __cplusplus
}
#endif

#endif /* CAPTEUR_I2C_H */

