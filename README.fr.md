<p align="center">
  <a href="README.md"><img src="assets/readme/english.svg" alt="English" width="132" height="44"></a>
  <a href="README.es.md"><img src="assets/readme/spanish.svg" alt="Español" width="132" height="44"></a>
  <a href="README.ja.md"><img src="assets/readme/japanese.svg" alt="日本語" width="132" height="44"></a>
  <a href="README.fr.md"><img src="assets/readme/french.svg" alt="Français" width="132" height="44"></a>
  <a href="README.de.md"><img src="assets/readme/german.svg" alt="Deutsch" width="132" height="44"></a>
  <a href="README.pt.md"><img src="assets/readme/portuguese.svg" alt="Português" width="132" height="44"></a>
</p>

<p align="center"><img src="assets/readme-icon.jpeg" alt="NPS64 by lTunix" width="300"></p>

<h1 align="center">NPS64 by lTunix</h1>

<p align="center">Préserver les jeux Nintendo 64 sur PlayStation 4.</p>

<p align="center">
  <a href="https://github.com/lTunix/NPS64/releases/latest"><img src="assets/readme/download-fr.svg" alt="Télécharger le PKG" height="44"></a>
  <a href="docs/RELEASE-00.75.md"><img src="assets/readme/notes-fr.svg" alt="Notes de version" height="44"></a>
  <a href="https://github.com/lTunix/NPS64/issues"><img src="assets/readme/issue-fr.svg" alt="Signaler un problème" height="44"></a>
  <a href="https://www.paypal.com/donate/?hosted_button_id=XMVFTFEQKX8Q8"><img src="assets/readme/donate-fr.svg" alt="Soutenir via PayPal" height="44"></a>
</p>

<p align="center"><img src="assets/readme/features.svg" alt="PS4 · Vulkan · Native / 2x · 6 languages" width="672"></p>
<p align="center"><img src="assets/readme/pixel-signal.gif" alt="" width="880"></p>

**NPS64 est une application en développement** pour jouer aux jeux Nintendo 64 sur PS4. Son objectif est de préserver leurs histoires, leurs mondes et leurs expériences. La compatibilité, les performances et l’ergonomie continuent de progresser ; certains jeux peuvent présenter des erreurs ou des ralentissements.

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## Téléchargement

**[Télécharger la dernière version](https://github.com/lTunix/NPS64/releases/latest)** · [Versions précédentes](https://github.com/lTunix/NPS64/releases)

Téléchargez le fichier **PKG**. Le lien ouvre toujours la dernière version publiée. Les versions restent en développement ; vos essais contribuent à leur amélioration.

## Nouveautés de la version 00.75

- Bibliothèque repensée avec un carrousel animé de cartouches 3D, jaquettes intégrées et reflets.
- Nouveaux fonds, emblème, cartes d’action, menus et indications des boutons, adaptés à l’anglais et à l’espagnol dans la version 00.75.
- Navigation avec la croix directionnelle et pages avec L1/R1 ; raccourcis vers les paramètres globaux et par jeu.
- Dialogue **Télécharger / Plus tard** lorsqu’une mise à jour est disponible. Progression, annulation, confirmation et nouvelle tentative.
- Vérification du PKG avant sa mise à disposition dans `/data/pkg` ; installation manuelle.
- Améliorations de l’émulation de la version 00.74 conservées. [Notes complètes](docs/RELEASE-00.75.md).

### Travail restant

- **Army Men :** réduire les saccades et les baisses avec explosions et effets nombreux en 2×.
- **Conker’s Bad Fur Day :** optimiser l’introduction et les scènes exigeantes ; le problème reste ouvert.
- **Mario Tennis :** améliorer encore les ralentis et particules en 2×.
- Poursuivre les sessions longues et les essais sur davantage de jeux. Un débit constant de 60 FPS n’est pas garanti.

## Premiers pas

1. Installez le PKG sur une PS4 configurée pour exécuter des applications communautaires.
2. Copiez vos jeux Nintendo 64 dans `/data/NPS64/games`.
3. Ouvrez **NPS64 by lTunix** et sélectionnez un jeu avec **X**.

Formats acceptés : `.n64`, `.z64` et `.v64`. Aucun jeu n’est fourni : utilisez vos propres copies.

Les jaquettes sont téléchargées depuis Libretro et conservées dans `/data/NPS64/covers` pour une utilisation hors ligne. La sélection suit l’édition régionale de la ROM, y compris les éditions japonaise, française, allemande, espagnole et brésilienne disponibles, indépendamment de la langue de l’interface. Les en-têtes connus permettent aussi d’identifier des fichiers renommés. En cas d’absence, ajoutez un PNG de 1024 × 1024 pixels maximum portant le nom du fichier du jeu, avec l’extension remplacée par `.png`.

En cours de partie, **L3 + R3** ouvre le menu pause pour sauvegarder ou charger un état, modifier l’affichage et revenir à la bibliothèque. Dans la bibliothèque, **Options** quitte NPS64 ; en jeu, il conserve le rôle du bouton Start Nintendo 64.

Les jeux compatibles Rumble Pak peuvent faire vibrer la manette. Cette fonction est activée par défaut pour les quatre joueurs. Le réglage **Accessoire** du menu pause permet de choisir Rumble Pak, Memory Pak ou aucun et mémorise le choix. Les vibrations s’arrêtent en pause et au retour à la bibliothèque.

## Langue

L’interface utilise l’**anglais** par défaut. Dans **Paramètres → Langue**, choisissez **English**, **Español**, **日本語**, **Français**, **Deutsch** ou **Português** (Brésil). Le changement est immédiat et enregistré. Les préférences linguistiques existantes sont conservées. Seule l’interface NPS64 change, pas la langue des ROM. Les quatre langues supplémentaires sont présentes dans le code actuel ; leur disponibilité au téléchargement dépend de la version publiée.

## Affichage

Ouvrez **Paramètres du jeu** dans la bibliothèque ou **L3 + R3** en jeu. Les réglages sont enregistrés séparément pour chaque jeu.

| Format | Fonctionnement |
|---|---|
| **4:3** | Proportions d’origine. |
| **16:9 (étiré)** | Étire l’image pour remplir un écran large. |
| **16:9 expérimental** | Applique une correction de projection propre au jeu et affiche le résultat en 16:9. |

Le mode expérimental prend en charge **Super Mario 64 USA Rev 0** et **Super Smash Bros. USA Rev 0**. NPS64 vérifie le CRC de l’en-tête, la région, la révision et la taille de la ROM ; les versions incompatibles ignorent cette option. Activez ou désactivez le mode dans le réglage du format, indépendamment des codes de triche. L’image s’actualise à la reprise. Certaines scènes ou certains éléments d’interface peuvent encore présenter des défauts. Ocarina of Time ne figure pas dans ce premier catalogue.

La résolution interne **native / 2×** peut également être modifiée en direct dans le menu pause, sans recharger la ROM. Le premier changement peut demander une brève préparation des ressources GPU pendant la pause ; le réglage prend effet à la reprise.

La **distance d’affichage** est un réglage global : **Par défaut** ou **Étendue (expérimental)**, modifiable pendant la partie depuis le menu de pause. Le premier profil étend uniquement le rayon d’apparition et de disparition des formations de pièces de **Super Mario 64 USA Rev 0**. Les autres objets et jeux ne sont pas modifiés. Cette option a été testée sur PS4.

## Codes de triche (expérimental)

La base GameShark de Mupen64Plus est incluse. La sélection utilise le CRC de l’en-tête et le pays de la ROM, pas son nom de fichier. Ouvrez **Paramètres du jeu → Codes de triche** dans la bibliothèque ou **Codes de triche** dans le menu **L3 + R3**. **X** active ou désactive un code, **L1/R1** change de page, **Carré** désactive tout et **Rond** revient en arrière. En jeu, **R2** sert de bouton GameShark aux codes qui le nécessitent.

Tout est désactivé par défaut. Les sélections sont mémorisées par ROM ; les variantes d’un même code sont exclusives, avec 32 entrées actives au maximum. Le catalogue propose des paramètres et exclut 29 entrées mal formées ou non prises en charge. Certains codes nécessitent un redémarrage ; leur désactivation ne peut pas annuler toutes les modifications déjà faites, y compris celles enregistrées dans une partie. Cette fonction ne modifie ni la langue ni le fichier de la ROM.

## Mises à jour

Au démarrage, NPS64 recherche les nouvelles versions sur GitHub. Un dialogue propose le téléchargement ; après confirmation, le PKG est téléchargé dans `/data/pkg`. Vous pouvez aussi sélectionner **Rechercher des mises à jour** dans les paramètres ou le menu pause. La progression s’affiche ; installez ensuite le PKG avec l’installateur de paquets de la PS4.

## Fonctions actuelles

- [x] Bibliothèque et menus pause HD avec texte anticrénelé.
- [x] Jaquettes automatiques, cache hors ligne et PNG personnalisés.
- [x] Jeux `.n64`, `.z64`, `.v64` et jusqu’à quatre manettes.
- [x] Vibrations Rumble Pak confirmées sur PS4 dans les jeux compatibles ; Memory Pak ou aucun accessoire au choix.
- [x] Sauvegardes de jeu et huit emplacements d’état par jeu.
- [x] Pause, retour à la bibliothèque, format d’image et filtrage.
- [x] Affichage FPS/détails configurable et paramètres de bibliothèque.
- [x] Vérification automatique ou manuelle et téléchargement vérifié dans `/data/pkg`.
- [x] Rendu Vulkan avec Mesa RADV testé sur une PS4 physique.
- [x] Résolution native / 2× modifiable en direct et enregistrée par jeu.
- [x] Profils 16:9 expérimentaux facultatifs pour les ROM compatibles.
- [x] Amélioration de la compatibilité et des performances des jeux exigeants.
- [ ] Installation des mises à jour depuis l’application.

Depuis **00.70**, le PKG public inclut le rendu Vulkan testé sur PS4, améliorant la fluidité, l’affichage 2× et la continuité audio. Les résultats dépendent du jeu et de la scène ; 60 FPS constants ne sont pas garantis. La bibliothèque et les menus sont en 16:9 ; les réglages des jeux sont enregistrés séparément.

## Compatibilité : Majora’s Mask

Lors des essais PS4, **The Legend of Zelda: Majora’s Mask de la Collector’s Edition GameCube** présentait un son lent, déformé et interrompu, ainsi qu’une fluidité inférieure à la version cartouche. **Nous recommandons votre propre copie extraite de la cartouche Nintendo 64 standard.** Les améliorations audio générales ne garantissent pas la résolution des problèmes de la Collector’s Edition.

Les corrections de démarrage de Mario Tennis ont été vérifiées pendant les essais. Aucun correctif d’extension de la distance d’affichage n’est inclus.

## Migration depuis les versions de test Vulkan

00.70 met à jour l’application originale **NPSX00064** et utilise `/data/NPS64/saves`, `/data/NPS64/settings.cfg` et `/data/NPS64/game-settings`. Les versions de test **NPSV00064** utilisaient les dossiers `vulkan-test-*`. Leurs sauvegardes et réglages sont conservés, sans migration automatique. Sauvegardez les deux ensembles et fermez l’application avant tout déplacement manuel.

## Contribuer à NPS64

En cas de problème, [ouvrez un ticket](https://github.com/lTunix/NPS64/issues) avec le jeu, la version NPS64 et une description. Les captures et vidéos peuvent aider.

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## Préservation et communauté

Préserver un jeu, c’est aussi préserver la possibilité d’y jouer. NPS64 y contribue avec un projet ouvert qui peut évoluer avec la communauté.

Créé par **lTunix**, à partir des projets et contributions reconnus dans les [Crédits](docs/CREDITS.md).

[Licence](LICENSE) · [Code source](https://github.com/lTunix/NPS64)
