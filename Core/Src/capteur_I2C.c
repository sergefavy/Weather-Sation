/**
 ******************************************************************************
 * @file    capteur_I2C.c
 * @brief   Module pour les capteurs I2C HTS221 (Temp/Humid) et LPS22HH (Pression)
 ******************************************************************************
 */

  /* Includes ------------------------------------------------------------------*/
#include "capteur_I2C.h"
  #include <string.h>
  #include <stdio.h>
  #include "hts221_reg.h"
  #include "lps22hh_reg.h"

/* Private defines -----------------------------------------------------------*/
#define BOOT_TIME 5  // ms
  
  /* Private typedef -----------------------------------------------------------*/
typedef struct {
    float x0;
    float y0;
    float x1;
    float y1;
} lin_t;
  
  /* Private variables ---------------------------------------------------------*/
static stmdev_ctx_t dev_ctx_hts;
static stmdev_ctx_t dev_ctx_lps;
static lin_t lin_hum;
static lin_t lin_temp;
static I2C_HandleTypeDef *hi2c_sensor;

/* Structure de synchronisation pour DMA I2C */
static I2C_DMA_Sync_t i2c1_dma_sync = {0};
  
/* Variables de données brutes */
  static int16_t data_raw_humidity;
  static int16_t data_raw_temperature_hts;
  static uint32_t data_raw_pressure;
  
  /* Private function prototypes -----------------------------------------------*/
static int32_t platform_write_hts221(void *handle, uint8_t reg, const uint8_t *bufp, uint16_t len);
static int32_t platform_read_hts221(void *handle, uint8_t reg, uint8_t *bufp, uint16_t len);
static int32_t platform_write_lps22hh(void *handle, uint8_t reg, const uint8_t *bufp, uint16_t len);
static int32_t platform_read_lps22hh(void *handle, uint8_t reg, uint8_t *bufp, uint16_t len);
  static void platform_delay(uint32_t ms);
static float linear_interpolation(lin_t *lin, int16_t x);

/* ============================================================================
 * FONCTIONS PRIVÉES
 * ============================================================================ */

/**
 * @brief  Effectue une interpolation linéaire pour la calibration HTS221
 * @param  lin Pointeur vers la structure de calibration (2 points)
 * @param  x   Valeur ADC brute à convertir
 * @retval Valeur physique interpolée
 * @note   Utilise deux points de calibration (x0,y0) et (x1,y1) pour
 *          convertir les valeurs ADC brutes en valeurs physiques.
 */
static float linear_interpolation(lin_t *lin, int16_t x)
{
    return ((lin->y1 - lin->y0) * x + ((lin->x1 * lin->y0) - (lin->x0 * lin->y1)))
           / (lin->x1 - lin->x0);
}

/**
 * @brief  Écriture d'un registre HTS221 via I2C
 * @param  handle Pointeur vers le handle I2C
 * @param  reg    Adresse du registre à écrire
 * @param  bufp   Pointeur vers les données à écrire
 * @param  len    Nombre d'octets à écrire
 * @retval 0 si succès, -1 si erreur
 * @note   Utilise HAL_I2C_Mem_Write en mode polling (timeout 1s).
 *          Active l'auto-increment pour les écritures multiples.
 */
static int32_t platform_write_hts221(void *handle, uint8_t reg, const uint8_t *bufp, uint16_t len)
{
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)handle;
    reg |= 0x80; /* Auto-increment pour lecture/écriture multiple */
    
    /* Utiliser HAL_I2C_Mem_Write en mode polling au lieu de DMA */
    HAL_StatusTypeDef hal_status = HAL_I2C_Mem_Write(hi2c,
                                                      HTS221_I2C_ADDRESS,
                                                      reg,
                                                      I2C_MEMADD_SIZE_8BIT,
                                                      (uint8_t *)bufp,
                                                      len,
                                                      1000); /* Timeout 1 seconde */
    
    if (hal_status != HAL_OK) {
        return -1;
    }
    
    return 0;
}
  
/**
 * @brief  Lecture d'un registre HTS221 via I2C
 * @param  handle Pointeur vers le handle I2C
 * @param  reg    Adresse du registre à lire
 * @param  bufp   Pointeur vers le buffer de réception
 * @param  len    Nombre d'octets à lire
 * @retval 0 si succès, -1 si erreur
 * @note   Utilise HAL_I2C_Mem_Read en mode polling (timeout 1s).
 *          Active l'auto-increment pour les lectures multiples.
 */
static int32_t platform_read_hts221(void *handle, uint8_t reg, uint8_t *bufp, uint16_t len)
{
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)handle;
    uint8_t reg_original = reg;
    reg |= 0x80; /* Auto-increment pour lecture/écriture multiple */
    
    /* Utiliser HAL_I2C_Mem_Read en mode polling au lieu de DMA */
    HAL_StatusTypeDef hal_status = HAL_I2C_Mem_Read(hi2c,
                                                     HTS221_I2C_ADDRESS,
                                                     reg,
                                                     I2C_MEMADD_SIZE_8BIT,
                                                     bufp,
                                                     len,
                                                     1000); /* Timeout 1 seconde */
    
    if (hal_status != HAL_OK) {
        printf("[DEBUG I2C] HAL_I2C_Mem_Read echec (reg=0x%02X, status=%d)\r\n", reg_original, hal_status);
        return -1;
    }
    
    return 0;
}

/**
 * @brief  Écriture registre pour LPS22HH avec DMA
 */
/**
 * @brief  Écriture d'un registre LPS22HH via I2C
 * @param  handle Pointeur vers le handle I2C
 * @param  reg    Adresse du registre à écrire
 * @param  bufp   Pointeur vers les données à écrire
 * @param  len    Nombre d'octets à écrire
 * @retval 0 si succès, -1 si erreur
 * @note   Utilise HAL_I2C_Mem_Write en mode polling (timeout 1s)
 */
static int32_t platform_write_lps22hh(void *handle, uint8_t reg, const uint8_t *bufp, uint16_t len)
{
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)handle;
    
    /* Utiliser HAL_I2C_Mem_Write en mode polling au lieu de DMA */
    HAL_StatusTypeDef hal_status = HAL_I2C_Mem_Write(hi2c,
                                                      LPS22HH_I2C_ADD_H,
                                                      reg,
                                                      I2C_MEMADD_SIZE_8BIT,
                                                      (uint8_t *)bufp,
                                                      len,
                                                      1000); /* Timeout 1 seconde */
    
    if (hal_status != HAL_OK) {
        return -1;
    }
    
    return 0;
}

/**
 * @brief  Lecture registre pour LPS22HH avec DMA
 */
/**
 * @brief  Lecture d'un registre LPS22HH via I2C
 * @param  handle Pointeur vers le handle I2C
 * @param  reg    Adresse du registre à lire
 * @param  bufp   Pointeur vers le buffer de réception
 * @param  len    Nombre d'octets à lire
 * @retval 0 si succès, -1 si erreur
 * @note   Utilise HAL_I2C_Mem_Read en mode polling (timeout 1s)
 */
static int32_t platform_read_lps22hh(void *handle, uint8_t reg, uint8_t *bufp, uint16_t len)
{
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)handle;
    
    /* Utiliser HAL_I2C_Mem_Read en mode polling au lieu de DMA */
    HAL_StatusTypeDef hal_status = HAL_I2C_Mem_Read(hi2c,
                                                     LPS22HH_I2C_ADD_H,
                                                     reg,
                                                     I2C_MEMADD_SIZE_8BIT,
                                                     bufp,
                                                     len,
                                                     1000); /* Timeout 1 seconde */
    
    if (hal_status != HAL_OK) {
        return -1;
    }
    
    return 0;
}

/**
 * @brief  Fonction de délai non-bloquante (basée sur HAL_GetTick)
 * @param  ms Nombre de millisecondes à attendre
 * @note   Utilise une boucle active avec HAL_GetTick() pour permettre
 *          aux interruptions de s'exécuter pendant l'attente.
 */
static void platform_delay(uint32_t ms)
{
    uint32_t tickstart = HAL_GetTick();
    while ((HAL_GetTick() - tickstart) < ms) {
        /* Attente active - permet aux interruptions de s'exécuter */
    }
}

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Récupère un pointeur vers la structure de synchronisation DMA
 * @retval Pointeur vers I2C_DMA_Sync_t
 * @note   Permet aux callbacks HAL d'accéder à la structure de synchronisation
 *          pour signaler la fin d'un transfert DMA.
 */
I2C_DMA_Sync_t* CapteurI2C_GetDMASync(void)
{
    return &i2c1_dma_sync;
}

/**
 * @brief  Initialise les capteurs I2C (HTS221 et LPS22HH)
 * @param  hi2c Pointeur vers le handle I2C (I2C_HandleTypeDef)
 * @retval CAPTEUR_OK si les deux capteurs sont détectés et initialisés
 * @retval CAPTEUR_NOT_DETECTED si un capteur n'est pas détecté
 * @retval CAPTEUR_ERROR en cas d'erreur de communication I2C
 * @note   Cette fonction :
 *          1. Vérifie la présence des capteurs (WHO_AM_I)
 *          2. Lit les coefficients de calibration (HTS221)
 *          3. Configure les registres pour activer les mesures
 *          4. Active le mode power-on et définit le taux d'échantillonnage
 */
CapteurI2C_Status_t CapteurI2C_Init(I2C_HandleTypeDef *hi2c)
{
    uint8_t whoamI;
    uint8_t rst;

    hi2c_sensor = hi2c;

    printf("=== Initialisation capteurs I2C ===\r\n");
    
    /* Delai apres initialisation I2C pour laisser le bus se stabiliser */
    platform_delay(100);
    
    /* Test de detection I2C simple (sans DMA) pour diagnostiquer */
    printf("[DEBUG I2C] Test detection HTS221 avec HAL_I2C_IsDeviceReady...\r\n");
    HAL_StatusTypeDef ready_status = HAL_I2C_IsDeviceReady(hi2c, HTS221_I2C_ADDRESS, 3, 100);
    printf("[DEBUG I2C] HAL_I2C_IsDeviceReady retourne: %d (0=OK)\r\n", ready_status);
    
    if (ready_status != HAL_OK) {
        printf("[ERREUR] HTS221 non accessible sur le bus I2C!\r\n");
        printf("[INFO] Verifier: cablage (SDA/SCL), pull-ups, alimentation capteur\r\n");
    }
  
    /* ========== Initialisation HTS221 ========== */
    dev_ctx_hts.write_reg = platform_write_hts221;
    dev_ctx_hts.read_reg = platform_read_hts221;
    dev_ctx_hts.mdelay = platform_delay;
    dev_ctx_hts.handle = hi2c;
  
    /* Vérification WHO_AM_I HTS221 */
    whoamI = 0;
    printf("[DEBUG I2C] Lecture WHO_AM_I HTS221...\r\n");
    int32_t ret = hts221_device_id_get(&dev_ctx_hts, &whoamI);
    printf("[DEBUG I2C] hts221_device_id_get retourne: %ld\r\n", ret);
    printf("HTS221 WHO_AM_I: 0x%02X (attendu: 0x%02X)\r\n", whoamI, HTS221_ID);

    if (whoamI != HTS221_ID) {
        printf("ERREUR: HTS221 non detecte!\r\n");
        return CAPTEUR_NOT_DETECTED;
    }
    printf("HTS221 detecte!\r\n");

    /* Lecture des coefficients de calibration humidité */
    hts221_hum_adc_point_0_get(&dev_ctx_hts, &lin_hum.x0);
    hts221_hum_rh_point_0_get(&dev_ctx_hts, &lin_hum.y0);
    hts221_hum_adc_point_1_get(&dev_ctx_hts, &lin_hum.x1);
    hts221_hum_rh_point_1_get(&dev_ctx_hts, &lin_hum.y1);
  
    /* Lecture des coefficients de calibration température */
    hts221_temp_adc_point_0_get(&dev_ctx_hts, &lin_temp.x0);
    hts221_temp_deg_point_0_get(&dev_ctx_hts, &lin_temp.y0);
    hts221_temp_adc_point_1_get(&dev_ctx_hts, &lin_temp.x1);
    hts221_temp_deg_point_1_get(&dev_ctx_hts, &lin_temp.y1);
  
    /* Configuration HTS221 */
    hts221_block_data_update_set(&dev_ctx_hts, PROPERTY_ENABLE);
    hts221_data_rate_set(&dev_ctx_hts, HTS221_ODR_1Hz);
    hts221_power_on_set(&dev_ctx_hts, PROPERTY_ENABLE);
  
    /* ========== Initialisation LPS22HH ========== */
    dev_ctx_lps.write_reg = platform_write_lps22hh;
    dev_ctx_lps.read_reg = platform_read_lps22hh;
    dev_ctx_lps.mdelay = platform_delay;
    dev_ctx_lps.handle = hi2c;
  
    platform_delay(BOOT_TIME);
  
    /* Vérification WHO_AM_I LPS22HH */
    whoamI = 0;
    lps22hh_device_id_get(&dev_ctx_lps, &whoamI);
    printf("LPS22HH WHO_AM_I: 0x%02X (attendu: 0x%02X)\r\n", whoamI, LPS22HH_ID);

    if (whoamI != LPS22HH_ID) {
        printf("ERREUR: LPS22HH non detecte!\r\n");
        return CAPTEUR_NOT_DETECTED;
    }
    printf("LPS22HH detecte!\r\n");

    /* Reset LPS22HH */
    lps22hh_reset_set(&dev_ctx_lps, PROPERTY_ENABLE);
    do {
      lps22hh_reset_get(&dev_ctx_lps, &rst);
    } while (rst);
  
    /* Configuration LPS22HH */
    lps22hh_block_data_update_set(&dev_ctx_lps, PROPERTY_ENABLE);
    lps22hh_data_rate_set(&dev_ctx_lps, LPS22HH_10_Hz_LOW_NOISE);

    printf("=== Capteurs I2C initialises avec succes ===\r\n\r\n");
    return CAPTEUR_OK;
}

/**
 * @brief  Lit la température depuis HTS221
 * @param  temperature Pointeur pour stocker la valeur en degrés Celsius (°C)
 * @retval CAPTEUR_OK si la lecture est réussie et les données sont disponibles
 * @retval CAPTEUR_ERROR si erreur de communication ou données non disponibles
 * @note   Vérifie le flag de disponibilité des données (status.t_da) avant lecture.
 *          La valeur brute est convertie en °C via interpolation linéaire.
 */
CapteurI2C_Status_t CapteurI2C_ReadTemperatureHTS(float *temperature)
{
    hts221_status_reg_t status;
  
    if (temperature == NULL) return CAPTEUR_ERROR;

    hts221_status_get(&dev_ctx_hts, &status);

    if (status.t_da) {
        memset(&data_raw_temperature_hts, 0x00, sizeof(int16_t));
        hts221_temperature_raw_get(&dev_ctx_hts, &data_raw_temperature_hts);
        *temperature = linear_interpolation(&lin_temp, data_raw_temperature_hts);
        return CAPTEUR_OK;
    }

    return CAPTEUR_ERROR;
      }
  
/**
 * @brief  Lit l'humidité depuis HTS221
 * @param  humidity Pointeur pour stocker la valeur en pourcentage (%)
 * @retval CAPTEUR_OK si la lecture est réussie et les données sont disponibles
 * @retval CAPTEUR_ERROR si erreur de communication ou données non disponibles
 * @note   Vérifie le flag de disponibilité des données (status.h_da) avant lecture.
 *          La valeur brute est convertie en % via interpolation linéaire.
 *          La valeur est limitée entre 0% et 100% (clamp).
 */
CapteurI2C_Status_t CapteurI2C_ReadHumidity(float *humidity)
{
    hts221_status_reg_t status;

    if (humidity == NULL) return CAPTEUR_ERROR;

    hts221_status_get(&dev_ctx_hts, &status);

    if (status.h_da) {
        memset(&data_raw_humidity, 0x00, sizeof(int16_t));
        hts221_humidity_raw_get(&dev_ctx_hts, &data_raw_humidity);
        *humidity = linear_interpolation(&lin_hum, data_raw_humidity);

        /* Clamp 0-100% */
        if (*humidity < 0) *humidity = 0;
        if (*humidity > 100) *humidity = 100;

        return CAPTEUR_OK;
    }

    return CAPTEUR_ERROR;
}

/**
 * @brief  Lit la pression depuis LPS22HH
 * @param  pressure Pointeur pour stocker la valeur en hectopascals (hPa)
 * @retval CAPTEUR_OK si la lecture est réussie et les données sont disponibles
 * @retval CAPTEUR_ERROR si erreur de communication ou données non disponibles
 * @note   Vérifie le flag de disponibilité des données (status.p_da) avant lecture.
 *          La valeur brute (LSB) est convertie en hPa via la fonction lps22hh_from_lsb_to_hpa().
 */
CapteurI2C_Status_t CapteurI2C_ReadPressure(float *pressure)
    {
    lps22hh_status_t status;

    if (pressure == NULL) return CAPTEUR_ERROR;

    lps22hh_read_reg(&dev_ctx_lps, LPS22HH_STATUS, (uint8_t *)&status, 1);

    if (status.p_da) {
        memset(&data_raw_pressure, 0x00, sizeof(uint32_t));
        lps22hh_pressure_raw_get(&dev_ctx_lps, &data_raw_pressure);
        *pressure = lps22hh_from_lsb_to_hpa(data_raw_pressure);
        return CAPTEUR_OK;
    }
  
    return CAPTEUR_ERROR;
  }
  
/**
 * @brief  Lit toutes les mesures des capteurs I2C en une seule fois
 * @param  data Pointeur vers la structure CapteurI2C_Data_t à remplir
 * @retval CAPTEUR_OK si toutes les lectures sont réussies
 * @retval CAPTEUR_ERROR si une erreur survient lors d'une lecture
 * @note   Lit successivement :
 *          - Température depuis HTS221
 *          - Humidité depuis HTS221
 *          - Pression depuis LPS22HH
 *          Cette fonction est appelée toutes les 10s par la machine d'état (branche 1).
 */
CapteurI2C_Status_t CapteurI2C_ReadAll(CapteurI2C_Data_t *data)
{
    if (data == NULL) return CAPTEUR_ERROR;

    /* Initialiser les valeurs */
    data->temperature_hts = 0;
    data->humidity = 0;
    data->pressure = 0;

    /* Lire toutes les valeurs (ignorer les erreurs individuelles) */
    CapteurI2C_ReadTemperatureHTS(&data->temperature_hts);
    CapteurI2C_ReadHumidity(&data->humidity);
    CapteurI2C_ReadPressure(&data->pressure);

    return CAPTEUR_OK;
}
