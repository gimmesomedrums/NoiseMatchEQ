# Noise Match EQ (VST3)

EQ à phase linéaire qui analyse ton signal et le rapproche d'une pente de **bruit rose (-3 dB/oct)** ou de **bruit brun (-6 dB/oct)**.

## Utilisation dans Cubase
1. Insère le plugin en insert sur la piste / le bus voulu.
2. Clique sur **Apprendre**, lance la lecture d'un passage représentatif, puis clique sur **Arrêter** (10 à 30 s suffisent).
3. Courbe bleue = spectre mesuré, orange = référence, verte = correction appliquée.
4. Ajuste : **Pente** (± dB/oct ajoutés à la référence, ex. +1,5 pour une cible plus proche d'un mix typique), **Lissage**, **Intensité**, **Gain max** (écrêtage doux de la correction), **Plage min/max** (la correction s'estompe hors de cette plage).

L'analyse est sauvegardée avec le projet Cubase. Latence : 4096 échantillons (phase linéaire), compensée automatiquement par Cubase.

## Compiler (Windows)
Prérequis : Visual Studio 2022 (charge « Développement Desktop en C++ »), CMake, Git.
Double-clique `build_windows.bat`, puis copie le **dossier** `Noise Match EQ.vst3` dans `C:\Program Files\Common Files\VST3`.

## Alternative sans rien installer : GitHub Actions
Crée un dépôt GitHub, envoie-y ce dossier : l'onglet **Actions** compile le plugin et fournit le `.vst3` en téléchargement (artefact `NoiseMatchEQ-VST3`).

## Licence
Basé sur JUCE (AGPLv3 / licence commerciale) : usage personnel libre ; à vérifier avant toute distribution.
