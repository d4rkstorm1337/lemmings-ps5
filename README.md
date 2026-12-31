# Lemmings PS5 — 30 niveaux + éditeur

Jeu **Lemmings** natif pour PlayStation 5 (homebrew, OpenGL 4.6 + DualSense) : 30 tableaux
thématiques, 8 compétences, décors HD procéduraux et **éditeur de niveaux** intégré.
Niveaux, graphismes, musique et effets sonores sont **originaux et procéduraux** (aucun
asset du jeu Amiga).

![Fun 01](docs/screenshot.png)
![Désert](docs/screenshot-desert.png)
![Mer](docs/screenshot-sea.png)
![Montagne](docs/screenshot-mountain.png)
![Jungle](docs/screenshot-jungle.png)
![Éditeur](docs/screenshot-editeur.png)

## Les 30 niveaux (Fun 01 à 30)

Huit thèmes HD : **Sunset**, **Glace**, **Terre**, **Brique**, **Désert**, **Mer**,
**Montagne**, **Jungle** — chacun avec son décor 1920 × 900, ses couleurs de terrain,
sa végétation/déco animée (cactus, coraux et bulles, sapins enneigés et stalactites,
lianes et lucioles, guirlandes, torches…).

**Difficulté relevée sur les 30 tableaux** : stocks de compétences comptés au plus juste
(plus de 20 de tout), objectifs à 90-100 %, livraisons plus rapides (0,85 à 1 s),
temps limités, pics de difficulté avec nouveaux mécanismes :

- **Cheminées** : une corniche en roche/mur indestructible ne s'ouvre que par une mince
  fenêtre de terrain creusable ; creuser à côté gaspille un creuseur.
- **Murs multiples** : 2 ou 3 murs successifs à casser avec un nombre exact de casseurs ;
  il faut réassigner le casseur à chaque mur.
- **Puits de lave** : le sol est troué d'une lave mortelle ; il faut placer un bloqueur
  au bon endroit pour renvoyer les lemmings vers la sortie (9/10 max, le bloqueur reste
  en place).
- **Double creusement** : deux étages à percer avec exactement deux creuseurs.
- **Chute libre** : exactement 8, 9 ou 10 ombrelles pour 8, 9 ou 10 lemmings sauvés, avec
  des sorties rapprochées.

| # | Titre | Thème | Objectif | Défi |
| --- | --- | --- | --- | --- |
| 01 | JUST DIG! | Sunset | 10/10 | Creuser — sauver tout le monde |
| 02 | FROSTY CAVERN | Glace | 9/10 | Cheminée de glace |
| 03 | CAVERNE FEUILLEE | Terre | 9/10 | 2 murs + lave + bloqueur |
| 04 | CHATEAU DE BRIQUES | Brique | 10/10 | Cheminée de briques |
| 05 | SABLES MOUVANTS | Désert | 10/10 | Double creusement exact |
| 06 | PUITS DU PHARAON | Désert | 9/10 | Double creusement + lave + bloqueur |
| 07 | OASIS PERDUE | Désert | 8/10 | 8 ombrelles / 8 sauvés |
| 08 | TEMPETE DE SABLE | Désert | 9/10 | 2 murs, 2 casseurs |
| 09 | MIRAGE | Désert | 10/10 | Cheminée de sable |
| 10 | LAGON TURQUOISE | Mer | 10/10 | Double creusement exact |
| 11 | FOSSE MARINE | Mer | 9/10 | Double creusement + lave + bloqueur |
| 12 | RECIF CORALLIEN | Mer | 9/10 | 3 murs, 3 casseurs |
| 13 | PLAGE DES SIRENES | Mer | 9/10 | 9 ombrelles / 9 sauvés |
| 14 | PIC ENNEIGE | Montagne | 10/10 | Cheminée de neige |
| 15 | COL DU VENT | Montagne | 10/10 | 2 murs, 2 casseurs |
| 16 | VALLEE PERDUE | Montagne | 9/10 | Double creusement + lave + bloqueur |
| 17 | CHUTE LIBRE | Montagne | 10/10 | 10 ombrelles / 10 sauvés |
| 18 | LIANES SUSPENDUES | Jungle | 10/10 | Double creusement exact |
| 19 | TEMPLE OUBLIE | Jungle | 10/10 | Cheminée de terre |
| 20 | MARAIS DES FEUILLES | Jungle | 10/10 | 3 murs, 3 casseurs |
| 21 | CANOPEE | Jungle | 8/10 | 8 ombrelles / 8 sauvés |
| 22 | CREPUSCULE | Sunset | 9/10 | Double creusement + lave + bloqueur |
| 23 | LE GRAND ARBRE | Sunset | 9/10 | 2 murs + lave + bloqueur |
| 24 | IGLOO PERDU | Glace | 10/10 | 3 murs, 3 casseurs |
| 25 | BLIZZARD | Glace | 10/10 | Double creusement exact |
| 26 | PATINOIRE | Glace | 9/10 | 9 ombrelles / 9 sauvés |
| 27 | DONJON | Brique | 9/10 | Double creusement + lave + bloqueur |
| 28 | MACHICOLIS | Brique | 10/10 | 3 murs, 3 casseurs |
| 29 | TOUR DE GUET | Brique | 10/10 | 10 ombrelles / 10 sauvés |
| 30 | RIVIERE SOUTERRAINE | Terre | 10/10 | Double creusement exact |

Chaque niveau donne 10 lemmings, un stock de compétences compté au plus juste (8
emplacements avec compteurs), un temps limité et son objectif. **Les 30 tableaux ont été
validés sur PC par des tours scriptés** : chacun se termine en victoire (10/10, 9/10 ou
8/10 selon le tableau).

### Compétences (L1 / R1 pour changer d'outil)

Creuseur (puits vertical), Casseur (tunnel horizontal), Mineur (diagonale), Bâtisseur
(escalier de 12 briques), Bloqueur (demi-tour ; réassigner Bloqueur le libère), Kamikaze
(explosion à retardement), Flotteur (ombrelle, chute lente sans dégâts), Grimpeur
(escalade des parois).

## Éditeur de niveaux

Accessible depuis **Options → Editeur de niveaux** (4e entrée du menu pause).
Un niveau personnel (emplacement unique) est sauvegardé dans
`/download0/lemmings-ps5/custom.level` et apparaît ensuite comme **FUN 31** dans
« Changer de niveau ». Après un test, Options revient directement à l'éditeur.

| Entrée | Action dans l'éditeur |
| --- | --- |
| Stick gauche / croix | Déplacer le pinceau |
| Croix (maintenu) | Peindre / gommer ; appui simple pour placer IN, OUT ou changer l'objectif |
| L1 / R1 | Outil : PEINDRE, GOMME, PLACER IN, PLACER OUT, OBJECTIF |
| Carré | Taille du pinceau (5, 9, 16 ou 24 px logiques) |
| Triangle | Matériau : TERRE, HERBE, GLACE, NEIGE, BRIQUE, ROCHE |
| L2 / R2 | Thème précédent / suivant (les 8 thèmes) |
| Pavé tactile | Tester le niveau immédiatement |
| Options | Menu éditeur : Sauvegarder, Tester le niveau, Nouveau niveau, Passer en anglais, Quitter l'éditeur |

- Le niveau perso commence avec un modèle simple (falaises + sol) ; tout est modifiable,
  y compris les murs et le plafond.
- OBJECTIF : Croix fait défiler de 1 à 10 lemmings à sauver (1 à 10 sur 10).
- Stock du niveau perso : 20 de chaque compétence, 10 lemmings, 5 minutes.
- L'éditeur affiche une grille discrète, le réticule-pinceau, le thème et l'outil actifs.

## Commandes en jeu (DualSense)

| Entrée | Action |
| --- | --- |
| Stick gauche / croix directionnelle | Déplacer le réticule |
| Croix | Assigner la compétence sélectionnée au lemming visé |
| L1 / R1 | Compétence précédente / suivante |
| Rond | Pause / reprise rapide |
| Options | Menu pause (Reprendre, Recommencer, Changer de niveau (N/30+), Editeur de niveaux, Passer en anglais, Quitter) |
| R2 (maintenu) | Accélérer ×3 |
| Pavé tactile | Recommencer le niveau |

## Langue (français / anglais)
Depuis le menu pause (**Options**) ou le menu de l'éditeur (**Options**), choisir
**« Passer en anglais »** pour basculer toute l'interface en anglais (HUD, compétences,
objectifs, titres et sous-titres des 30 niveaux, menus pause/éditeur, écrans de fin) ;
l'entrée devient alors **« Switch to French »** pour revenir au français. Le choix est
conservé dans `/download0/lemmings-ps5/lang.txt` et rechargé au lancement.

## Graphismes et audio

- **Décors HD procéduraux** 1920 × 900 lissés : vallée au coucher du soleil, caverne de
  glace, grotte de terre, château de briques, désert aux pyramides et dunes, fond marin
  avec rayons, coraux, bulles et poissons, montagnes enneigées et sapins, jungle
  luxuriante à grandes feuilles et lucioles.
- **Terrain destructible HD** : grille physique 640 × 300, texture 1920 × 900
  anticrénelée recalculée par zones autour des trous, éclairage par normale, matériaux
  thématiques (sable, corail, granite, mousse, neige, glace, briques…).
- **Décor animé vectoriel** : stalactites, guirlandes lumineuses, fleurs, cactus, coraux,
  algues, sapins, lianes, torches, échelles, échafaudage, lucioles, particules.
- **Lemmings vectoriels de profil**, petits par rapport au décor : chevelure feuillue,
  grand œil, gros nez, tunique bleue, maillet, ombrelle, bombe.
- **Audio original** généré par `tools/make-audio.py` : musique chiptune bouclée (OGG
  48 kHz) + 29 effets WAV.

## Compilation et vérification

Projet bâti sur le boilerplate natif PS5 (ps5-payload-sdk + ps5-opengl + kit UI OpenGL
du dépôt `ps5-file-explorer`). Dépendances partagées via le lien
`.deps -> ~/Projets/ps5/ps5-file-explorer/.deps`.

```bash
cd ~/Projets/lemmings-ps5
make app        # ELF PS5 signé + dossier natif + ZIP -> dist/PPSA99147(.zip)
make pkg        # ajoute le paquet installable dist/PPSA99147.pkg + SHA-256
make test       # tour scripté du niveau 1 sur PC (Mesa) -> build/snapshots/
python3 tools/make-audio.py   # régénère les WAV et la musique OGG
```

- Le tour intégré (`lemmings.cpp::tour()`) rejoue Fun 01 (10/10, 3 étoiles).
- Les 30 niveaux ont été vérifiés par tours temporaires sur PC (victoire 10/10 pour
  chacun), ainsi que l'éditeur : peinture, test du niveau, retour à l'éditeur, menu.
- Sorties : `dist/PPSA99147/`, `dist/PPSA99147.zip`, `dist/PPSA99147.pkg`
  (identité `UP9000-PPSA99147_00-LEMMINGSPS500001`).
- État : **compilé pour PS5** (`eboot.bin` signé, auto-vérifié) et validé sur PC
  (Mesa). Exécution physique sur la console non refaite dans cet environnement.

## Arborescence utile

```
src/concepts/lemmings.cpp        jeu, 8 compétences, HUD, modales, éditeur, sauvegarde perso
src/concepts/lemmings_levels.hpp les 30 définitions de niveaux (titre, thème, skills, géométrie)
src/concepts/lemmings_art.cpp    décors HD, terrains HD, 8 thèmes, construction des layouts
src/concepts/lemmings_art.hpp    monde/textures, thèmes, matériaux
src/concepts/concepts.hpp        fabrique du design + demande de sortie
src/main.cpp                     boucle PS5 (EGL/OpenGL, DualSense, audio, musique)
assets/audio/                    effets WAV et musique OGG générés
sce_sys/param.json, icon0.png    identité PPSA99147 et icône 512×512
tools/make-audio.py              synthèse des sons et de la musique
tools/make-icon.py               génération de l'icône 512x512 (sce_sys/icon0.png)
docs/                            captures d'aperçu (niveaux, thèmes, éditeur)
```

## Limites connues

- Un seul emplacement de niveau perso (une nouvelle sauvegarde remplace la précédente).
- Pas de copier/coller, d'annuler ni de partage en ligne dans l'éditeur.
- Le Grimpeur et le Mineur sont des bonus non requis par les solutions des 30 niveaux.
- Un seul emplacement perso ; les niveaux à bloqueur se terminent automatiquement quand
  seuls les bloqueurs restent (ils comptent comme non sauvés).
- Test console physique complet non refait dans cet environnement.

## Licence

Code sous GPL-3.0-or-later (voir `LICENSE`), hérité du kit/boilerplate PS5 Homebrew UI.
Polices : voir `assets/fonts/*-LICENSE.txt`. Niveaux, graphismes, sons et musique :
originaux, générés par le code de ce dépôt.
