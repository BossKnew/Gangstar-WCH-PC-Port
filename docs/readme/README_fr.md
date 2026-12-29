<div align="center">

<img src="../icon.png" alt="Icône de Gangstar: West Coast Hustle" width="120" height="120">

# Gangstar: West Coast Hustle pour PC

**Redécouvrez ce grand classique sous Windows, au clavier et à la souris.**

[![Version PC](https://img.shields.io/badge/release-v2.0.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Plateforme – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![Licence – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | **[Français](README_fr.md)** | [日本語](README_ja.md) | [한국어](README_ko.md) | [Português](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-04.webp" alt="Menu principal" width="49%"> <img src="../gwch-03.webp" alt="Personnage à côté d’une voiture sur la plage, avec la jetée et la grande roue en arrière-plan" width="49%">

</div>

> [!NOTE]
> **Un grand merci** à [@jessicanataliagta](https://github.com/jessicanataliagta) et à toutes les personnes qui ont contribué à [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp). Leurs travaux nous ont servi de référence pour ce portage.

## ✨ Points forts

- Jouez jusqu’en **4K à 60 images par seconde** et réglez la distance d’affichage, la densité de la circulation et le nombre de piétons.
- Dans **Options → Avancé**, vous pouvez activer séparément les ombres améliorées, l’éclairage global et les reflets améliorés.
- Sur les cartes graphiques compatibles, vous pouvez choisir **XeSS** pour la mise à l’échelle.
- La version portable inclut les bibliothèques graphiques nécessaires. Vous pouvez jouer sans installer d’outils de développement.

<a name="requirements"></a>

## 💻 Configuration requise

- Windows 10 ou 11 (x64) et une carte graphique compatible avec Direct3D 12.
- Votre propre copie de **Gangstar: West Coast Hustle HD 3.1.2** pour Android, obtenue légalement. L’archive ZIP ne contient ni l’APK d’origine ni les données du jeu.

## 📦 Installation

1. Téléchargez l’archive ZIP pour Windows x64 depuis la page [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases). Décompressez-la dans un dossier dans lequel vous pouvez écrire. Laissez `libxess.dll` dans le même dossier que `GangstarWCH.exe`.
2. Placez un seul fichier APK non modifié dans `GameFiles`. Son nom n’a pas d’importance.
3. Décompressez les données de la version 3.1.2 dans `GameFiles\Data` ou dans n’importe lequel de ses sous-dossiers. Le jeu détecte automatiquement les fichiers. Vous pouvez donc conserver une arborescence comme `GameFiles\Data\gameloft\games\gangstar`.
4. Lancez `GangstarWCH.exe`. Laissez l’APK et les données à leur emplacement, car le jeu les lit à chaque démarrage.

<details>
<summary>Vérifier les fichiers du jeu</summary>

Dans le dossier du jeu, exécutez `.\GangstarWCH.exe --verify-files` pour vérifier l’APK et mettre en cache les fichiers des menus et des langues sans lancer le jeu.

**Empreinte SHA-256 de l’APK compatible** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Langues

Si vous **compilez le jeu à partir des sources** avec les options par défaut, vous disposez des sept langues d’origine (anglais, français, allemand, espagnol, italien, japonais et portugais du Brésil).

L’**archive ZIP pour Windows** disponible sur la page Releases propose aussi le chinois simplifié (简体中文), le chinois traditionnel (繁體中文), le coréen (한국어), le russe (Русский) et le turc (Türkçe), soit 12 langues au total. Votre choix de langue est conservé lors des mises à jour.

Ouvrez **Options → General**, choisissez votre langue et cliquez sur **OK**.

## 💾 Sauvegardes et paramètres

Avant de mettre le jeu à jour, sauvegardez le dossier `userdata` qui se trouve dans le même répertoire que l’exécutable.

| Fichier | Contenu |
| --- | --- |
| `Gangstar2.sav` | Progression enregistrée aux points de contrôle |
| `Gangstar2.preferences` | Langue et préférences de jeu |
| `pc-settings.ini` | Paramètres d’affichage et options graphiques |

Les captures d’écran et les fichiers journaux (`run.log` et `run.csv`) sont enregistrés dans le dossier du jeu. Le jeu peut recréer le dossier `cache` si nécessaire.

## 🎮 Commandes

| Action | Commande |
| --- | --- |
| Se déplacer ou conduire | Touches W, A, S, D ou flèches du clavier |
| Orienter la caméra / viser | Déplacer la souris / maintenir le bouton droit enfoncé |
| Attaquer | Bouton gauche de la souris ou barre d’espace |
| Changer d’arme | Faire tourner la molette de la souris sans utiliser la lunette |
| Régler le zoom de la lunette | Molette de la souris |
| Monter dans un véhicule ou en descendre | F |
| Entrer dans un magasin | Rejoindre le repère jaune à pied et appuyer sur E |
| Utiliser la mini-carte ou la radio | Maintenir la touche Alt enfoncée et cliquer ou faire glisser le pointeur |
| Ouvrir la carte / passer une séquence / confirmer | Tab / Retour arrière / Entrée |
| Activer ou désactiver le plein écran sans bordure / enregistrer une capture au format BMP | F11 / F12 |

Maintenez le bouton droit de la souris enfoncé pour viser. L’aide à la visée privilégie les cibles à courte distance visibles au centre de l’écran. Relâchez le bouton pour déverrouiller la cible.

À pied, si vous attaquez avec le bouton gauche de la souris ou la barre d’espace, la visée peut se verrouiller sur un ennemi proche. La cible reste verrouillée même si vous cessez d’attaquer ou déplacez la souris. Pour la déverrouiller, appuyez sur le bouton droit, puis relâchez-le.

Pour quitter le jeu, fermez la fenêtre.

## 🖥️ Affichage et graphismes

| Menu | Paramètres (valeurs par défaut en gras) |
| --- | --- |
| Affichage | 720p, 1080p, **1440p**, 2160p · 30 ou **60 i/s** · **Mode fenêtré** · **Synchronisation verticale désactivée** |
| Graphismes | **SMAA élevé** · **Filtrage anisotrope 16×** · **Distance d’affichage 6×** · **Densité du trafic et des piétons 2×** |
| Avancé | XeSS **Désactivé** / Qualité (1,5×) / Équilibré (1,7×) / Performance (2×) · Les trois effets **désactivés** |

Lorsque la mise à l’échelle est activée, le réglage de l’anticrénelage est verrouillé et l’interface reste affichée à la résolution de sortie.

Les trois effets fonctionnent aussi bien à la résolution native qu’avec XeSS.

- **Éclairage global (SSGI)** — Simule le rebond de la lumière entre les surfaces proches. Un mur éclairé peut teinter le trottoir voisin. La teinte s’estompe lorsque le mur sort du champ de la caméra. Avec les ombres améliorées, les surfaces à l’ombre renvoient moins de lumière et la lumière froide du ciel y ressort davantage.
- **Ombres améliorées** combine les ombres dynamiques des bâtiments, des arbres, des personnages et des véhicules avec les ombres de contact (GTAO) sous les pieds, sous les pneus et dans les angles. Si l’occlusion ambiante était activée, les deux effets sont désormais actifs, ce qui peut solliciter davantage la carte graphique.
- **Reflets améliorés** — Les reflets du décor sur la carrosserie et les vitres varient selon l’angle de vue. Sur les plans d’eau proches, les ondulations déforment le reflet des objets visibles à l’écran.

<details>
<summary>Options de lancement pour la session en cours</summary>

`--fps 30`, `--draw-distance 1` à `12`, `--traffic 1` à `4`, `--pedestrians 1` à `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Compilation à partir des sources

Installez les outils de compilation C++20 de Visual Studio pour x64, un SDK Windows incluant `fxc.exe` et `rc.exe`, ainsi que Python 3.10 ou une version ultérieure (tests effectués avec la version 3.12). Préparez le dossier `GameFiles` à la racine du dépôt en suivant les étapes d’installation, puis exécutez ces commandes dans PowerShell.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>SDK XeSS et options de compilation</summary>

Par défaut, le jeu utilise la résolution native. Pour activer la mise à l’échelle, placez le SDK officiel Intel XeSS et ses notices de licence dans le dossier ci-dessous, puis exécutez `.\Build.ps1 -SdkRoot .\sdk`.

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python` permet de choisir l’interpréteur.
- Utilisez `-HostOnly` si vous avez modifié uniquement le programme hôte Windows en C++ depuis la dernière compilation complète. Si vous modifiez le traducteur de code, recompilez tout le projet.
- `-RebuildLanguages` lit les tables de traduction privées de `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) et les polices `SourceHanSans.ttc` et `Rubik-VariableFont_wght.ttf` du dossier `Fonts/` à la racine des SDK. Utilisez `-RebuildChinese` pour régénérer uniquement les deux variantes du chinois.
- `-Release` nécessite le SDK XeSS et les cinq packs linguistiques locaux. Le script vérifie les packs et crée l’archive ZIP contenant les 12 langues dans `Release`.
- Pour tester le traducteur, installez `unicorn==2.1.4` dans l’environnement virtuel et exécutez `.\.venv\Scripts\python.exe tools\check_lift.py`. Le test compare les résultats d’exécution du code ARM et Thumb d’origine à ceux du code traduit en x64.

Si vous disposez déjà du dossier `../GangstarWCH-Android` contenant l’APK et le dossier de données `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB`, vous pouvez continuer à l’utiliser.

</details>

## 🧩 Compatibilité

Lors de la compilation, le traducteur convertit en x64 les instructions ARM et Thumb de la bibliothèque du jeu pour Android (version 3.1.2). Le programme hôte Windows utilise Direct3D 12, XAudio2 et Media Foundation. La boutique Android, les achats, la collecte de statistiques et les services web sont désactivés. Les tests ne couvrent pas encore l’intégralité du scénario ni toutes les configurations graphiques.

## ⚖️ Licence

**La [licence MIT](../../LICENSE) s’applique uniquement au code original de la couche de compatibilité de ce projet**, notamment au programme hôte Windows, au traducteur de code et aux adaptateurs de plateforme.

Elle ne confère aucun droit sur l’APK, les données du jeu, le code d’origine du jeu ou sa traduction, l’icône, les illustrations, les polices ou les textes localisés. Les [composants tiers](../../THIRD_PARTY_NOTICES.md) conservent leurs licences respectives. L’archive ZIP contient le fichier `LICENSE` et le dossier `licenses/`.

Ce portage non officiel est indépendant de Gameloft.
