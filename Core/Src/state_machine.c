/**
 ******************************************************************************
 * @file    state_machine.c
 * @brief   Implémentation de la machine d'état principale (Grafcet)
 * @note    Cette machine d'état respecte exactement le diagramme Grafcet fourni :
 *          
 *          - 4 états principaux : INIT, DEBUT, ATT, SLEEP
 *          - 6 branches mutuellement exclusives dans l'état ATT (avec priorités)
 *          - Flux de données : Acquisition → Conversion → Tableau → Affichage
 *          
 *          Les branches de l'état ATT sont traitées selon leur priorité :
 *          1. Flag_T6_I2C (Priorité 1) : Acquisition complète toutes les 10s
 *          2. Flag_T1_Speed (Priorité 2) : Mise à jour vitesse vent
 *          3. Flag_T3_Rain (Priorité 3) : Mise à jour pluviomètre
 *          4. Flag_RTC_Store (Priorité 4) : Sauvegarde SD
 *          5. Flag_Button/Touch (Priorité 5) : Interaction utilisateur
 *          6. Flag_T7_30s (Priorité 6) : Timeout écran → veille
 ******************************************************************************
 */

#include "state_machine.h"
#include "weather_data.h"
#include "data_conversion.h"
#include "capteur_I2C.h"
#include "wind_dir.h"
#include "affichage_ihm.h"
#include "led_status.h"
#include "sd_card.h"
#include "main.h"      /* Pour Led_Bleu_Pin / Led_Verte_Pin / Led_Rouge_Pin */
#include "rtc.h"       /* Pour RTC_WKUP_IRQn */
#include <stdio.h>

/* ============================================================================
 * VARIABLES ET PROTOTYPES
 * ============================================================================ */

/* Prototype de la reconfiguration d'horloge (après sortie de STOP) */
extern void SystemClock_Config(void);

/* État courant de la machine d'état */
static SystemState_t current_state = STATE_INIT;

/* Handles HAL des périphériques (définis dans main.c) */
extern ADC_HandleTypeDef hadc3;      /* ADC pour la girouette */
extern I2C_HandleTypeDef hi2c1;      /* I2C pour les capteurs HTS221/LPS22HH */
extern TIM_HandleTypeDef htim1;      /* TIM1 : Input Capture pour anémomètre */
extern TIM_HandleTypeDef htim3;      /* TIM3 : Input Capture pour pluviomètre */
extern TIM_HandleTypeDef htim6;      /* TIM6 : Timer périodique 10s (acquisition I2C) */
extern TIM_HandleTypeDef htim7;      /* TIM7 : Timer timeout écran 30s */
extern RTC_HandleTypeDef hrtc;       /* RTC : Horloge temps réel */

/* Fonctions utilitaires privées */
static void Print_Log(void);        /* Affiche les données sur UART */
static void Affichage_LCD(void);     /* Met à jour l'affichage LCD */

/* ============================================================================
 * ÉTAT INIT : Configuration initiale
 * ============================================================================ */

/**
 * @brief  État INIT : Configuration initiale du système
 * @note   Cet état est exécuté une seule fois au démarrage.
 *          Il initialise tous les modules nécessaires :
 *          - Variables globales et flags
 *          - Système de LEDs
 *          - Capteurs I2C (HTS221, LPS22HH)
 *          - Affichage LCD
 *          
 *          La carte SD n'est PAS initialisée ici pour éviter tout blocage.
 *          Elle sera initialisée uniquement lors de la première sauvegarde.
 */
static void State_Init(void)
{
    /* Initialisation des variables globales (flags, compteurs, buffer) */
    WeatherData_Init();
    
    /* Initialisation du système de LEDs RGB */
    LED_Status_Init();
    
    /* Désactiver temporairement l'interruption RTC pour éviter de perturber I2C */
    HAL_NVIC_DisableIRQ(RTC_WKUP_IRQn);
    printf("[DEBUG] Interruption RTC_WKUP desactivee temporairement\r\n");
    
    /* NOTE: Initialisation RTC désactivée pour éviter les plantages.
     * Pour tester la carte SD, on utilise le bouton "Sauvegarde" de l'écran tactile
     * car :
     * - Pas de pile de backup pour le RTC (date/heure non persistante)
     * - Évite d'attendre 24h pour tester la sauvegarde automatique
     * 
     * Code d'initialisation RTC commenté :
     */
    /*
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
    
    if (sDate.Year == 0 && sDate.Month == 1 && sDate.Date == 1) {
        printf("RTC: Initialisation date/heure par defaut\r\n");
        sDate.Year = 25;
        sDate.Month = 1;
        sDate.Date = 1;
        sDate.WeekDay = RTC_WEEKDAY_WEDNESDAY;
        sTime.Hours = 0;
        sTime.Minutes = 0;
        sTime.Seconds = 0;
        sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
        sTime.StoreOperation = RTC_STOREOPERATION_RESET;
        
        if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK) {
            printf("ERREUR RTC: Echec configuration heure\r\n");
        }
        if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK) {
            printf("ERREUR RTC: Echec configuration date\r\n");
        }
        
        printf("RTC: Date/heure initialisee a 2025-01-01 00:00:00\r\n");
    } else {
        printf("RTC: Date/heure deja configuree: %04d-%02d-%02d %02d:%02d:%02d\r\n",
               sDate.Year + 2000, sDate.Month, sDate.Date,
               sTime.Hours, sTime.Minutes, sTime.Seconds);
    }
    */
    
    /* Initialisation des capteurs I2C (HTS221 : temp/hum, LPS22HH : pression) */
    if (CapteurI2C_Init(&hi2c1) != CAPTEUR_OK) {
        printf("ERREUR: Capteurs I2C non detectes!\r\n");
        LED_Status_Set(LED_STATE_ERROR);
    }
    
    /* Note: L'interruption RTC reste désactivée car WakeUpCounter=0 cause
       des interruptions trop fréquentes. La sauvegarde SD se fait manuellement. */
    
    /* Initialisation de l'affichage LCD et du système tactile */
    IHM_Init();
    
    /* NOTE: La carte SD n'est PAS initialisée ici pour éviter tout blocage
       au démarrage. Elle sera initialisée uniquement lors de la première
       sauvegarde (branche 4 de l'état ATT, Flag_RTC_Store). */
    
    printf("\r\n=== Station Meteo STM32F746G ===\r\n");
    printf("Etat: INIT termine\r\n\r\n");
    
    /* Passage automatique à l'état DEBUT */
    current_state = STATE_DEBUT;
}

/* ============================================================================
 * ÉTAT DEBUT : Démarrage des timers et interruptions
 * ============================================================================ */

/**
 * @brief  État DEBUT : Démarrage des timers et activation des interruptions
 * @note   Cet état démarre tous les timers nécessaires au fonctionnement :
 *          - TIM1 : Input Capture pour compter les impulsions de l'anémomètre
 *          - TIM3 : Input Capture pour compter les basculements du pluviomètre
 *          - TIM6 : Timer périodique 10s pour déclencher l'acquisition I2C
 *          - TIM7 : Timer périodique 30s pour le timeout écran
 *          
 *          Après le démarrage, passage automatique à l'état ATT.
 */
static void State_Debut(void)
{
    /* Démarrage Timer Input Capture pour anémomètre (TIM1) */
    if (HAL_TIM_IC_Start_IT(&htim1, TIM_CHANNEL_1) == HAL_OK) {
        printf("[INIT] TIM1 (Anemometre) demarre avec succes\r\n");
    } else {
        printf("[ERREUR] TIM1 (Anemometre) echec demarrage\r\n");
    }
    
    /* Démarrage Timer Input Capture pour pluviomètre (TIM3) */
    if (HAL_TIM_IC_Start_IT(&htim3, TIM_CHANNEL_1) == HAL_OK) {
        printf("[INIT] TIM3 (Pluviometre) demarre avec succes\r\n");
        printf("[INIT] TIM3 - Broche PB4 active, attente de clics...\r\n");
        
        /* Test: Lire l'état initial de PB4 */
        GPIO_PinState pin_state = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4);
        printf("[INIT] TIM3 - Etat initial PB4: %s\r\n", 
               (pin_state == GPIO_PIN_SET) ? "HIGH (3.3V)" : "LOW (0V)");
        printf("[INIT] TIM3 - Configuration: Front DESCENDANT (FALLING)\r\n");
        printf("[INIT] TIM3 - Filtre: 0 (pas de filtrage)\r\n\r\n");
    } else {
        printf("[ERREUR] TIM3 (Pluviometre) echec demarrage\r\n");
    }
    
    /* Démarrage Timer périodique I2C (TIM6 - 10s) */
    HAL_TIM_Base_Start_IT(&htim6);
    
    /* Démarrage Timer timeout écran (TIM7 - 30s) */
    HAL_TIM_Base_Start_IT(&htim7);
    
    printf("Etat: DEBUT - Timers actives\r\n\r\n");
    
    /* Passage à l'état ATT */
    current_state = STATE_ATT;
}

/* ============================================================================
 * FONCTIONS UTILITAIRES
 * ============================================================================ */

/**
 * @brief  Affiche la dernière mesure valide sur l'UART (pour debug/monitoring)
 * @note   Récupère la dernière mesure du buffer et l'affiche de manière formatée
 *          avec toutes les valeurs : température, humidité, pression, vent, pluie
 */
static void Print_Log(void)
{
    const WeatherData_t *last = WeatherData_GetLast();
    if (last != NULL && last->data_valid) {
        /* Convertir direction en chaîne */
        wind_dir_t dir = (wind_dir_t)last->wind_direction;
        const char* dirStr = WindDir_ToString(dir);
        
        /* Calculer l'angle en degrés */
        uint16_t dirDegrees = 0;
        switch (dir) {
            case WIND_N:  dirDegrees = 0; break;
            case WIND_NE: dirDegrees = 45; break;
            case WIND_E:  dirDegrees = 90; break;
            case WIND_SE: dirDegrees = 135; break;
            case WIND_S:  dirDegrees = 180; break;
            case WIND_SW: dirDegrees = 225; break;
            case WIND_W:  dirDegrees = 270; break;
            case WIND_NW: dirDegrees = 315; break;
            default: dirDegrees = 0; break;
        }
        
        /* Affichage formaté et structuré */
        printf("\r\n=== Mesure Meteo ===\r\n");
        printf("  Temperature : %6.1f °C\r\n", last->temperature);
        printf("  Humidite    : %6.1f %%\r\n", last->humidity);
        printf("  Pression    : %6.1f hPa\r\n", last->pressure);
        printf("  Vent        : %6.1f km/h\r\n", last->wind_speed);
        printf("  Direction   : %2s (%3d°)\r\n", dirStr, dirDegrees);
        printf("  Pluie       : %6.2f mm\r\n", last->rainfall);
        printf("====================\r\n");
    }
}


/**
 * @brief  Met à jour l'affichage LCD avec la dernière mesure valide
 * @note   Récupère la dernière mesure du buffer et met à jour l'écran LCD
 *          via IHM_Update(). Ne fait rien si l'écran est en veille (system_sleeping=1)
 */
static void Affichage_LCD(void)
{
    if (!system_sleeping) {
        const WeatherData_t *last = WeatherData_GetLast();
        if (last != NULL && last->data_valid) {
            /* Convertir direction en chaîne pour IHM */
            wind_dir_t dir = (wind_dir_t)last->wind_direction;
            IHM_Update(last->temperature,
                       last->humidity,
                       last->pressure,
                       last->wind_speed,
                       WindDir_ToString(dir),
                       last->rainfall);
        }
    }
}

/* ============================================================================
 * ÉTAT ATT : Attente principale avec traitement des événements
 * ============================================================================ */

/**
 * @brief  État ATT : Attente et traitement des événements selon les priorités
 * @note   Cet état est exécuté en boucle et traite les 6 branches mutuellement
 *          exclusives selon leur priorité (1 = plus haute, 6 = plus basse).
 *          
 *          La variable irq_processed garantit qu'une seule branche est traitée
 *          par cycle, même si plusieurs flags sont actifs simultanément.
 */
static void State_Att(void)
{
    /* Variables locales pour le traitement des mesures */
    CapteurI2C_Data_t raw_i2c_data;  /* Données brutes des capteurs I2C */
    uint32_t adc_raw;                 /* Valeur ADC brute de la girouette */
    wind_dir_t wind_dir;              /* Direction du vent convertie */
    uint8_t irq_processed = 0;        /* Flag pour éviter plusieurs traitements par cycle */
    
    /* ===== BRANCHE 1: Flag_T6_I2C (Priorité 1 - La plus haute) =====
     * Déclenchée toutes les 10s par TIM6
     * Acquisition complète : I2C (temp/hum/pres) + ADC (direction) + Speed + Pluie
     */
    if (Flag_T6_I2C && !irq_processed) {
        irq_processed = 1;
        Flag_T6_I2C = 0;
        
        /* LED bleue clignotante : acquisition en cours */
        LED_Status_Set(LED_STATE_ACQUISITION);
        
        /* Étape T6.a : Acquisition des capteurs I2C (HTS221 et LPS22HH) */
        CapteurI2C_ReadAll(&raw_i2c_data);
        
        /* Étape T6.b : Conversion des données I2C brutes vers valeurs physiques */
        WeatherData_t temp_measurement;  /* Variable temporaire non-volatile pour éviter les accès volatiles */
        Fct_Conversion_I2C(&raw_i2c_data, &temp_measurement);
        
        /* Acquisition complémentaire : direction vent (ADC) et compteurs (vitesse/pluie) */
        adc_raw = WindDir_ReadRaw(&hadc3);
        
        /* Affichage des valeurs brutes avant conversion */
        float voltage_raw = WindDir_RawToVoltage(adc_raw);
        printf("[DEBUG ADC] Valeur brute: %4lu (0x%03lX) -> Tension: %5.3f V\r\n", 
               adc_raw, adc_raw, voltage_raw);
        
        /* Vérifier si la valeur est valide (entre 0V et 3.3V avec marge) */
        if (voltage_raw < 0.0f || voltage_raw > 3.5f) {
            printf("[WARNING ADC] Tension hors plage valide (0-3.5V): %.3f V - Signal peut etre flottant\r\n", voltage_raw);
        }
        
        wind_dir = Fct_Conversion_ADC(adc_raw);
        temp_measurement.wind_direction = (uint16_t)wind_dir;
        
        /* Afficher la direction détectée */
        const char* dirStr = WindDir_ToString(wind_dir);
        printf("[DEBUG ADC] Direction detectee: %s\r\n", dirStr);
        /* Lecture et conversion vitesse */
        if (NB_Speed > 0) {
            printf("[DEBUG SPEED] Lecture compteur: %lu clics -> %.2f km/h\r\n", 
                   NB_Speed, Fct_Conversion_Speed(NB_Speed));
        }
        temp_measurement.wind_speed = Fct_Conversion_Speed(NB_Speed);
        NB_Speed = 0;  // Reset compteur
        
        /* Lecture et conversion pluie */
        if (NB_Pluie > 0) {
            printf("[DEBUG RAIN] Lecture compteur: %lu clics -> %.2f mm\r\n", 
                   NB_Pluie, Fct_Conversion_Pluie(NB_Pluie));
        }
        temp_measurement.rainfall = Fct_Conversion_Pluie(NB_Pluie);
        NB_Pluie = 0;  // Reset compteur
        
        /* T6.c: Envoie_Valeur au tableau de mesure */
        RTC_TimeTypeDef sTime;
        RTC_DateTypeDef sDate;
        HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
        HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
        temp_measurement.time = sTime;
        temp_measurement.date = sDate;
        temp_measurement.data_valid = 1;
        
        /* Copier dans current_measurement (volatile) */
        current_measurement = temp_measurement;
        
        WeatherData_AddToBuffer();
        
        /* LED VERT: Lecture tableau finie, tout OK */
        LED_Status_Set(LED_STATE_OK);
        
        /* FIN Flag_T6_I2C → Print_Log, Affichage_LCD */
        Print_Log();
        Affichage_LCD();
    }
    
    /* ===== BRANCHE 2: NOT(Flag_T6_I2C) AND Flag_T1_Speed (Priorité 2) ===== */
    else if (!Flag_T6_I2C && Flag_T1_Speed && !irq_processed) {
        irq_processed = 1;
        Flag_T1_Speed = 0;
        
        /* LED bleue clignotante : acquisition en cours */
        LED_Status_Set(LED_STATE_ACQUISITION);
        
        /* Étape T1.a : Acquisition de la direction vent (ADC) et copie de la mesure courante */
        WeatherData_t temp_measurement = current_measurement;  /* Copie non-volatile pour éviter accès volatiles multiples */
        adc_raw = WindDir_ReadRaw(&hadc3);
        
        /* Debug : affichage des valeurs brutes avant conversion */
        float voltage_raw = WindDir_RawToVoltage(adc_raw);
        printf("[DEBUG ADC] Valeur brute: %4lu (0x%03lX) -> Tension: %5.3f V\r\n", 
               adc_raw, adc_raw, voltage_raw);
        
        /* Vérification de validité de la tension (doit être entre 0V et 3.3V) */
        if (voltage_raw < 0.0f || voltage_raw > 3.5f) {
            printf("[WARNING ADC] Tension hors plage valide (0-3.5V): %.3f V - Signal peut etre flottant\r\n", voltage_raw);
        }
        
        /* Conversion ADC → direction du vent */
        wind_dir = Fct_Conversion_ADC(adc_raw);
        temp_measurement.wind_direction = (uint16_t)wind_dir;
        
        /* Debug : affichage de la direction détectée */
        const char* dirStr = WindDir_ToString(wind_dir);
        printf("[DEBUG ADC] Direction detectee: %s\r\n", dirStr);
        
        /* Étape T2.a : Conversion du compteur d'impulsions → vitesse du vent (km/h) */
        if (NB_Speed > 0) {
            printf("[DEBUG SPEED] Lecture compteur: %lu clics -> %.2f km/h\r\n", 
                   NB_Speed, Fct_Conversion_Speed(NB_Speed));
        }
        temp_measurement.wind_speed = Fct_Conversion_Speed(NB_Speed);
        NB_Speed = 0;  /* Reset du compteur après lecture */
        
        /* Étape T2.b : Conversion déjà effectuée (ADC → direction, compteur → vitesse) */
        
        /* Étape T3.d : Ajout de la mesure au tableau avec horodatage */
        RTC_TimeTypeDef sTime;
        RTC_DateTypeDef sDate;
        HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
        HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
        temp_measurement.time = sTime;
        temp_measurement.date = sDate;
        temp_measurement.data_valid = 1;
        current_measurement = temp_measurement;  /* Copier vers variable volatile globale */
        WeatherData_AddToBuffer();
        
        /* LED verte fixe : acquisition terminée avec succès */
        LED_Status_Set(LED_STATE_OK);
        
        /* Actions finales : affichage sur UART et mise à jour LCD */
        Print_Log();
        Affichage_LCD();
    }
    
    /* ===== BRANCHE 3: Flag_T3_Rain (Priorité 3)
     * Déclenchée par TIM3 (Input Capture) quand un basculement pluviomètre est détecté
     * Met à jour uniquement la quantité de pluie
     */
    else if (!Flag_T6_I2C && !Flag_T1_Speed && Flag_T3_Rain && !irq_processed) {
        irq_processed = 1;
        Flag_T3_Rain = 0;
        
        /* T3.a: Acquisition NB_Pluie */
        /* NB_Pluie est déjà incrémenté dans le callback TIM3 */
        
        /* T3.b: Fct_Calcul (Conversion pluie) */
        WeatherData_t temp_measurement = current_measurement;  // Copie non-volatile
        if (NB_Pluie > 0) {
            printf("[DEBUG RAIN] Lecture compteur: %lu clics -> %.2f mm\r\n", 
                   NB_Pluie, Fct_Conversion_Pluie(NB_Pluie));
        }
        temp_measurement.rainfall = Fct_Conversion_Pluie(NB_Pluie);
        NB_Pluie = 0;  // Reset compteur
        
        /* T3.c: Envoie au tableau de mesure */
        RTC_TimeTypeDef sTime;
        RTC_DateTypeDef sDate;
        HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
        HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
        temp_measurement.time = sTime;
        temp_measurement.date = sDate;
        temp_measurement.data_valid = 1;
        current_measurement = temp_measurement;  // Copier vers volatile
        WeatherData_AddToBuffer();
        
        /* LED VERT: Lecture tableau finie, tout OK */
        LED_Status_Set(LED_STATE_OK);
        
        /* FIN Flag_T3_Rain → Print_Log, Affichage_LCD */
        Print_Log();
        Affichage_LCD();
    }
    
    /* ===== BRANCHE 4: Flag_RTC_Store (Priorité 4)
     * Déclenchée manuellement via le bouton "Sauvegarde" de l'IHM
     * Sauvegarde toutes les mesures du buffer dans un fichier CSV sur la carte SD
     */
    else if (Flag_RTC_Store && !irq_processed) {
        irq_processed = 1;
        Flag_RTC_Store = 0;
        
        printf("Machine d'etat: Branche 4 - Sauvegarde SD declenchee\r\n");
        
        /* LED bleue clignotante : sauvegarde en cours */
        LED_Status_Set(LED_STATE_ACQUISITION);
        LED_Status_Update();  /* Feedback visuel immédiat */
        
        /* Étape RTC.a : Le tableau measurement_buffer est déjà disponible globalement */
        
        /* Étape RTC.b : Écriture de toutes les mesures dans un fichier CSV sur la carte SD */
        SD_Card_Status_t sd_status = SD_Card_SaveData(measurement_buffer, measurement_count);
        
        if (sd_status == SD_CARD_OK) {
            printf("Sauvegarde SD: OK - %d mesures sauvegardees en CSV\r\n", measurement_count);
            /* LED verte clignotante : sauvegarde réussie */
            LED_Status_Set(LED_STATE_SAVE_SUCCESS);
            
            /* Réinitialiser le buffer après sauvegarde réussie (optionnel) */
            WeatherData_ResetBuffer();
        } else {
            printf("ERREUR SD: Sauvegarde echouee (code: %d)\r\n", sd_status);
            /* LED rouge clignotante : erreur de sauvegarde */
            LED_Status_Set(LED_STATE_ERROR);
        }
        
        LED_Status_Update();  /* Feedback visuel immédiat */
        
        /* Fin de la branche : retour à l'état ATT (pas d'affichage UART/LCD) */
    }
    
    /* ===== BRANCHE 5: Flag_Button ou Flag_Touch (Priorité 5)
     * Déclenchée par appui sur le bouton utilisateur ou touch sur l'écran
     * Réveille l'écran si en veille, reset le timeout 30s, affiche les données
     */
    else if (!Flag_T6_I2C && !Flag_T1_Speed && !Flag_T3_Rain && !Flag_RTC_Store &&
             (Flag_Button || Flag_Touch) && !irq_processed) {
        irq_processed = 1;
        Flag_Button = 0;
        Flag_Touch  = 0;

        /* LED bleue fixe : interaction utilisateur détectée */
        HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOH, Led_Verte_Pin | Led_Rouge_Pin, GPIO_PIN_RESET);
        
        /* Action R.A : Reset du timer de timeout écran (TIM7) */
        __HAL_TIM_SET_COUNTER(&htim7, 0);
        
        /* Si l'écran était en veille, le réveiller */
        if (system_sleeping) {
            /* BSP_LCD_DisplayOn(); */  /* Décommenter si nécessaire */
            system_sleeping = 0;
            printf("Ecran reveille!\r\n");
            current_state = STATE_ATT;  /* S'assurer qu'on est en état ATT */
        }
        
        /* Actions finales : affichage sur UART et mise à jour LCD */
        Print_Log();
        Affichage_LCD();
    }
    
    /* ===== BRANCHE 6: Flag_T7_30s (Priorité 6 - La plus basse)
     * Déclenchée par TIM7 après 30s d'inactivité
     * Met l'écran en veille et passe en mode SLEEP (basse consommation)
     */
    else if (!Flag_T6_I2C && !Flag_T1_Speed && !Flag_T3_Rain && !Flag_RTC_Store && !Flag_Button && Flag_T7_30s && !irq_processed) {
        irq_processed = 1;
        Flag_T7_30s = 0;
        
        /* Étape S.a : Mise en veille de l'écran */
        /* BSP_LCD_DisplayOff(); */  /* Décommenter si nécessaire */
        system_sleeping = 1;
        printf("Ecran en veille...\r\n");

        /* LED rouge clignotante : mode veille actif */
        LED_Status_Set(LED_STATE_ERROR);
        
        /* Étape S.b : Passage en mode SLEEP (basse consommation) */
        current_state = STATE_SLEEP;
        
        /* Fin de la branche : pas d'affichage UART/LCD, passage direct en SLEEP */
    }
}

/* ============================================================================
 * ÉTAT SLEEP : Mode veille basse consommation
 * ============================================================================ */

/**
 * @brief  État SLEEP : Mode veille basse consommation
 * @note   Dans cet état, l'écran est éteint et le système entre en mode STOP
 *          pour économiser l'énergie. Le système se réveille automatiquement
 *          sur une interruption (bouton, touch, RTC, etc.).
 *          
 *          Au réveil :
 *          - Reconfiguration de l'horloge système
 *          - Réactivation de l'écran
 *          - Retour à l'état ATT
 */
static void State_Sleep(void)
{
    /* Vérifier si une demande de réveil est présente (bouton ou touch) */
    if (Flag_Button || Flag_Touch) {
        Flag_Button = 0;
        Flag_Touch = 0;
        
        /* Reconfigurer l'horloge système après la sortie du mode STOP */
        SystemClock_Config();

        /* Réactiver l'écran */
        /* BSP_LCD_DisplayOn(); */  /* Décommenter si nécessaire */
        system_sleeping = 0;
        printf("Ecran reveille!\r\n");

        /* LED bleue fixe : réveil détecté */
        HAL_GPIO_WritePin(GPIOH, Led_Bleu_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOH, Led_Verte_Pin | Led_Rouge_Pin, GPIO_PIN_RESET);
        
        /* Retour à l'état ATT */
        current_state = STATE_ATT;
    }
    
    /* Si aucune demande de réveil, entrer en mode STOP (basse consommation)
       La CPU se réveillera automatiquement sur une interruption (bouton, touch, RTC, etc.) */
    if (!Flag_Button && !Flag_Touch) {
        HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);
    }
}

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Exécute un cycle de la machine d'état
 * @note   Cette fonction doit être appelée en boucle dans la fonction main().
 *          Elle gère :
 *          - La détection tactile (si en état ATT)
 *          - L'exécution de la logique de l'état courant
 *          - La mise à jour des LEDs (clignotements)
 */
void StateMachine_Run(void)
{
    /* Gérer le tactile en polling (uniquement dans l'état ATT) */
    if (current_state == STATE_ATT) {
        IHM_HandleTouch();  /* Détecte les appuis tactiles et change de page si nécessaire */
    }
    
    /* Exécuter la logique de l'état courant */
    switch (current_state) {
        case STATE_INIT:
            State_Init();
            break;
        case STATE_DEBUT:
            State_Debut();
            break;
        case STATE_ATT:
            State_Att();
            break;
        case STATE_SLEEP:
            State_Sleep();
            break;
        default:
            /* État invalide : retour à l'état initial */
            current_state = STATE_INIT;
            break;
    }

    /* Mettre à jour les LEDs (clignotements) après la logique d'état
       pour prendre en compte les éventuels changements de LED_State */
    LED_Status_Update();
}

/**
 * @brief  Récupère l'état actuel de la machine d'état
 * @retval État courant (STATE_INIT, STATE_DEBUT, STATE_ATT, ou STATE_SLEEP)
 */
SystemState_t StateMachine_GetState(void)
{
    return current_state;
}

/**
 * @brief  Force un changement d'état (utilisé pour debug ou réinitialisation)
 * @param  new_state Nouvel état à définir
 * @note   Attention : utiliser avec précaution, peut perturber le fonctionnement normal
 */
void StateMachine_SetState(SystemState_t new_state)
{
    current_state = new_state;
}
