# EasyDAW

[English](README.md) | **Français**

https://ko-fi.com/komakzik

> **[Notes pour les développeurs](#pour-les-développeurs)** : nos trouvailles pour faire tourner une app vite et bien sur la SmplTrek / Enaga. / *[Notes for developers](docs/DEVELOPERS.md): what we learned making an app run fast and well on the SmplTrek / Enaga.*

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW la première fois : une groovebox dessinée, le nom EASYDAW, et le choix entre FRANCAIS et ENGLISH"></p>

<p align="center"><b><a href="https://komak1983.github.io/easydaw/">Essayer EasyDAW dans le navigateur</a></b><br>Rien à installer : à la souris, au clavier ou au doigt. Pas de micro sur cette page, et rien n'est gardé quand on la ferme.</p>

https://github.com/user-attachments/assets/76568070-5425-4601-a2e0-698c41ea82cf

Une groovebox **simple à démarrer, profonde à explorer**, pour **Sonicware SmplTrek** avec le firmware [Enaga](https://github.com/seawaffle/enaga) (v1.0.0 ou plus récente).

- **Simple à démarrer** : des pads, des pas, **PLAY**. Un rythme tourne en quelques secondes, sans menu à fouiller.
- **Profonde à explorer** : de la synthèse, du sampling, un looper, et des réglages qui s'enregistrent pas à pas.

**En bref**

- **7 pistes** : une batterie, trois instruments (basse, piano, nappe... au choix), et trois pistes pour les sons enregistrés, dont un looper de 8 pistes.
- **Un séquenceur** de 16 pas, jusqu'à 4 blocs par morceau (un bloc est un groupe de 1 à 4 mesures).
- **Des effets** sur chaque piste, du **MIDI** en entrée et en sortie, **64 morceaux** sur la carte.
- **Des songs** : les morceaux se suivent sans trou, avec leurs entrées, leurs sorties et leurs propres automations. On joue par-dessus, on garde ces notes, et la song s'exporte en un seul WAV.
- **Un mode simplifié pour apprendre**, avec ses 32 morceaux à part.
- **Pensée pour la scène** : pendant la lecture, rien ne s'écrit sur la carte, sauf si on enregistre directement dessus ; tout est gardé au `STOP` ou quand on change de morceau.

## Les sons

**La batterie** (TRK 1) est modélisée, à la façon des boîtes à rythmes analogiques : un corps, du bruit, un clic d'attaque et des résonances. Il y a 7 kits de 8 sons, et chaque pad peut aussi prendre un son enregistré au micro ou importé de la carte, seul ou par kit. `VARIATION` rend les coups un peu différents les uns des autres, et `ANNEAU` donne une note à n'importe lequel, de la cloche au robot.

**Les instruments** (TRK 2 à 4) sont au nombre de 26, au choix sur chaque piste. Ils sont calculés en direct, avec plusieurs méthodes :

| Méthode | Instruments |
|---|---|
| Corde modélisée | `GUITARE` (doigt, médiator ou archet), `CYMBALUM` (deux cordes frappées par note), `CONTREBAS` (pizzicato ou archet) |
| Tube modélisé | `FLUTE`, `CLARINET`, `HAUTBOIS`, `SAXO` |
| Résonances d'un objet frappé | `PIANO`, `MARIMBA`, `KALIMBA`, `METAL` (de la lame de xylophone à la cloche et à la plaque) |
| Voix, par filtres de voyelles | `CHOEUR` (A, E, I, O, U) |
| FM | `RHODES` |
| Synthèse classique | `BASSE`, `ACIDE`, `DOUCE`, `PINCEE`, `TUBA`, `NAPPE`, `CORDES`, `VIOLONCEL`, `ORGUE`, `SHAKU` |
| 8 bits | `8B BASSE`, `8B PIANO`, `8B NAPPE` |

**Les effets** sont les mêmes sur les 7 pistes : filtre, espace, dynamique et plusieurs sortes de distorsion qui gardent les graves propres. Quand on tourne un réglage, un dessin montre ce qu'il fait.

**Trois processeurs au travail** : à côté du processeur principal, la SmplTrek a deux petits processeurs (les PRU). EasyDAW leur confie la réverb du morceau, le `DUB` et le `FLOU` des voix, ce qui laisse le processeur principal aux instruments. [Comment ça marche](docs/DEVELOPERS.md#the-two-chips-effects-on-the-prus) (en anglais).

**Tout s'automatise** : un bouton tourné pendant l'enregistrement est rejoué tel quel, sur une boucle propre à chaque piste. L'écran `AUTOMATIONS` (`F7` tenu) montre tout ce qui bouge dans le morceau, avec les courbes, et permet d'enlever ce qu'on veut.

![AUTOMATIONS : une ligne par piste avec sa courbe, puis les réglages d'une piste un par un](docs/img/ecran-automations.png)

**Le séquenceur peut varier tout seul** : notes fantômes, trous, un son voisin de temps en temps, un jeu plus humain, et un écho MIDI qui rejoue les notes. À 0, tout joue exactement comme écrit.

**Le sampling** est toujours là, sur les trois dernières pistes, à partir du micro ou de l'entrée :

- **SPLIT** (TRK 5) : un enregistrement de 6 secondes au plus, coupé automatiquement en 8 morceaux, un par pad.
- **KEY** (TRK 6) : un enregistrement de 6 secondes au plus, joué à différentes hauteurs comme sur un clavier.
- **LOOPER** (TRK 7) : un looper de 8 pistes, une par pad, qui peuvent jouer ensemble. Les 7 premières sont des boucles de 16 secondes au plus, enregistrées en mesure pendant que la musique joue, avec des couches par-dessus ; la 8e, `CHANSON`, garde un long enregistrement, jusqu'à 3 minutes.

Un son enregistré peut être étiré ou transposé, l'un sans changer l'autre. Un morceau entier s'exporte sur la carte, un WAV par piste, pour un autre logiciel ou pour revenir dans le LOOPER.

## L'appli en images

| Batterie | Piano | Tout le morceau (`F7`) |
|---|---|---|
| ![Un rythme de batterie sur 16 pas : grosse caisse, caisse claire, charley](docs/img/ecran-rythme.png) | ![Des notes de piano, courtes et longues](docs/img/ecran-piano.png) | ![GLOBAL : les 7 pistes, et les 4 blocs en bas](docs/img/ecran-home.png) |
| **Choisir un son (`F8`)** | **Régler l'instrument** | **Les effets de la piste** |
| ![La liste des instruments, sur GUITARE](docs/img/ecran-instruments.png) | ![SYNTHESE de la GUITARE : MARTEAU, CORPS, TENUE, DETUNE](docs/img/ecran-synthese.png) | ![PISTE, ESPACE : le délai qu'on tourne, avec son dessin](docs/img/ecran-piste.png) |

![Qui fait quoi : la rangée du haut choisit la piste, celle du bas joue, les STEP posent les notes, et les touches principales](docs/img/commandes.svg)

---

## Installer

**Sans Enaga sur la SmplTrek** : sur la page [Releases](https://github.com/komak1983/easydaw/releases), télécharger **easydaw-enaga-carte-sd.zip**. Il contient [Enaga](https://github.com/seawaffle/enaga) (de seawaffle, licence MIT), EasyDAW et `LISEZ-MOI.txt`, qui explique comment les installer et comment revenir au logiciel de Sonicware. Pour la SmplTrek seulement.

**Avec Enaga déjà installé** :

1. Sur la page [Releases](https://github.com/komak1983/easydaw/releases), télécharger **easydaw-carte-sd.zip** (dans « Assets »), puis le dézipper.
2. Copier le dossier `ENAGA` à la racine de la carte SD de la SmplTrek (s'il existe déjà, accepter de fusionner). **À la mise à jour** : copier d'abord le dossier `ENAGA/DATA/EASYDAW` de la carte sur l'ordinateur. Un morceau enregistré avec la 2.1 ne s'ouvre plus dans une version plus ancienne.
3. Sur la machine (avec Enaga 1.0 ou plus récent), choisir **EASYDAW** dans le menu.
4. Au tout premier démarrage, choisir la langue : `◀` **FRANCAIS** ou `▶` **ENGLISH**. C'est gardé sur la carte ; pour changer plus tard, tourner `VALUE` dans le manuel (`F3` tenu).
   L'anglais est traduit par **Robert Taylor** ([son fork](https://github.com/robthecunninglinguist-web/easydaw-en)). Merci à lui !

(Le fichier `EASYDAW.ENA` seul sert à la page Apps d'Enaga ; à la main, il doit s'appeler `APP.ENA` dans `ENAGA/APPS/EASYDAW/`.)

**Une Lofi-12 XT ou une CyDrums ?** EasyDAW devrait y marcher, mais personne ne l'a encore essayé sur une vraie. Volontaires bienvenus : [les touches, et ce qu'il faut savoir avant](docs/MANUEL.md#lofi-12-xt-et-cydrums--volontaires-bienvenus).

---

## Les premières minutes

1. **Choisir une piste** : la rangée de pads du haut (`TRK 1` à `TRK 7`). TRK 1 = batterie, TRK 2 à 4 = instruments, TRK 5 à 7 = sons enregistrés.
2. **Jouer** : les 8 pads du bas jouent la piste. Sur un instrument, ils restent toujours dans la gamme : pas de fausse note.
3. **Poser des notes** : `▲ / ▼` choisit la ligne (un son, une note), puis les touches `STEP 1-16` posent ou enlèvent la note sur chaque pas.
4. **Écouter** : `PLAY` lance, `STOP` arrête et sauvegarde le morceau (`STOP: MORCEAU SAUVE`).
5. **Changer de son** : `F8` (le crayon).
6. **Enregistrer ce qu'on joue** : `REC` puis `PLAY`. Les pads joués et les boutons tournés sont gardés.

C'est tout ce qu'il faut pour faire tourner un premier rythme. Pour aller jusqu'à deux morceaux qui s'enchaînent, touche par touche : **[Tes 10 premières minutes](docs/MANUEL.md#tes-10-premières-minutes)**.

---

## Pour apprendre : le mode simple

| Une piste | Les morceaux | Une song |
|---|---|---|
| ![Une piste du mode simple : la grille, et les 4 boutons en dessins](docs/img/simple-piste.png) | ![Les morceaux du mode simple, en cartes](docs/img/simple-morceaux.png) | ![Une song du mode simple : un morceau par place](docs/img/simple-song.png) |

Musique arrêtée, **tenir `F4`** : l'appli devient toute simple. Un bouton n'a qu'une fonction, il n'y a pas de menus de réglages, et ce mode a ses 32 morceaux, à part des autres : on peut tout essayer sans rien abîmer. On y pose des notes, on enregistre sa voix, on fait ses propres sons de batterie et on enchaîne les morceaux. Pour en sortir, tenir `FUNC` et `F4` ensemble 3 secondes. [Tout le mode simple](docs/MANUEL.md#le-mode-simple-pour-apprendre).

---

## Les gestes à connaître

- **Les menus de la piste** : toucher encore le `TRK` de la piste ouvre ses menus, dans l'ordre **MIDI > SYNTHESE > PISTE** ; le toucher encore passe au suivant, et après le dernier revient au premier. **`OK`** en sort. Ils se rouvrent là où on les a laissés. **Tenir** un `TRK`, sur tous les écrans, puis le lâcher met sa piste en solo (les autres deviennent muettes), et encore remet tout comme avant. Un pad joué pendant ce temps : pas de solo.
- **Les boutons A, B, C, D** : la plupart du temps, **appuyer** sur un bouton ouvre un sous-menu de 4 réglages, qu'on tourne sur les 4 boutons ; `OK` en sort. **Tenir** un bouton remet son réglage par défaut. Hors des groupes, les 4 boutons ont déjà chacun un réglage utile ; pour en changer un, tourner un réglage dans un menu, puis `FUNC + A` (ou B, C, D).
- **`VALUE`** : tourné, le volume de la piste ; appuyé, son mix. Dans `GLOBAL`, `▲ / ▼` choisit une piste ou le morceau, `◀ / ▶` la longueur de la boucle de ses automations (de 1/2 à 16 mesures) ; sur la ligne `GLOBAL`, `VALUE` règle l'amplitude de toutes les automations. Pendant l'enregistrement, son anneau bat la mesure : **blanc** sur le 1 du bloc, **jaune** sur le 1 des autres mesures (bleu sur les pistes 2 et 3), la couleur de la piste sur les autres temps.
- **Le tempo** : `FUNC` tenu, taper `PLAY` en rythme.
- **Garder un son enregistré au micro** : pendant la lecture, il attend en mémoire (`GARDE AU STOP`). Appuyer sur `STOP` et attendre `STOP: MORCEAU SAUVE` avant d'éteindre (quelques secondes, jusqu'à 12 après un `DUB`).
- **`STEP` tenu** : on règle cette note seule (force, durée, hauteur...). En tournant `A-D` sans appuyer, le réglage mis sur ce bouton monte ou descend pour cette note seulement.
- **`CLR`** n'efface que ce que l'écran montre : une fois = ce qui est choisi, tenu = tout l'écran (après une question), avec un bouton, un `STEP` ou un pad = lui seul. **`FUNC + CLR`** annule, **`FUNC + OK`** refait.
- **`FUNC`** sert aux raccourcis : `FUNC + ▲` copie, `FUNC + ▼` colle, partout.
- **`F7`** montre tout le morceau (`GLOBAL`), **`F7` tenu** toutes ses automations, **`F4`** les morceaux de la carte.
- **Perdu ? `F3`** affiche en haut de l'écran ce que font les touches, et suit ce qu'on tient (`F3` encore pour l'éteindre). **`F3` tenu** ouvre le manuel de l'écran où l'on est (`▲ / ▼` pour le faire défiler, `F3` encore pour le fermer). `FUNC` touché seul montre directement les raccourcis `FUNC`.

---

## Pour aller plus loin : le manuel

Tout le reste (chaque menu, chaque réglage, le micro, les blocs, le MIDI, et tous les raccourcis triés par geste) est dans **[le manuel](docs/MANUEL.md)**, rangé par couches, de bas en haut, comme les touches de la machine :

**NOTE** (jouer) → **SON** (l'instrument) → **SEQUENCE** (répéter) → **PISTE** (les effets) → **GLOBAL** (tout le morceau) → **SONG** (les morceaux à la suite)

---

## Commentaires, questions, bugs

Sentez-vous libres de commenter, de poser une question, de faire une suggestion ou de signaler un bug : **[écrivez un message ici](https://github.com/komak1983/easydaw/issues)** (bouton New issue ; il faut un compte GitHub, gratuit). En français ou en anglais, une phrase suffit.

Pour un bug, dites si possible ce que vous faisiez, sur quel écran, et la version utilisée. Une photo de l'écran aide aussi.

---

## Pour les développeurs

Tout ce qu'on a appris en écrivant EasyDAW est réuni sur **une seule page : [docs/DEVELOPERS.md](docs/DEVELOPERS.md)** (en anglais). Tout est libre : servez-vous.

- **Le cache, pas le calcul** : sur cette machine, c'est le cache du processeur (256 Ko pour le code et les données) qui limite. [Ce qui a marché](docs/DEVELOPERS.md#the-one-thing-to-know-the-cache-is-the-bottleneck-not-the-arithmetic), et [garder le code du son dans le bloc rapide](docs/DEVELOPERS.md#keep-the-sounds-code-in-the-fast-block-check-it-after-every-change) (`tools/hot_check.py`, `tools/hot_text.txt`).
- **Le compilateur gratuit de TI (cl6x)** pour les boucles audio : la moitié du processeur, et GitHub le télécharge tout seul. [Comment faire](docs/DEVELOPERS.md#loops-give-the-hot-ones-to-tis-compiler).
- **Deux chaînes** : la piste ouverte est calculée au dernier moment (pads réactifs), les autres en avance, dans le temps libre : [comment](docs/DEVELOPERS.md#two-chains-the-track-played-by-hand-live-the-others-well-ahead).
- **Calculer le son 7 blocs en avance** (9,3 ms) pour absorber les pics : [le tampon](docs/DEVELOPERS.md#absorbing-the-peaks-left-compute-the-sound-a-little-ahead-appaheadhpp).
- **Batterie, voix, basses et plusieurs vents à 24 kHz**, les aigus refaits ensuite : [moitié moins de calcul](docs/DEVELOPERS.md#half-the-rate-where-the-ear-allows-24-khz).
- **Les deux petits processeurs (PRU)** : y faire tourner des effets, et ce qu'il faut savoir avant : [les deux puces](docs/DEVELOPERS.md#the-two-chips-effects-on-the-prus).
- **Une erreur du compilateur GCC** qui décale une écriture, et le garde-fou dans la construction : [l'adresse avancée deux fois](docs/DEVELOPERS.md#a-compiler-fault-to-look-for-an-address-bumped-twice).
- **Les encodeurs** : ce qu'Enaga envoie vraiment, et une accélération agréable : [la méthode](docs/DEVELOPERS.md#encoders-one-detent-an-event-accelerate-by-the-time-between-detents).
- **Un journal sur la carte SD** au lieu de photos d'écran : [comment](docs/DEVELOPERS.md#a-journal-on-the-card-instead-of-photos).
- **Mesurer dans l'émulateur**, bloc par bloc : [la méthode](docs/DEVELOPERS.md#measuring-the-emulator-reproduces-the-unit).

---

## Merci

EasyDAW ne serait pas là sans le travail de toute une communauté autour de la SmplTrek. Merci à :

- **[seawaffle](https://github.com/seawaffle)** : [Enaga](https://github.com/seawaffle/enaga), le firmware libre et la plateforme d'apps sur laquelle tourne EasyDAW ; [smpltrek-re](https://github.com/seawaffle/smpltrek-re), le travail de rétro-ingénierie et l'émulateur avec lequel on a mesuré et chassé les clics ; et ses apps qui ont montré ce que la machine pouvait faire ([Chop](https://github.com/seawaffle/chop), [femto8-enaga](https://github.com/seawaffle/femto8-enaga), [enaga-fm1](https://github.com/seawaffle/enaga-fm1)).
- **[Devko](https://github.com/Devko)** : [STRATA](https://github.com/Devko/STRATA), la groovebox techno pour Enaga, qui a ouvert la voie : ranger le code pour le cache, et compiler l'audio avec le compilateur de TI.
- **Robert Taylor** : la traduction anglaise d'EasyDAW ([son fork easydaw-en](https://github.com/robthecunninglinguist-web/easydaw-en)). / *English translation by Robert Taylor.*
- **Phil Millman** et [altstrument.org](https://altstrument.org) ([le dépôt](https://github.com/philmillman/altstrument)) : le catalogue des firmwares et outils pour instruments, qui fait connaître tous ces projets.
- **Perry R. Cook et Gary P. Scavone** : [The Synthesis ToolKit (STK)](https://github.com/thestk/stk), d'où viennent les idées des flûte, clarinette et saxophone.
- **Texas Instruments** : son compilateur gratuit (cl6x) pour le processeur de la machine.
- Les autres outils de la communauté SmplTrek : [STK Builder](https://github.com/rveitch/stk_builder) (Ryan Veitch), [STK Forge](https://github.com/gaumondp/stk-forge) (Patrick Gaumond), [smpltrek-loopstart](https://github.com/worthbeer/smpltrek-loopstart) (worthbeer), [ChickenOS](https://github.com/JaDogg/ChickenOS) (JaDogg).
- Et **Sonicware**, pour la SmplTrek.
