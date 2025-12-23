Parfait 👍
Voici la même description, sans aucun logo / emoji, prête pour un rendu académique sobre.

⸻

Station Météo Embarquée – STM32

Projet universitaire en systèmes embarqués
Master Objets Connectés – Université de Poitiers (2025/2026)

Présentation du projet

Ce projet consiste à concevoir et développer une station météorologique embarquée complète basée sur la carte STM32F746G-Discovery.
Le système assure l’acquisition, le traitement, l’affichage et l’enregistrement de données environnementales en temps réel.

L’objectif principal est la mise en œuvre d’une architecture logicielle modulaire, événementielle et non bloquante, capable de gérer simultanément plusieurs capteurs et périphériques matériels (bus I2C, ADC, timers, écran tactile, carte SD).

Fonctionnalités

Acquisition des données environnementales
	•	Température et humidité (HTS221 – I2C)
	•	Pression atmosphérique (LPS22HH – I2C)
	•	Vitesse du vent (Anémomètre SparkFun – comptage d’impulsions)
	•	Direction du vent (Girouette SparkFun – conversion ADC)
	•	Pluviométrie (Pluviomètre à auget – comptage d’impulsions)

Traitement des données
	•	Filtrage et moyennage des mesures brutes
	•	Gestion d’un historique glissant sur 24 heures
(buffer circulaire de 144 échantillons)

Interface Homme-Machine
	•	Affichage graphique sur écran LCD TFT 480×272
	•	Interface tactile
	•	Visualisation en temps réel et graphiques d’évolution

Stockage des données
	•	Enregistrement des mesures sur carte SD
	•	Export des données au format CSV

Architecture logicielle

Le projet repose sur une architecture événementielle afin d’assurer la réactivité et la robustesse du système :
	•	Ordonnancement temporel
Utilisation du timer TIM6 comme base de temps (périodicité 10 s) pour déclencher les acquisitions.
	•	Gestion des capteurs I2C
Lecture séquencée via une machine à états pour éviter les conflits sur le bus.
	•	Capteurs mécaniques
Exploitation des timers matériels en modes Input Capture et Counter.
	•	Optimisation mémoire
Utilisation de structures dédiées et de buffers circulaires.

Matériel utilisé
	•	Carte de développement : STM32F746G-Discovery
	•	Shield capteurs : X-NUCLEO-IKS01A3
	•	Kit météo : SparkFun Weather Meters (vent et pluie)

Auteurs
	•	EL KILI Rim
	•	LAIB Razane
	•	DERANIAINA Rafelimanana

⸻

Université de Poitiers
Année universitaire 2025–2026
