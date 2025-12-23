/**
 ******************************************************************************
 * @file    affichage_ihm.h
 * @brief   Interface Homme-Machine (IHM) pour l'affichage LCD et la gestion tactile
 * @note    Ce module gère l'affichage des données météo sur l'écran LCD 480x272
 *          et la navigation tactile entre les différentes pages.
 *          
 *          Pages disponibles:
 *          - PAGE_I2C   : Affichage des capteurs I2C (Température, Humidité, Pression)
 *          - PAGE_VENT  : Affichage des données vent (Direction + Vitesse)
 *          - PAGE_PLUIE : Affichage du pluviomètre
 *          
 *          Modes d'affichage:
 *          - FOOTER_NORMAL : Affichage normal avec footer (Graph 24h / Sauvegarde)
 *          - FOOTER_GRAPH  : Affichage du graphique 24h avec 3 courbes (Temp, Hum, Pres)
 ******************************************************************************
 */

#ifndef __AFFICHAGE_IHM_H
#define __AFFICHAGE_IHM_H

#include "stm32f7xx_hal.h"

/**
 * @brief  Énumération des pages d'affichage disponibles
 */
typedef enum {
    PAGE_I2C = 0,      /* Page capteurs I2C (Température, Humidité, Pression) */
    PAGE_VENT,         /* Page vent (Direction + Vitesse) */
    PAGE_PLUIE         /* Page pluviomètre */
} IHM_Page_t;

/**
 * @brief  Énumération des modes d'affichage du footer
 */
typedef enum {
    FOOTER_NORMAL = 0,     /* Mode normal : affichage des pages avec footer */
    FOOTER_GRAPH,          /* Mode graphique : affichage du graphique 24h */
    FOOTER_SAVE_SD         /* Mode sauvegarde : non utilisé (remplacé par action directe) */
} IHM_FooterMode_t;

/**
 * @brief  Initialise l'affichage LCD et le système tactile
 * @note   Configure le LCD 480x272, initialise le tactile, et affiche la première page (I2C)
 */
void IHM_Init(void);

/**
 * @brief  Change directement de page d'affichage
 * @param  page Page à afficher (PAGE_I2C, PAGE_VENT, ou PAGE_PLUIE)
 * @note   Redessine immédiatement l'écran avec la page demandée
 */
void IHM_SetPage(IHM_Page_t page);

/**
 * @brief  Passe à la page suivante dans l'ordre cyclique
 * @note   Ordre : I2C → VENT → PLUIE → I2C (boucle)
 */
void IHM_NextPage(void);

/**
 * @brief  Met à jour l'affichage avec les nouvelles valeurs des capteurs
 * @param  temp      Température en degrés Celsius (°C)
 * @param  hum       Humidité relative en pourcentage (%)
 * @param  pres      Pression atmosphérique en hectopascals (hPa)
 * @param  windSpeed Vitesse du vent en kilomètres par heure (km/h)
 * @param  windDir   Direction du vent sous forme de chaîne ("N", "NE", "E", etc.)
 * @param  rain      Quantité de pluie en millimètres (mm)
 * @note   Sauvegarde les valeurs et redessine la page courante avec les nouvelles données
 */
void IHM_Update(float temp, float hum, float pres, 
                float windSpeed, const char* windDir, float rain);

/**
 * @brief  Gère les interactions tactiles (changement de page, footer, sauvegarde)
 * @note   Cette fonction doit être appelée périodiquement dans la boucle principale.
 *          Elle détecte les appuis tactiles et déclenche les actions appropriées :
 *          - Touch zone principale : changement de page (si FOOTER_NORMAL) ou retour normal (si FOOTER_GRAPH)
 *          - Touch footer gauche : affichage du graphique 24h
 *          - Touch footer droit : déclenchement de la sauvegarde SD (Flag_RTC_Store = 1)
 */
void IHM_HandleTouch(void);

#endif /* __AFFICHAGE_IHM_H */

