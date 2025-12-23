/**
 ******************************************************************************
 * @file    affichage_ihm.c
 * @brief   Implémentation de l'Interface Homme-Machine (IHM) pour la Station Météo
 * @note    Ce module gère l'affichage des données météo sur l'écran LCD tactile
 *          et la navigation entre les différentes pages d'affichage.
 *          
 *          Architecture :
 *          - 3 pages principales : I2C (temp/hum/pres), VENT (dir/vitesse), PLUIE
 *          - 1 mode graphique : Graphique 24h avec 3 courbes (Temp rouge, Hum bleu, Pres vert)
 *          - Footer avec 2 boutons tactiles : Graph 24h (gauche) et Sauvegarde SD (droite)
 ******************************************************************************
 */

#include "affichage_ihm.h"
#include "weather_data.h"
#include "STM32746G-Discovery/stm32746g_discovery_lcd.h"
#include "STM32746G-Discovery/stm32746g_discovery_ts.h"
#include <stdio.h>
#include <string.h>

/* ============================================================================
 * CONSTANTES
 * ============================================================================ */

/* Dimensions de l'écran LCD (RK043FN48H) */
static const uint16_t lcd_width = 480;   /* Largeur en pixels */
static const uint16_t lcd_height = 272;  /* Hauteur en pixels */

/* ============================================================================
 * VARIABLES PRIVÉES
 * ============================================================================ */

/* État de l'affichage */
static IHM_Page_t currentPage = PAGE_I2C;        /* Page actuellement affichée */
static IHM_FooterMode_t footerMode = FOOTER_NORMAL;  /* Mode d'affichage du footer */

/* Gestion du tactile */
static TS_StateTypeDef TS_State;         /* État du tactile (position, détection) */
static uint32_t lastTouchTick = 0;       /* Timestamp du dernier appui (anti-rebond) */

/* Données des capteurs (mises à jour via IHM_Update) */
static float s_temp = 0.0f;              /* Température en °C */
static float s_hum = 0.0f;               /* Humidité en % */
static float s_pres = 0.0f;              /* Pression en hPa */
static float s_windSpeed = 0.0f;         /* Vitesse du vent en km/h */
static char s_windDir[4] = "N";         /* Direction du vent (chaîne : "N", "NE", etc.) */
static uint16_t s_windDirDegrees = 0;    /* Angle de la direction en degrés (0-359) */
static float s_rain = 0.0f;              /* Pluie en mm */

/* ============================================================================
 * FONCTIONS PRIVÉES
 * ============================================================================ */

/**
 * @brief  Dessine l'en-tête de la page avec le titre
 * @param  title    Texte du titre à afficher
 * @param  bgColor  Couleur de fond de l'en-tête
 * @note   L'en-tête occupe les 50 premiers pixels en haut de l'écran
 */
static void DrawHeader(const char* title, uint32_t bgColor) {
    BSP_LCD_SetTextColor(bgColor);
    BSP_LCD_FillRect(0, 0, lcd_width, 50);
    
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DrawHLine(0, 49, lcd_width);
    
    BSP_LCD_SetFont(&Font24);
    BSP_LCD_SetBackColor(bgColor);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DisplayStringAt(0, 15, (uint8_t*)title, CENTER_MODE);
}

/**
 * @brief  Dessine le footer avec les 2 boutons tactiles
 * @note   Le footer occupe les 50 derniers pixels en bas de l'écran.
 *          Il contient 2 boutons :
 *          - Bloc gauche (cyan) : "Graph 24h" → passe en mode graphique
 *          - Bloc droit (jaune) : "Sauvegarde" → déclenche la sauvegarde SD
 */
static void DrawFooter(void) {
    /* Fond du footer */
    BSP_LCD_SetTextColor(LCD_COLOR_DARKGRAY);
    BSP_LCD_FillRect(0, lcd_height - 50, lcd_width, 50);
    
    /* Ligne de séparation */
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DrawHLine(0, lcd_height - 50, lcd_width);
    
    /* Calcul des dimensions des 2 blocs */
    uint16_t blockWidth = lcd_width / 2;
    uint16_t footerY = lcd_height - 50;
    uint16_t margin = 3;  /* Marge entre les blocs */
    
    BSP_LCD_SetFont(&Font12);
    BSP_LCD_SetBackColor(LCD_COLOR_DARKGRAY);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    
    /* Bloc 1: Graphique 24h - Position: 0 à blockWidth */
    uint16_t bloc1_x = margin;
    uint16_t bloc1_width = blockWidth - 2*margin;
    BSP_LCD_SetTextColor(LCD_COLOR_CYAN);
    BSP_LCD_FillRect(bloc1_x, footerY + 5, bloc1_width, 40);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DrawRect(bloc1_x, footerY + 5, bloc1_width, 40);
    /* Afficher le texte dans le bloc 1 */
    BSP_LCD_SetBackColor(LCD_COLOR_CYAN);
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    uint16_t bloc1_text_x = bloc1_x + 5;
    uint16_t bloc1_text_y = footerY + 5 + 12;  /* légèrement sous le haut du bloc */
    BSP_LCD_DisplayStringAt(bloc1_text_x, bloc1_text_y, (uint8_t*)"Graph 24h", LEFT_MODE);
    
    /* Bloc 2: Sauvegarde SD - Position: blockWidth à lcd_width */
    uint16_t bloc2_x = blockWidth + margin;
    uint16_t bloc2_width = blockWidth - 2*margin;
    BSP_LCD_SetTextColor(LCD_COLOR_YELLOW);
    BSP_LCD_FillRect(bloc2_x, footerY + 5, bloc2_width, 40);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DrawRect(bloc2_x, footerY + 5, bloc2_width, 40);
    /* Afficher le texte dans le bloc 2 */
    BSP_LCD_SetBackColor(LCD_COLOR_YELLOW);
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    uint16_t bloc2_text_x = bloc2_x + 5;
    uint16_t bloc2_text_y = footerY + 5 + 12;
    BSP_LCD_DisplayStringAt(bloc2_text_x, bloc2_text_y, (uint8_t*)"Sauvegarde", LEFT_MODE);
}

/**
 * @brief  Affiche une valeur avec son label et son unité dans un bloc coloré
 * @param  y       Position verticale du bloc (en pixels depuis le haut)
 * @param  label   Texte du label (ex: "Temperature")
 * @param  value   Valeur numérique formatée en chaîne (ex: "25.5")
 * @param  unit    Unité de mesure (ex: "C", "%", "hPa")
 * @param  bgColor Couleur de fond du bloc
 * @note   Le bloc fait 50 pixels de hauteur et occupe presque toute la largeur
 */
static void DrawValue(uint16_t y, const char* label, const char* value, 
                      const char* unit, uint32_t bgColor) {
    char text[50];
    
    BSP_LCD_SetTextColor(bgColor);
    BSP_LCD_FillRect(20, y, lcd_width - 40, 50);
    
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DrawRect(20, y, lcd_width - 40, 50);
    
    BSP_LCD_SetFont(&Font16);
    BSP_LCD_SetBackColor(bgColor);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DisplayStringAt(30, y + 5, (uint8_t*)label, LEFT_MODE);
    
    BSP_LCD_SetFont(&Font24);
    sprintf(text, "%s %s", value, unit);
    BSP_LCD_DisplayStringAt(30, y + 22, (uint8_t*)text, LEFT_MODE);
}

/**
 * @brief  Dessine la page d'affichage des capteurs I2C
 * @note   Affiche 3 valeurs :
 *          - Température (°C) en haut
 *          - Humidité (%) au milieu
 *          - Pression (hPa) en bas
 *          Fond bleu avec header bleu foncé
 */
static void DrawPageI2C(void) {
    char val[20];
    
    /* Fond */
    BSP_LCD_Clear(LCD_COLOR_BLUE);
    
    /* Header */
    DrawHeader("Capteurs I2C", LCD_COLOR_DARKBLUE);
    
    /* Température */
    sprintf(val, "%.1f", s_temp);
    DrawValue(60, "Temperature", val, "C", LCD_COLOR_DARKRED);
    
    /* Humidité */
    sprintf(val, "%.1f", s_hum);
    DrawValue(120, "Humidite", val, "%", LCD_COLOR_DARKCYAN);
    
    /* Pression */
    sprintf(val, "%.1f", s_pres);
    DrawValue(180, "Pression", val, "hPa", LCD_COLOR_DARKGREEN);
    
    /* Footer */
    DrawFooter();
}

/**
 * @brief  Convertit une direction de vent (chaîne) en angle en degrés
 * @param  dir Chaîne représentant la direction ("N", "NE", "E", "SE", "S", "SW", "W", "NW")
 * @retval Angle en degrés (0 = Nord, 90 = Est, 180 = Sud, 270 = Ouest)
 * @note   Retourne 0 si la direction n'est pas reconnue
 */
static uint16_t WindDirToDegrees(const char* dir) {
    if (strcmp(dir, "N") == 0) return 0;
    else if (strcmp(dir, "NE") == 0) return 45;
    else if (strcmp(dir, "E") == 0) return 90;
    else if (strcmp(dir, "SE") == 0) return 135;
    else if (strcmp(dir, "S") == 0) return 180;
    else if (strcmp(dir, "SW") == 0) return 225;
    else if (strcmp(dir, "W") == 0) return 270;
    else if (strcmp(dir, "NW") == 0) return 315;
    else return 0;
}

/**
 * @brief  Dessine un bloc d'affichage pour la direction du vent
 * @param  y      Position verticale du bloc (en pixels depuis le haut)
 * @param  height Hauteur du bloc (en pixels)
 * @note   Affiche :
 *          - Le label "Direction du Vent"
 *          - La direction en grand (ex: "N", "NE") au centre
 *          - L'angle en degrés (ex: "0°")
 *          - La description textuelle (ex: "Nord")
 */
static void DrawWindDirection(uint16_t y, uint16_t height) {
    char text[50];
    uint16_t boxWidth = lcd_width - 40;
    uint16_t boxX = 20;
    
    /* Fond du bloc direction */
    BSP_LCD_SetTextColor(LCD_COLOR_DARKCYAN);
    BSP_LCD_FillRect(boxX, y, boxWidth, height);
    
    /* Bordure */
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DrawRect(boxX, y, boxWidth, height);
    
    /* Label "Direction" */
    BSP_LCD_SetFont(&Font16);
    BSP_LCD_SetBackColor(LCD_COLOR_DARKCYAN);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DisplayStringAt(boxX + 10, y + 5, (uint8_t*)"Direction du Vent", LEFT_MODE);
    
    /* Nom de la direction (N, NE, E, etc.) - Grand et centré */
    BSP_LCD_SetFont(&Font24);
    BSP_LCD_SetBackColor(LCD_COLOR_DARKCYAN);
    BSP_LCD_SetTextColor(LCD_COLOR_YELLOW);
    BSP_LCD_DisplayStringAt(0, y + 30, (uint8_t*)s_windDir, CENTER_MODE);
    
    /* Angle en degrés - Sous la direction */
    sprintf(text, "%d°", s_windDirDegrees);
    BSP_LCD_SetFont(&Font20);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DisplayStringAt(0, y + 60, (uint8_t*)text, CENTER_MODE);
    
    /* Description textuelle de la direction */
    const char* dirDesc = "";
    if (strcmp(s_windDir, "N") == 0) dirDesc = "Nord";
    else if (strcmp(s_windDir, "NE") == 0) dirDesc = "Nord-Est";
    else if (strcmp(s_windDir, "E") == 0) dirDesc = "Est";
    else if (strcmp(s_windDir, "SE") == 0) dirDesc = "Sud-Est";
    else if (strcmp(s_windDir, "S") == 0) dirDesc = "Sud";
    else if (strcmp(s_windDir, "SW") == 0) dirDesc = "Sud-Ouest";
    else if (strcmp(s_windDir, "W") == 0) dirDesc = "Ouest";
    else if (strcmp(s_windDir, "NW") == 0) dirDesc = "Nord-Ouest";
    
    BSP_LCD_SetFont(&Font16);
    BSP_LCD_SetTextColor(LCD_COLOR_LIGHTGRAY);
    BSP_LCD_DisplayStringAt(0, y + 85, (uint8_t*)dirDesc, CENTER_MODE);
}

/**
 * @brief  Dessine la page d'affichage des données du vent
 * @note   Affiche :
 *          - Direction du vent (avec angle et description) en haut
 *          - Vitesse du vent (km/h) en bas
 *          Fond vert avec header vert foncé
 */
static void DrawPageVent(void) {
    char val[20];
    
    /* Fond */
    BSP_LCD_Clear(LCD_COLOR_GREEN);
    
    /* Header */
    DrawHeader("Capteurs Vent", LCD_COLOR_DARKGREEN);
    
    /* Direction - Affichage amélioré */
    DrawWindDirection(60, 110);
    
    /* Vitesse */
    sprintf(val, "%.1f", s_windSpeed);
    DrawValue(180, "Vitesse", val, "km/h", LCD_COLOR_DARKYELLOW);
    
    /* Footer */
    DrawFooter();
}

/**
 * @brief  Dessine la page d'affichage du pluviomètre
 * @note   Affiche la quantité de pluie en millimètres (mm)
 *          Fond cyan avec header cyan foncé
 */
static void DrawPagePluie(void) {
    char val[20];
    
    /* Fond */
    BSP_LCD_Clear(LCD_COLOR_CYAN);
    
    /* Header */
    DrawHeader("Pluviometre", LCD_COLOR_DARKCYAN);
    
    /* Pluie */
    sprintf(val, "%.2f", s_rain);
    DrawValue(100, "Precipitation", val, "mm", LCD_COLOR_DARKBLUE);
    
    /* Footer */
    DrawFooter();
}

/**
 * @brief  Dessine le graphique des 24 dernières heures avec 3 courbes
 * @note   Affiche les données des 144 dernières mesures (1 mesure toutes les 10s = 24h)
 *          avec 3 courbes superposées :
 *          - Température en ROUGE
 *          - Humidité en BLEU
 *          - Pression en VERT
 *          
 *          Chaque courbe est normalisée individuellement (min/max propres)
 *          et affichée avec des points circulaires reliés par des lignes.
 */
static void DrawGraph24h(void) {
    /* Fond noir (style original) */
    BSP_LCD_Clear(LCD_COLOR_BLACK);
    
    /* Header */
    DrawHeader("Graphique 24h", LCD_COLOR_DARKBLUE);
    
    /* Zone graphique */
    uint16_t graphX = 50;  /* Marge gauche pour les labels Y */
    uint16_t graphY = 60;
    uint16_t graphWidth = lcd_width - graphX - 20;  /* Marge droite */
    uint16_t graphHeight = lcd_height - 50 - graphY - 10;  /* Marge bas pour footer */
    
    /* Fond du graphique */
    BSP_LCD_SetTextColor(LCD_COLOR_DARKGRAY);
    BSP_LCD_FillRect(graphX, graphY, graphWidth, graphHeight);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    BSP_LCD_DrawRect(graphX, graphY, graphWidth, graphHeight);
    
    if (measurement_count == 0) {
        BSP_LCD_SetFont(&Font16);
        BSP_LCD_SetBackColor(LCD_COLOR_DARKGRAY);
        BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
        BSP_LCD_DisplayStringAt(0, graphY + graphHeight/2, (uint8_t*)"Aucune donnee", CENTER_MODE);
        DrawFooter();
        return;
    }
    
    /* Normalisation: trouver min/max pour chaque type */
    float minTemp = 1000, maxTemp = -1000;
    float minHum = 1000, maxHum = -1000;
    float minPres = 1000, maxPres = -1000;
    
    uint16_t dataCount = (measurement_count < 144) ? measurement_count : 144;
    
    for (uint16_t i = 0; i < dataCount; i++) {
        uint16_t idx = (measurement_index + 143 - i) % 144;
        if (measurement_buffer[idx].data_valid) {
            if (measurement_buffer[idx].temperature < minTemp) minTemp = measurement_buffer[idx].temperature;
            if (measurement_buffer[idx].temperature > maxTemp) maxTemp = measurement_buffer[idx].temperature;
            if (measurement_buffer[idx].humidity < minHum) minHum = measurement_buffer[idx].humidity;
            if (measurement_buffer[idx].humidity > maxHum) maxHum = measurement_buffer[idx].humidity;
            if (measurement_buffer[idx].pressure < minPres) minPres = measurement_buffer[idx].pressure;
            if (measurement_buffer[idx].pressure > maxPres) maxPres = measurement_buffer[idx].pressure;
        }
    }
    
    /* Ajuster les plages pour éviter division par zéro */
    float rangeTemp = (maxTemp - minTemp > 0.1f) ? (maxTemp - minTemp) : 1.0f;
    float rangeHum = (maxHum - minHum > 0.1f) ? (maxHum - minHum) : 1.0f;
    float rangePres = (maxPres - minPres > 0.1f) ? (maxPres - minPres) : 1.0f;
    
    /* Dessiner les axes */
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
    /* Axe Y (vertical) à gauche */
    BSP_LCD_DrawLine(graphX, graphY, graphX, graphY + graphHeight);
    /* Axe X (horizontal) en bas */
    BSP_LCD_DrawLine(graphX, graphY + graphHeight, graphX + graphWidth, graphY + graphHeight);
    
    /* Flèches sur les axes */
    /* Flèche Y (haut) */
    BSP_LCD_DrawLine(graphX, graphY, graphX - 5, graphY + 5);
    BSP_LCD_DrawLine(graphX, graphY, graphX + 5, graphY + 5);
    /* Flèche X (droite) */
    BSP_LCD_DrawLine(graphX + graphWidth, graphY + graphHeight, graphX + graphWidth - 5, graphY + graphHeight - 5);
    BSP_LCD_DrawLine(graphX + graphWidth, graphY + graphHeight, graphX + graphWidth - 5, graphY + graphHeight + 5);
    
    /* Dessiner les courbes avec points */
    if (dataCount > 1) {
        for (uint16_t i = 0; i < dataCount; i++) {
            uint16_t idx = (measurement_index + 143 - i) % 144;
            
            if (measurement_buffer[idx].data_valid) {
                uint16_t x = graphX + (graphWidth * i) / (dataCount - 1);
                
                /* Température (rouge) */
                uint16_t y_temp = graphY + graphHeight - (uint16_t)((measurement_buffer[idx].temperature - minTemp) / rangeTemp * graphHeight);
                BSP_LCD_SetTextColor(LCD_COLOR_RED);
                BSP_LCD_FillCircle(x, y_temp, 3);
                
                /* Humidité (bleu) */
                uint16_t y_hum = graphY + graphHeight - (uint16_t)((measurement_buffer[idx].humidity - minHum) / rangeHum * graphHeight);
                BSP_LCD_SetTextColor(LCD_COLOR_BLUE);
                BSP_LCD_FillCircle(x, y_hum, 3);
                
                /* Pression (vert) */
                uint16_t y_pres = graphY + graphHeight - (uint16_t)((measurement_buffer[idx].pressure - minPres) / rangePres * graphHeight);
                BSP_LCD_SetTextColor(LCD_COLOR_GREEN);
                BSP_LCD_FillCircle(x, y_pres, 3);
            }
        }
        
        /* Dessiner les lignes entre les points */
        for (uint16_t i = 0; i < dataCount - 1; i++) {
            uint16_t idx1 = (measurement_index + 143 - i) % 144;
            uint16_t idx2 = (measurement_index + 143 - (i+1)) % 144;
            
            if (measurement_buffer[idx1].data_valid && measurement_buffer[idx2].data_valid) {
                uint16_t x1 = graphX + (graphWidth * i) / (dataCount - 1);
                uint16_t x2 = graphX + (graphWidth * (i+1)) / (dataCount - 1);
                
                /* Température (rouge) */
                uint16_t y1_temp = graphY + graphHeight - (uint16_t)((measurement_buffer[idx1].temperature - minTemp) / rangeTemp * graphHeight);
                uint16_t y2_temp = graphY + graphHeight - (uint16_t)((measurement_buffer[idx2].temperature - minTemp) / rangeTemp * graphHeight);
                BSP_LCD_SetTextColor(LCD_COLOR_RED);
                BSP_LCD_DrawLine(x1, y1_temp, x2, y2_temp);
                
                /* Humidité (bleu) */
                uint16_t y1_hum = graphY + graphHeight - (uint16_t)((measurement_buffer[idx1].humidity - minHum) / rangeHum * graphHeight);
                uint16_t y2_hum = graphY + graphHeight - (uint16_t)((measurement_buffer[idx2].humidity - minHum) / rangeHum * graphHeight);
                BSP_LCD_SetTextColor(LCD_COLOR_BLUE);
                BSP_LCD_DrawLine(x1, y1_hum, x2, y2_hum);
                
                /* Pression (vert) */
                uint16_t y1_pres = graphY + graphHeight - (uint16_t)((measurement_buffer[idx1].pressure - minPres) / rangePres * graphHeight);
                uint16_t y2_pres = graphY + graphHeight - (uint16_t)((measurement_buffer[idx2].pressure - minPres) / rangePres * graphHeight);
                BSP_LCD_SetTextColor(LCD_COLOR_GREEN);
                BSP_LCD_DrawLine(x1, y1_pres, x2, y2_pres);
            }
        }
    }
    
    /* Légende */
    BSP_LCD_SetFont(&Font12);
    BSP_LCD_SetBackColor(LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_RED);
    BSP_LCD_DisplayStringAt(30, graphY - 15, (uint8_t*)"Temp", LEFT_MODE);
    BSP_LCD_SetTextColor(LCD_COLOR_BLUE);
    BSP_LCD_DisplayStringAt(100, graphY - 15, (uint8_t*)"Hum", LEFT_MODE);
    BSP_LCD_SetTextColor(LCD_COLOR_GREEN);
    BSP_LCD_DisplayStringAt(170, graphY - 15, (uint8_t*)"Pres", LEFT_MODE);
    
    DrawFooter();
}


/**
 * @brief  Redessine la page ou le mode d'affichage actuel
 * @note   Sélectionne la fonction de dessin appropriée selon :
 *          - footerMode == FOOTER_GRAPH → affiche le graphique 24h
 *          - Sinon → affiche la page normale selon currentPage (I2C, VENT, ou PLUIE)
 */
static void DrawCurrentPage(void) {
    if (footerMode == FOOTER_GRAPH) {
        DrawGraph24h();
    } else {
        switch (currentPage) {
            case PAGE_I2C:
                DrawPageI2C();
                break;
            case PAGE_VENT:
                DrawPageVent();
                break;
            case PAGE_PLUIE:
                DrawPagePluie();
                break;
            default:
                DrawPageI2C();
                break;
        }
    }
}

/* ============================================================================
 * FONCTIONS PUBLIQUES
 * ============================================================================ */

/**
 * @brief  Initialise l'affichage LCD et le système tactile
 * @note   Configure le LCD 480x272, initialise le tactile, et affiche la première page (I2C)
 *          Cette fonction doit être appelée une seule fois au démarrage du système
 */
void IHM_Init(void) {
    /* Init LCD */
    BSP_LCD_Init();
    BSP_LCD_LayerDefaultInit(1, LCD_FB_START_ADDRESS);
    BSP_LCD_SelectLayer(1);
    BSP_LCD_DisplayOn();
    BSP_LCD_Clear(LCD_COLOR_BLACK);
    
    /* Init Touch Screen */
    BSP_TS_Init(lcd_width, lcd_height);
    
    /* Afficher première page */
    currentPage = PAGE_I2C;
    footerMode = FOOTER_NORMAL;  /* S'assurer que le mode est normal au démarrage */
    DrawCurrentPage();
}

/**
 * @brief  Change directement de page d'affichage
 * @param  page Page à afficher (PAGE_I2C, PAGE_VENT, ou PAGE_PLUIE)
 * @note   Redessine immédiatement l'écran avec la page demandée
 */
void IHM_SetPage(IHM_Page_t page) {
    currentPage = page;
    DrawCurrentPage();
}

/**
 * @brief  Passe à la page suivante dans l'ordre cyclique
 * @note   Ordre de rotation : I2C → VENT → PLUIE → I2C (boucle infinie)
 *          Redessine immédiatement l'écran avec la nouvelle page
 */
void IHM_NextPage(void) {
    currentPage++;
    if (currentPage > PAGE_PLUIE) {
        currentPage = PAGE_I2C;
    }
    DrawCurrentPage();
}

/**
 * @brief  Met à jour l'affichage avec les nouvelles valeurs des capteurs
 * @param  temp      Température en degrés Celsius (°C)
 * @param  hum       Humidité relative en pourcentage (%)
 * @param  pres      Pression atmosphérique en hectopascals (hPa)
 * @param  windSpeed Vitesse du vent en kilomètres par heure (km/h)
 * @param  windDir   Direction du vent sous forme de chaîne ("N", "NE", "E", etc.)
 * @param  rain      Quantité de pluie en millimètres (mm)
 * @note   Sauvegarde les valeurs dans les variables statiques et redessine
 *          la page courante avec les nouvelles données. Cette fonction est
 *          appelée automatiquement après chaque acquisition de mesures.
 */
void IHM_Update(float temp, float hum, float pres, 
                float windSpeed, const char* windDir, float rain) {
    /* Sauvegarder les valeurs */
    s_temp = temp;
    s_hum = hum;
    s_pres = pres;
    s_windSpeed = windSpeed;
    strncpy(s_windDir, windDir, 3);
    s_windDir[3] = '\0';
    s_windDirDegrees = WindDirToDegrees(s_windDir);  /* Calculer l'angle en degrés */
    s_rain = rain;
    
    /* Redessiner la page courante */
    DrawCurrentPage();
}

/**
 * @brief  Gère les interactions tactiles (changement de page, footer, sauvegarde)
 * @note   Cette fonction doit être appelée périodiquement dans la boucle principale.
 *          
 *          Logique de détection :
 *          - Touch zone principale (au-dessus du footer) :
 *            * Si FOOTER_NORMAL → changement de page (I2C → VENT → PLUIE → I2C)
 *            * Si FOOTER_GRAPH → retour au mode normal (dernière page)
 *          
 *          - Touch footer gauche (bloc "Graph 24h") :
 *            * Passe en mode FOOTER_GRAPH → affiche le graphique 24h
 *          
 *          - Touch footer droit (bloc "Sauvegarde") :
 *            * Déclenche Flag_RTC_Store = 1 → lance la sauvegarde SD
 *            * Retour au mode normal
 *          
 *          Anti-rebond : 300ms minimum entre deux touches détectées
 */
void IHM_HandleTouch(void) {
    BSP_TS_GetState(&TS_State);
    
    if (TS_State.touchDetected && TS_State.touchX[0] > 0 && TS_State.touchY[0] > 0) {
        uint32_t now = HAL_GetTick();
        
        /* Anti-rebond: 300ms minimum entre deux touches */
        if ((now - lastTouchTick) > 300) {
            lastTouchTick = now;
            
            uint16_t touchX = TS_State.touchX[0];
            uint16_t touchY = TS_State.touchY[0];
            uint16_t footerY = lcd_height - 50;

            /* Signaler à la machine d'état qu'il y a eu une interaction écran
               (pour reset du timeout 30s et sortie éventuelle du STOP) */
            Flag_Touch = 1;
            
            /* Vérifier si le touch est dans le footer */
            if (touchY >= footerY) {
                /* Deux blocs dans le footer: gauche = Graph, droite = Sauvegarde SD */
                uint16_t blockWidth = lcd_width / 2;
                uint16_t margin = 3;

                /* Bloc 1: de margin à blockWidth */
                if (touchX >= margin && touchX < blockWidth) {
                    footerMode = FOOTER_GRAPH;
                    DrawCurrentPage();
                }
                /* Bloc 2: de blockWidth à lcd_width - margin - Déclenche la sauvegarde SD */
                else if (touchX >= blockWidth + margin && touchX < (lcd_width - margin)) {
                    /* Déclencher la sauvegarde manuelle sur la carte SD */
                    printf("Bouton Sauvegarde touche - Declenchement sauvegarde SD\r\n");
                    Flag_RTC_Store = 1;
                    /* Retour au mode normal après déclenchement */
                    footerMode = FOOTER_NORMAL;
                    DrawCurrentPage();
                }
            } else {
                /* Touch dans la zone principale: changer de page si en mode normal */
                if (footerMode == FOOTER_NORMAL) {
                    IHM_NextPage();
                } else {
                    /* Retour au mode normal */
                    footerMode = FOOTER_NORMAL;
                    DrawCurrentPage();
                }
            }
        }
    }
}

