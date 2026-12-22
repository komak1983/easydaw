# EasyDAW

> **[Notes pour les développeurs](#pour-les-développeurs)** : nos trouvailles pour faire tourner une app vite et bien sur la SmplTrek / Enaga. / *[Notes for developers](docs/DEVELOPERS.md): what we learned making an app run fast and well on the SmplTrek / Enaga.*

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW : une groovebox dessinée, et le nom EASYDAW"></p>

Une groovebox **simple à démarrer, profonde à explorer**, pour **Sonicware SmplTrek** avec le firmware [Enaga](https://github.com/seawaffle/enaga) (v1.0.0 ou plus récente).

- **Simple à démarrer** : des pads, des pas, **PLAY**. Un rythme tourne en quelques secondes, sans menu à fouiller.
- **Profonde à explorer** : chaque son est de la synthèse en direct, et chaque réglage s'enregistre pas à pas. De quoi composer de vrais morceaux.

**En bref**

- **7 pistes** : une batterie, trois instruments (basse, piano, nappe... au choix), trois voix enregistrées au micro.
- **Un séquenceur** de 16 pas, jusqu'à 4 mesures et 4 blocs par morceau.
- **De la vraie synthèse** et des effets sur chaque piste, du **MIDI** en entrée et en sortie, **64 morceaux** sur la carte.
- **Pensée pour la scène** : rien ne s'écrit sur la carte pendant la lecture, tout est gardé au `STOP` ou quand on change de morceau.

## Ce qu'on n'attend pas d'une SmplTrek

Avec son système d'origine, la SmplTrek joue des samples : [elle n'a pas de synthétiseur](https://www.soundonsound.com/reviews/sonicware-smpltrek). EasyDAW en fait un instrument. Ses 24 instruments et ses 6 kits de batterie sont **calculés en direct**, sans aucun sample.

**Des instruments modélisés : l'appli calcule ce qui vibre**

- **Des cordes** : `GUITARE`, `CLAVINET` et `CONTREBAS`. La corde est pincée, puis elle sonne et s'éteint toute seule. Un seul bouton fait passer la guitare **du doigt au médiator, puis à l'archet** ; la contrebasse va du pizzicato à l'archet.
- **Des tubes** : `FLUTE`, `CLARINET` et `SAXO`. Le souffle entre dans un tuyau, et c'est l'aller-retour de l'air qui fait la note.
- **Du métal et du bois frappés** : `METAL` glisse d'une **lame de xylophone** à une **cloche tubulaire**, une **cloche**, puis une plaque proche du **gong**, avec un seul bouton. `MARIMBA` et `KALIMBA` ont leurs propres vibrations.
- **Un piano** : 13 harmoniques qui s'éteignent chacune à son rythme, des cordes doublées et le choc du marteau.
- **Un chœur qui prononce** : `VOYELLE` passe de A à E, I, O, U, et se programme pas à pas.

> À notre connaissance, EasyDAW est la seule app publiée pour Enaga qui propose des instruments à cordes et à vent modélisés (comparaison du 22 décembre 2026).

**Un son qui bouge**

- **Rien n'est figé** : la guitare et le clavinet changent un peu à chaque coup, comme sous une vraie main. Sur la batterie, `VARIATION` règle combien chaque coup diffère du précédent.
- **Presque tout s'enregistre en jouant** : on tourne un bouton, et le mouvement se pose sur les pas.
- **La voix devient un instrument** : découpée toute seule en 8 pads, jouée au clavier en grains, ou chantée par un robot qui suit sa hauteur.
- **Les effets se voient** : quand on tourne un bouton, un dessin montre ce que l'effet fait au son.

| Le délai : une balle d'un côté à l'autre | Le DUB : l'écho sort du haut-parleur | LOFI : une vieille radio |
|---|---|---|
| ![PISTE B ESPACE : le dessin du délai, une balle qui rebondit entre deux murs](docs/img/ecran-effet-delai.png) | ![GLOBAL B ESPACE : le dessin du DUB, des ondes qui sortent d'un haut-parleur](docs/img/ecran-effet-dub.png) | ![PISTE D SALE : le dessin de LOFI, un poste de radio dans la poussière](docs/img/ecran-effet-lofi.png) |

**Et tout ça tient dans la machine** : 7 pistes, jusqu'à 8 notes à la fois sur un piano ou une guitare, des effets sur chaque piste. La piste ouverte est calculée au dernier moment, pour que les pads répondent vite ; les autres sont préparées en avance, dans le temps libre du processeur. [Comment on a fait](docs/DEVELOPERS.md).

## L'appli en images

| La batterie : forces, roulements, une ligne en triolets, une en 5 pas | Un instrument : le piano | GLOBAL (`F7`) : tout le morceau, les blocs |
|---|---|---|
| ![La grille de la batterie en train de jouer : la force en clair ou foncé, des roulements découpés en coups](docs/img/ecran-batterie.png) | ![Le piano : chaque note longue tire un trait jusqu'à sa fin](docs/img/ecran-piano.png) | ![GLOBAL : les 7 pistes, leurs pas plus ou moins forts, un vumètre par piste, la mesure qui joue, les 4 blocs en bas](docs/img/ecran-home.png) |
| **Choisir un son : 24 instruments** | **SYNTHESE : régler l'instrument** | **PISTE : les effets de la piste** |
| ![F8 sur une piste d'instrument : CONTREBAS, TUBA, 8B BASSE, PIANO, RHODES, CLAVINET, METAL, MARIMBA...](docs/img/ecran-instruments.png) | ![8B PIANO, SYNTHESE D ONDE (boutons gris) : FORME, BLIP, LARGEUR, RESONANCE](docs/img/ecran-synthese.png) | ![PISTE C DYNAMIQUE (boutons blancs, vu-mètre à droite) : COMPRESSE, POMPE, HACHE, AUTOPAN](docs/img/ecran-piste.png) |
| **`STEP` tenu : chaque note à part** | **MIDI : entrée et sortie par piste** | **Les morceaux (`F4`)** |
| ![STEP tenu, page NOTE : HAUTEUR, DECALAGE, GAMME, TONALITE de la note](docs/img/ecran-edition.png) | ![MIDI D : CANAL OUT et CANAL IN de la piste](docs/img/ecran-midi.png) | ![Les 64 morceaux en 4 banques de 16 : ouvrir, copier, coller, effacer](docs/img/ecran-morceaux.png) |

![Qui fait quoi : la rangée du haut choisit la piste, celle du bas joue, et les touches principales](docs/img/commandes.svg)

---

## Installer

1. Sur la page [Releases](https://github.com/komak1983/easydaw/releases), télécharger **easydaw-carte-sd.zip** (dans « Assets »), puis le dézipper.
2. Copier le dossier `ENAGA` à la racine de la carte SD de la SmplTrek (s'il existe déjà, accepter de fusionner).
3. Sur la machine (avec Enaga 1.0 ou plus récent), choisir **EASYDAW** dans le menu.
4. Au tout premier démarrage, choisir la langue : `◀` **FRANCAIS** ou `▶` **ENGLISH**. C'est gardé sur la carte ; pour changer plus tard, tourner `VALUE` dans le manuel (`F3` tenu).
   L'anglais est traduit par **Robert Taylor** ([son fork](https://github.com/robthecunninglinguist-web/easydaw-en)). Merci à lui !

(Le fichier `EASYDAW.ENA` seul sert à la page Apps d'Enaga ; à la main, il doit s'appeler `APP.ENA` dans `ENAGA/APPS/EASYDAW/`.)

---

## Les premières minutes

0. **La langue** : au tout premier démarrage, `◀` **FRANCAIS** ou `▶` **ENGLISH**. Pour changer plus tard : tenir `F3` (le manuel), puis tourner `VALUE`.
1. **Choisir une piste** : la rangée de pads du haut (`TRK 1` à `TRK 7`). TRK 1 = batterie, TRK 2 à 4 = instruments, TRK 5 à 7 = voix.
2. **Jouer** : les 8 pads du bas jouent la piste. Sur un instrument, ils restent toujours dans la gamme : pas de fausse note.
3. **Poser des notes** : `▲ / ▼` choisit la ligne (un son, une note), puis les touches `STEP 1-16` posent ou enlèvent la note sur chaque pas.
4. **Écouter** : `PLAY` lance, `STOP` arrête.
5. **Changer de son** : `F8` (le crayon).
6. **Enregistrer ce qu'on joue** : `REC` puis `PLAY`. Les pads joués et les boutons tournés sont gardés.

C'est tout ce qu'il faut pour faire tourner un premier rythme.

---

## Les gestes à connaître

- **Les menus de la piste** : toucher encore le `TRK` de la piste ouvre ses menus, dans l'ordre **MIDI > SYNTHESE > PISTE** ; le toucher encore passe au suivant, et ils se rouvrent là où on les a laissés. **Tenir** un `TRK` revient aux notes.
- **Les boutons A, B, C, D** : la plupart du temps, **appuyer** sur un bouton ouvre un sous-menu de 4 réglages, qu'on tourne sur les 4 boutons ; rappuyer le referme. **Tenir** le bouton remet ces 4 réglages comme au début.
- **`VALUE`** : tourné, le volume de la piste ; appuyé, son mix. Pendant l'enregistrement, son anneau bat la mesure : **blanc** sur le 1 du bloc, **jaune** sur le 1 des autres mesures (bleu sur les pistes 2 et 3), la couleur de la piste sur les autres temps.
- **Le tempo** : `FUNC` tenu, taper `PLAY` en rythme.
- **Garder un son enregistré au micro** : pendant la lecture, il attend en mémoire (`GARDE AU STOP`). Appuyer sur `STOP` et attendre 2 ou 3 secondes avant d'éteindre.
- **`STEP` tenu** : on règle cette note seule (force, durée, hauteur...). En tournant `A-D` sans appuyer, le réglage mis sur ce bouton monte ou descend pour cette note seulement.
- **`CLR`** : une fois = la ligne choisie, deux fois = les mouvements enregistrés, tenu = toute la mesure (après une question). **`FUNC + CLR`** annule, **`FUNC + OK`** refait.
- **`FUNC`** sert aux raccourcis : `FUNC + ▲` copie, `FUNC + ▼` colle, partout.
- **`F7`** montre tout le morceau (`GLOBAL`), **`F4`** les morceaux de la carte.
- **Perdu ? `F3`** affiche en haut de l'écran ce que font les touches, et suit ce qu'on tient (`F3` encore pour l'éteindre). **`F3` tenu** ouvre le manuel de l'écran où l'on est (`▲ / ▼` pour le faire défiler, `F3` encore pour le fermer). `FUNC` touché seul montre directement les raccourcis `FUNC`.

---

## Pour aller plus loin : le manuel

Tout le reste (chaque menu, chaque réglage, le micro, les blocs, le MIDI, et tous les raccourcis triés par geste) est dans **[le manuel](docs/MANUEL.md)**, rangé par étages, du bas vers le haut :

**MIDI** (les notes) → **SYNTHESE** (l'instrument) → **PISTE** (les effets de la piste) → **GLOBAL** (tout le morceau) → **MORCEAUX** (la carte SD)

---

## Pour les développeurs

Tout ce qu'on a appris en écrivant EasyDAW est réuni sur **une seule page : [docs/DEVELOPERS.md](docs/DEVELOPERS.md)** (en anglais). Tout est libre : servez-vous.

- **Le cache, pas le calcul** : sur cette machine, c'est le cache du processeur (256 Ko pour le code et les données) qui limite. [Ce qui a marché](docs/DEVELOPERS.md#the-one-thing-to-know-the-cache-is-the-bottleneck-not-the-arithmetic), et [garder le code du son dans le bloc rapide](docs/DEVELOPERS.md#keep-the-sounds-code-in-the-fast-block-check-it-after-every-change) (`tools/hot_check.py`, `tools/hot_text.txt`).
- **Le compilateur gratuit de TI (cl6x)** pour les boucles audio : la moitié du processeur, et GitHub le télécharge tout seul. [Comment faire](docs/DEVELOPERS.md#loops-give-the-hot-ones-to-tis-compiler).
- **Deux chaînes** : la piste ouverte est calculée au dernier moment (pads réactifs), les autres en avance, dans le temps libre : [comment](docs/DEVELOPERS.md#two-chains-the-track-played-by-hand-live-the-others-well-ahead).
- **Calculer le son 4 blocs en avance** (5,3 ms) pour absorber les pics : [le tampon](docs/DEVELOPERS.md#absorbing-the-peaks-left-compute-the-sound-a-little-ahead-appaheadhpp).
- **Batterie, voix et basses à 24 kHz** : [moitié moins de calcul](docs/DEVELOPERS.md#half-the-rate-where-the-ear-allows-24-khz).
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
