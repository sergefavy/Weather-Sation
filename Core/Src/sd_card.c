/**
 ******************************************************************************
 * @file    sd_card.c
 * @brief   Implémentation de la gestion de la carte SD pour sauvegarde CSV
 * @note    Ce module gère la sauvegarde des mesures météo sur une carte SD
 *          au format CSV (Comma-Separated Values).
 *          
 *          Format CSV :
 *          - En-tête : Date,Heure,Temperature,Humidite,Pression,VitesseVent,DirectionVent,Pluie
 *          - Fichier : WEATHER.CSV
 *          - Utilise FATFS si disponible, sinon HAL_SD directement
 *          
 *          La carte SD est initialisée uniquement lors de la première sauvegarde
 *          pour éviter tout blocage au démarrage.
 ******************************************************************************
 */

#include "sd_card.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "led_status.h"    /* Gestion des LEDs RGB (bleu/vert/rouge) */
#include "bsp_driver_sd.h" /* BSP_SD_Init / BSP_SD_GetCardInfo */
#include "fatfs_platform.h" /* Pour BSP_PlatformIsDetected / SD_PRESENT */

/* FATFS includes - activé si FATFS est configuré dans CubeMX */
#ifdef USE_FATFS
#include "ff.h"
#include "ff_gen_drv.h"
#include "sd_diskio.h"
#include "fatfs.h"  /* Pour utiliser SDPath et SDFatFS externes */
#endif

/* ============================================================================
 * VARIABLES PRIVÉES
 * ============================================================================ */

/* Handle SD externe (défini dans sdmmc.c) */
extern SD_HandleTypeDef hsd1;

/* Noms des fichiers CSV (initialisés dynamiquement à partir de SDPath) */
#ifdef USE_FATFS
static char csv_thp_path[16];       /* Exemple : "0:THP.CSV" ou "1:THP.CSV" */
static char csv_spark_path[16];     /* Exemple : "0:SPARKFUN.CSV" */
#endif

/* Flags d'état de la carte SD */
static uint8_t sd_card_initialized = 0;  /* Flag d'initialisation (1 = initialisée) */
static uint8_t sd_inserted = 0;          /* État de présence de la carte (1 = présente) */

#ifdef USE_FATFS
/* Utiliser les variables externes définies dans fatfs.c */
extern char SDPath[4];  /* SD card logical drive path (défini dans fatfs.c) */
extern FATFS SDFatFS;   /* File system object (défini dans fatfs.c) */
extern FIL SDFile;      /* File object (défini dans fatfs.c) */
#endif

/* ============================================================================
 * FONCTIONS PRIVÉES
 * ============================================================================ */

/* Déclarations des fonctions de sauvegarde */
#ifdef USE_FATFS
static SD_Card_Status_t SD_Card_SaveData_FATFS(WeatherData_t *buffer, uint16_t count);
#endif

/**
 * @brief  Convertit une date RTC en chaîne formatée (YYYY-MM-DD)
 * @param  date   Pointeur vers la structure RTC_DateTypeDef
 * @param  buffer Pointeur vers le buffer de sortie
 * @param  size   Taille du buffer
 * @note   Format : "YYYY-MM-DD" (ex: "2025-12-18")
 *          Le RTC stocke l'année depuis 2000, donc on ajoute 2000.
 */
static void FormatDate(const RTC_DateTypeDef *date, char *buffer, size_t size) {
    snprintf(buffer, size, "%04d-%02d-%02d",
             date->Year + 2000,  /* RTC stocke l'année depuis 2000 */
             date->Month,
             date->Date);
}

/**
 * @brief  Convertit une heure RTC en chaîne formatée (HH:MM:SS)
 * @param  time   Pointeur vers la structure RTC_TimeTypeDef
 * @param  buffer Pointeur vers le buffer de sortie
 * @param  size   Taille du buffer
 * @note   Format : "HH:MM:SS" (ex: "14:30:45")
 */
static void FormatTime(const RTC_TimeTypeDef *time, char *buffer, size_t size) {
    snprintf(buffer, size, "%02d:%02d:%02d",
             time->Hours,
             time->Minutes,
             time->Seconds);
}

/**
 * @brief  Formate une ligne CSV pour les capteurs I2C (Temp/Hum/Pression)
 *         Format: Date,Heure,Temperature,Humidite,Pression
 */
static void FormatCSVLine_THP(const WeatherData_t *data, char *buffer, size_t size) {
    char date_str[16];
    char time_str[16];
    
    FormatDate(&data->date, date_str, sizeof(date_str));
    FormatTime(&data->time, time_str, sizeof(time_str));
    
    snprintf(buffer, size,
             "%s,%s,%.2f,%.2f,%.2f\n",
             date_str,
             time_str,
             data->temperature,
             data->humidity,
             data->pressure);
}

/**
 * @brief  Formate une ligne CSV pour les capteurs Sparkfun (Vent / Pluie)
 *         Format: Date,Heure,VitesseVent,DirectionVent,Pluie
 */
static void FormatCSVLine_Spark(const WeatherData_t *data, char *buffer, size_t size) {
    char date_str[16];
    char time_str[16];
    
    FormatDate(&data->date, date_str, sizeof(date_str));
    FormatTime(&data->time, time_str, sizeof(time_str));
    
    snprintf(buffer, size,
             "%s,%s,%.2f,%d,%.2f\n",
             date_str,
             time_str,
             data->wind_speed,
             data->wind_direction,
             data->rainfall);
}

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Initialise la carte SD et monte le système de fichiers FATFS
 * @retval SD_CARD_OK si l'initialisation est réussie
 * @retval SD_CARD_INIT_ERROR en cas d'erreur d'initialisation ou de montage
 * @note   Cette fonction :
 *          1. Vérifie si la carte est déjà initialisée (évite les réinitialisations)
 *          2. Monte le système de fichiers FATFS
 *          3. Lit les informations de la carte (type, capacité)
 *          4. Initialise les chemins des fichiers CSV
 *          
 *          La carte SD est initialisée uniquement lors de la première sauvegarde
 *          pour éviter tout blocage au démarrage.
 */
SD_Card_Status_t SD_Card_Init(void) {
#ifdef USE_FATFS
    /* Déjà initialisée ? */
    if (sd_card_initialized) {
        return SD_CARD_OK;
    }

    /* Vérifier que la carte est physiquement présente */
    if (BSP_PlatformIsDetected() != SD_PRESENT) {
        printf("ERREUR SD: Carte non detectee physiquement\r\n");
        sd_inserted = 0;
        return SD_CARD_NOT_PRESENT;
    }

    /* Attendre un peu pour que la carte soit prête */
    HAL_Delay(100);

    /* Initialisation + montage via FATFS (comme dans le projet uSD_FatFS_F746G)
     * f_mount() va appeler SD_initialize() qui va appeler BSP_SD_Init() automatiquement
     */
    printf("SD Card: Initialisation / montage FATFS...\r\n");
    FRESULT res = f_mount(&SDFatFS, (TCHAR const*)SDPath, 1);
    if (res != FR_OK) {
        printf("ERREUR SD: Montage FATFS echoue (code: %d)\r\n", res);
        printf("         Code 1=FR_DISK_ERR, 2=FR_INT_ERR, 3=FR_NOT_READY\r\n");
        sd_inserted = 0;
        return SD_CARD_INIT_ERROR;
    }

    /* Si le montage a reussi, on peut lire les infos carte pour debug */
    HAL_SD_CardInfoTypeDef CardInfo;
    BSP_SD_GetCardInfo(&CardInfo);
    printf("SD Card detectee:\r\n");
    printf("  Type: %s\r\n", (CardInfo.CardType == CARD_SDSC) ? "SDSC" :
                               (CardInfo.CardType == CARD_SDHC_SDXC) ? "SDHC/SDXC" : "Unknown");
    printf("  Capacite: %lu MB\r\n", CardInfo.BlockNbr * CardInfo.BlockSize / (1024 * 1024));

    /* Initialiser les chemins des fichiers CSV dynamiquement */
    snprintf(csv_thp_path, sizeof(csv_thp_path), "%sTHP.CSV", SDPath);
    snprintf(csv_spark_path, sizeof(csv_spark_path), "%sSPARKFUN.CSV", SDPath);
    printf("SD Card: Chemins fichiers CSV initialises\r\n");
    printf("  THP: %s\r\n", csv_thp_path);
    printf("  SPARKFUN: %s\r\n", csv_spark_path);

    sd_card_initialized = 1;
    sd_inserted = 1;
#else
    (void)sd_card_initialized;
    (void)sd_inserted;
#endif

    return SD_CARD_OK;
}

/**
 * @brief  Vérifie si la carte SD est présente et initialisée
 * @retval SD_CARD_OK si la carte est présente et initialisée
 * @retval SD_CARD_NOT_PRESENT si la carte n'est pas détectée ou non initialisée
 * @note   Vérifie :
 *          1. Si la carte a été initialisée (sd_card_initialized)
 *          2. Si la carte est physiquement présente (BSP_SD_IsDetected)
 */
SD_Card_Status_t SD_Card_IsPresent(void) {
    /* Étape 1 : simple présence via le BSP / FATFS */
#ifdef USE_FATFS
    if (!sd_card_initialized) {
        return SD_CARD_NOT_PRESENT;
    }

    if (BSP_SD_IsDetected() != SD_PRESENT) {
        sd_inserted = 0;
        return SD_CARD_NOT_PRESENT;
    }

    sd_inserted = 1;
    return SD_CARD_OK;
#else
    return SD_CARD_NOT_PRESENT;
#endif
}

/**
 * @brief  Sauvegarde toutes les mesures du buffer dans un fichier CSV
 * @param  buffer Pointeur vers le buffer de mesures (measurement_buffer)
 * @param  count  Nombre de mesures à sauvegarder (measurement_count)
 * @retval SD_CARD_OK si la sauvegarde est réussie
 * @retval SD_CARD_INIT_ERROR si l'initialisation échoue
 * @retval SD_CARD_NOT_PRESENT si la carte n'est pas disponible
 * @retval SD_CARD_WRITE_ERROR si l'écriture échoue
 * @note   Cette fonction :
 *          1. Initialise la carte SD si nécessaire
 *          2. Vérifie que la carte est présente
 *          3. Appelle SD_Card_SaveData_FATFS() si FATFS est disponible
 *             ou SD_Card_SaveData_Raw() sinon
 *          
 *          Format CSV : Date,Heure,Temperature,Humidite,Pression,VitesseVent,DirectionVent,Pluie
 *          Fichier : WEATHER.CSV
 */
SD_Card_Status_t SD_Card_SaveData(WeatherData_t *buffer, uint16_t count) {
#ifdef USE_FATFS
    /* Initialiser / monter FATFS si pas déjà fait */
    if (SD_Card_Init() != SD_CARD_OK) {
        printf("ERREUR SD: SD_Card_Init a echoue dans SD_Card_SaveData\r\n");
        return SD_CARD_INIT_ERROR;
    }

    /* Vérifier que la carte est présente */
    if (SD_Card_IsPresent() != SD_CARD_OK) {
        printf("ERREUR SD: Carte non presente pour sauvegarde\r\n");
        return SD_CARD_NOT_PRESENT;
    }

    /* Appeler la fonction de sauvegarde FATFS */
    return SD_Card_SaveData_FATFS(buffer, count);
#else
    /* FATFS non disponible : erreur */
    printf("ERREUR SD: FATFS non active, impossible de sauvegarder\r\n");
    (void)buffer;
    (void)count;
    return SD_CARD_ERROR;
#endif
}

#ifdef USE_FATFS
/**
 * @brief  Sauvegarde avec FATFS (version avec système de fichiers)
 * @param  buffer Pointeur vers le buffer de mesures
 * @param  count  Nombre de mesures à sauvegarder
 * @retval SD_CARD_OK si la sauvegarde est réussie
 * @retval SD_CARD_WRITE_ERROR si l'écriture échoue
 * @note   Écrit toutes les mesures valides dans le fichier WEATHER.CSV au format CSV.
 *          Le fichier est créé ou écrasé à chaque sauvegarde (FA_CREATE_ALWAYS).
 *          Format : Date,Heure,Temperature,Humidite,Pression,VitesseVent,DirectionVent,Pluie
 */
static SD_Card_Status_t SD_Card_SaveData_FATFS(WeatherData_t *buffer, uint16_t count) {
    FRESULT res;
    UINT bytes_written;
    char line_buffer[256];
    /* En-têtes séparés pour les deux fichiers */
    const char thp_header[]   = "Date,Heure,Temperature,Humidite,Pression\n";
    const char spark_header[] = "Date,Heure,VitesseVent,DirectionVent,Pluie\n";
    uint16_t i;
    uint16_t valid_count = 0;
    FIL thpFile;
    FIL sparkFile;
    
    /* Vérifier que la carte est initialisée */
    if (SD_Card_IsPresent() != SD_CARD_OK) {
        printf("ERREUR SD: Carte non presente pour sauvegarde\r\n");
        return SD_CARD_NOT_PRESENT;
    }
    
    if (count == 0) {
        printf("AUCUNE DONNEE: Buffer vide, pas de sauvegarde\r\n");
        return SD_CARD_OK;
    }
    
    /* Compter les mesures valides */
    for (i = 0; i < count; i++) {
        if (buffer[i].data_valid) {
            valid_count++;
        }
    }
    
    if (valid_count == 0) {
        printf("AUCUNE MESURE VALIDE: Pas de sauvegarde\r\n");
        return SD_CARD_OK;
    }
    
    printf("Sauvegarde SD (FATFS): %d mesures...\r\n", valid_count);
    
    /* -------- FICHIER THP.CSV (Temp/Hum/Pression) -------- */
    /* Ouvrir en mode APPEND (comme dans le projet de référence) */
    res = f_open(&thpFile, csv_thp_path, FA_OPEN_APPEND | FA_WRITE);
    if (res != FR_OK) {
        printf("ERREUR SD: Impossible d'ouvrir le fichier THP (code: %d)\r\n", res);
        return SD_CARD_WRITE_ERROR;
    }
    
    /* Écrire l'en-tête seulement si le fichier est vide */
    if (f_size(&thpFile) == 0U) {
        res = f_write(&thpFile, thp_header, strlen(thp_header), &bytes_written);
        if (res != FR_OK || bytes_written != strlen(thp_header)) {
            printf("ERREUR SD: Echec ecriture en-tete THP (code: %d)\r\n", res);
            f_close(&thpFile);
            return SD_CARD_WRITE_ERROR;
        }
        printf("SD: En-tete THP.CSV ecrit (fichier vide)\r\n");
    }
    
    /* -------- FICHIER SPARKFUN.CSV (Vent / Pluie) -------- */
    /* Ouvrir en mode APPEND (comme dans le projet de référence) */
    res = f_open(&sparkFile, csv_spark_path, FA_OPEN_APPEND | FA_WRITE);
    if (res != FR_OK) {
        printf("ERREUR SD: Impossible d'ouvrir le fichier SPARKFUN (code: %d)\r\n", res);
        f_close(&thpFile);
        return SD_CARD_WRITE_ERROR;
    }
    
    /* Écrire l'en-tête seulement si le fichier est vide */
    if (f_size(&sparkFile) == 0U) {
        res = f_write(&sparkFile, spark_header, strlen(spark_header), &bytes_written);
        if (res != FR_OK || bytes_written != strlen(spark_header)) {
            printf("ERREUR SD: Echec ecriture en-tete SPARKFUN (code: %d)\r\n", res);
            f_close(&thpFile);
            f_close(&sparkFile);
            return SD_CARD_WRITE_ERROR;
        }
        printf("SD: En-tete SPARKFUN.CSV ecrit (fichier vide)\r\n");
    }
    
    /* Écrire toutes les mesures dans les deux fichiers */
    /* Chaque mesure utilise sa propre date/heure (celle de la mesure originale) */
    for (i = 0; i < count; i++) {
        if (buffer[i].data_valid) {
            /* Ligne THP - utilise la date/heure de la mesure */
            FormatCSVLine_THP(&buffer[i], line_buffer, sizeof(line_buffer));
            res = f_write(&thpFile, line_buffer, strlen(line_buffer), &bytes_written);
            if (res != FR_OK || bytes_written != strlen(line_buffer)) {
                printf("ERREUR SD: Echec ecriture ligne THP %d (code: %d)\r\n", i, res);
                f_close(&thpFile);
                f_close(&sparkFile);
                return SD_CARD_WRITE_ERROR;
            }
            
            /* Ligne Sparkfun - utilise la date/heure de la mesure */
            FormatCSVLine_Spark(&buffer[i], line_buffer, sizeof(line_buffer));
            res = f_write(&sparkFile, line_buffer, strlen(line_buffer), &bytes_written);
            if (res != FR_OK || bytes_written != strlen(line_buffer)) {
                printf("ERREUR SD: Echec ecriture ligne SPARKFUN %d (code: %d)\r\n", i, res);
                f_close(&thpFile);
                f_close(&sparkFile);
                return SD_CARD_WRITE_ERROR;
            }
        }
    }
    
    /* Synchroniser + fermer THP */
    res = f_sync(&thpFile);
    if (res != FR_OK) {
        printf("ATTENTION SD: Echec synchronisation THP (code: %d)\r\n", res);
    }
    res = f_close(&thpFile);
    if (res != FR_OK) {
        printf("ERREUR SD: Echec fermeture fichier THP (code: %d)\r\n", res);
        f_close(&sparkFile);
        return SD_CARD_WRITE_ERROR;
    }
    
    /* Synchroniser + fermer SPARKFUN */
    res = f_sync(&sparkFile);
    if (res != FR_OK) {
        printf("ATTENTION SD: Echec synchronisation SPARKFUN (code: %d)\r\n", res);
    }
    res = f_close(&sparkFile);
    if (res != FR_OK) {
        printf("ERREUR SD: Echec fermeture fichier SPARKFUN (code: %d)\r\n", res);
        return SD_CARD_WRITE_ERROR;
    }
    
    printf("Sauvegarde SD: OK - %d mesures dans %s et %s\r\n",
           valid_count, csv_thp_path, csv_spark_path);
    return SD_CARD_OK;
}
#endif /* USE_FATFS */
