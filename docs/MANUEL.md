# EasyDAW : le manuel

[English](MANUAL.md) | **Français**

Le [README](../README.fr.md) suffit pour commencer. Ici, tout le détail, rangé comme la machine : par **couches**, de bas en haut. Chaque chapitre répond à une question.

**Sommaire**

- [Tes 10 premières minutes](#tes-10-premières-minutes) : un rythme, une basse, deux morceaux à la suite
- [La machine et ses couches](#la-machine-et-ses-couches) : où est quoi ?
1. [NOTE](#1-note--jouer) : qu'est-ce qu'une note, et comment on la joue ?
2. [SON](#2-son--linstrument) : quel son joue la note ?
3. [SEQUENCE](#3-sequence--répéter) : comment les notes se répètent, mesure après mesure ?
4. [PISTE](#4-piste--les-effets-de-la-piste) : qu'est-ce qui arrive au son ensuite ?
5. [GLOBAL](#5-global--tout-le-morceau) : comment les 7 pistes et les blocs font un morceau ?
6. [SONG](#6-song--enchaîner-les-morceaux) : comment les morceaux s'enchaînent ?
7. [MORCEAUX](#7-morceaux--la-carte-sd) : où va ma musique ?
8. [Les raccourcis, triés](#8-les-raccourcis-triés)
9. [Touche par touche](#9-touche-par-touche)
- [Le mode simple, pour apprendre](#le-mode-simple-pour-apprendre) : une appli où rien ne se casse
- [Lofi-12 XT et CyDrums](#lofi-12-xt-et-cydrums--volontaires-bienvenus) : et sur les autres machines ?

---

## Tes 10 premières minutes

Six étapes, dans l'ordre, en partant d'un morceau vide. À la fin, deux morceaux s'enchaînent.

![Le rythme de l'étape 2 : BOUM, TCHAK et TSS sur 16 pas](img/tuto-rythme.png) ![La basse de l'étape 3](img/tuto-basse.png) ![L'étape 4 : le FILTRE qu'on tourne](img/tuto-filtre.png) ![L'étape 6 : deux morceaux dans la song](img/tuto-song.png)

### 1. Ouvrir un morceau vide

1. Appuie sur `F4` : la liste des morceaux s'ouvre.
2. Avec `▼`, choisis une ligne vide (juste un trait), puis `OK`.

L'écran montre une grille vide, et `1` en haut à gauche : c'est la batterie. Sinon, touche `TRK 1`, le premier pad de la rangée du haut.

### 2. Poser un rythme

Les 8 pads du bas jouent les sons. Toucher un pad choisit aussi sa ligne, et les touches `STEP` y posent les notes.

1. Pad 1 (la grosse caisse), puis `STEP` 1, 5, 9 et 13.
2. Pad 2 (la caisse claire), puis `STEP` 5 et 13.
3. Pad 4 (le charley), puis `STEP` 1, 3, 5, 7, 9, 11, 13 et 15.
4. `PLAY` : ton rythme tourne. Laisse-le tourner.

Une note en trop ? Appuie encore sur son `STEP`, elle s'en va.

### 3. Ajouter une basse

1. Touche `TRK 2`. Les pads jouent maintenant une basse, toujours dans la gamme : pas de fausse note.
2. Pad 1, puis `STEP` 1, 4 et 11.
3. Pad 3, puis `STEP` 7.

### 4. Tourner un bouton

1. Tourne `A` vers la gauche : `FILTRE` descend et la basse devient sourde.
2. Tourne-le vers la droite : elle s'éclaire.
3. Ça ne te plaît pas ? `FUNC` + `CLR` annule.
4. `STOP` : la musique s'arrête et le morceau est sauvegardé.

### 5. Faire un deuxième morceau

1. `F4`, puis `FUNC` + `▶` : ton morceau est copié sur la ligne d'après. `OK` l'ouvre.
2. Touche `TRK 3`, le piano. Pad 1, puis `STEP` 1. Pareil avec le pad 2, puis avec le pad 4 : les trois notes font un accord.
3. `PLAY` pour écouter, `STOP` pour sauvegarder.

### 6. Enchaîner les deux

1. `F4`, puis la touche sous `SONG`, en bas de l'écran.
2. `STEP` 1, puis tourne `A` jusqu'au numéro de ton premier morceau.
3. `STEP` 2, puis `A` jusqu'au deuxième.
4. `STEP` 1, puis `PLAY` : le premier morceau joue, le deuxième le suit, puis la song s'arrête.

La song garde ses propres copies : changer un morceau dans la song ne touche pas à l'original.

**Et ensuite** : pour jouer les notes à la main et les garder, voir [Enregistrer ce qu'on joue](#enregistrer-ce-quon-joue). Pour changer d'instrument, voir [SON](#2-son--linstrument). Perdu ? `F3` montre ou cache l'aide en haut de l'écran.

---

## La machine et ses couches

![La machine et ses six couches, de bas en haut : NOTE, SON, SEQUENCE, PISTE, GLOBAL, SONG ; les touches de chacune ont sa couleur](img/couches.png)

EasyDAW se lit à la verticale. En bas, on joue une **note** sur un pad. Au-dessus, un **son** la joue. Les `STEP` la répètent, c'est la **séquence**. Le son traverse les effets de sa **piste**. Les 7 pistes ensemble font un morceau, dans **GLOBAL**. Tout en haut, les morceaux s'enchaînent dans une **song**. Chaque couche se sert de celles d'en dessous.

Les mots pour la durée, du plus petit au plus grand : un **pas** (un `STEP`), une **mesure** (16 pas), un **bloc** (1 à 4 mesures), un **morceau** (jusqu'à 4 blocs), une **song** (des morceaux à la suite).

### Les menus et les boutons

- Chaque piste a **3 menus**, un par couche : **MIDI** (la note), **SYNTHESE** (le son), **PISTE**. Toucher le `TRK` de la piste où l'on est ouvre ses menus ; le toucher encore passe de l'un à l'autre (MIDI, puis SYNTHESE, puis PISTE : du plus sombre au plus clair), et après PISTE revient à MIDI. **`OK` en sort**, comme c'est écrit en bas de l'écran. Ils se rouvrent là où on les a laissés (même menu, même groupe). **Tenir** un `TRK` met sa piste en solo, sans fermer le menu.
- **GLOBAL** (`F7`) règle tout le morceau, et `F7` **tenu** montre toutes les [automations](#lécran-automations-f7-tenu) ; **MORCEAUX** (`F4`) range les morceaux sur la carte.
- Dans chaque menu, les réglages vont **par 4**, sur les 4 boutons A, B, C, D :
  - **appuyer** sur A, B, C ou D ouvre ce groupe (les quatre groupes sont des onglets en haut, celui qui est ouvert en blanc avec son nom, par exemple `C DYNAMIQUE`) ; appuyer sur une autre lettre passe à son groupe, **`OK`** sort du menu et ne fait que ça (rappelé en bas : `OK:SEQUENCE`, ou `OK:GLOBAL`) ;
  - **tenir** A, B, C ou D remet le réglage de ce bouton par défaut (les 4 : `CLR` tenu) ;
  - le même réglage est **à la même place** sur toutes les pistes.
  - tous vont dans le même sens : à gauche **court, grave, lent** ; à droite **long, aigu, rapide**. Une quantité (`REVERB`, `CRUNCH`...) : rien à gauche, tout à droite.
- On reconnaît la couche d'un coup d'œil, de plus en plus clair au fil du son : boutons **sombres** en MIDI (et pour la note), **gris** en SYNTHESE, **blancs** en PISTE, boutons **d'ampli** sur une trame de grille en GLOBAL ; en haut à gauche, les quatre onglets des groupes ; à droite, les icônes des trois menus (note, onde, faders), dans l'ordre où `TRK` les ouvre : le menu ouvert en blanc, les deux autres en gris (dans GLOBAL, à la place, la mesure de ses automations).
- **Les effets en dessins** : chaque effet a sa petite icône à côté de son bouton. Quand on le tourne, un dessin prend la place du bouton et montre ce que fait l'effet, puis le bouton revient. Pour `FORME`, `LARGEUR ONDE` et `SYNC`, la petite icône est l'onde elle-même, telle qu'elle est réglée. Les réglages qui vont ensemble sont encadrés et partagent le même dessin ; pour `ECHO MIDI`, il reste affiché à la place du 4e bouton ; pour `ARPEGE`, il y passe un instant.
- En haut de l'écran, à côté du nom de la piste, une **barre** montre son volume (la longueur remplie, en gris) et le son qui joue (la partie qui bouge dedans) ; dans `GLOBAL`, ceux du morceau entier.
- Un réglage n'agit que sur sa couche : rien de caché qui en touche une autre.
- **Tout s'enregistre** pas à pas (voir [Enregistrer ce qu'on joue](#enregistrer-ce-quon-joue)), sauf ce qui est dit.

Changer de piste garde le menu et le groupe ouverts. Les réglages à quelques choix (TYPE, HACHE, ARPEGE...) avancent d'un choix par cran.

### Les 7 pistes

| Piste | Couleur | Ce qu'elle joue |
|---|---|---|
| **TRK 1 BATTERIE** | Rouge | 8 sons de batterie, 7 kits ; chaque pad peut prendre un autre son de n'importe quel kit, ou un son à toi : au micro, ou un WAV de la carte |
| **TRK 2** | Orange | Au départ une basse |
| **TRK 3** | Jaune | Au départ un piano |
| **TRK 4** | Vert | Au départ une nappe |
| **TRK 5 SPLIT** | Bleu ciel | Une voix (6 s) coupée toute seule en 8 morceaux, un par pad |
| **TRK 6 KEY** | Bleu | Une voix (6 s) jouée comme un clavier, en grains |
| **TRK 7 LOOPER** | Violet | 7 boucles (16 s) + le pad 8 = **CHANSON** (un long enregistrement, jusqu'à 3 min, joué en entier) |

Les pistes ont les couleurs de l'arc-en-ciel ; une piste muette est blanche. Le pad `TRK` de la piste choisie est allumé à fond, celui d'une piste qui joue à moitié, les autres sont éteints. L'anneau du bouton **VALUE** prend la couleur de la piste choisie (éteint à volume 0, blanc si elle est muette ; dans GLOBAL, blanc). Pendant l'enregistrement, et dans GLOBAL en lecture, il bat la mesure en trois couleurs : **blanc**, deux fois plus long, sur le 1 du bloc ; **jaune** sur le 1 des autres mesures (bleu sur les pistes 2 et 3, orange et jaune) ; la couleur de la piste sur les autres temps. Il clignote en **rouge** quand la sortie sature (entre les temps, quand il bat la mesure). En haut de l'écran, une icône rappelle la piste choisie ; le tempo est affiché dans `GLOBAL`, et ailleurs en grand pendant 2 secondes quand on le change (`FUNC` + `VALUE`, ou `FUNC` + `PLAY` tapé).

---

## 1. NOTE : jouer

**Qu'est-ce qu'une note, et comment on la joue ?** Une note, c'est un pad qu'on frappe. Elle a une hauteur, une durée, une force, et un moment où elle part.

<img src="img/couche-note.png" width="420" alt="Les touches de la couche NOTE : les 8 pads du bas, OCTAVE − et +, et TRK pour le menu MIDI">

**À essayer** : touche `TRK 3` (le piano), puis joue les 8 pads du bas. Appuie sur `OCTAVE +` et recommence. Aucune fausse note possible : les pads suivent la gamme du morceau.

### Jouer aux pads

- **Les 8 pads du bas** jouent la piste choisie, sensibles à la force (instruments : toujours dans la gamme, pas de fausse note). Un pad s'allume fort au début de la note et reste allumé tant qu'elle sonne. Les touches noires `OCTAVE − / +` changent l'octave des pads, sur l'écran de la piste et dans `F8` (sur la batterie : voir les pas 17 à 64 d'une ligne étirée).
- **La gamme** se choisit dans `GLOBAL`, groupe C (`GAMME` et `NOTE`) : elle vaut pour toutes les pistes. Voir [GLOBAL](#les-réglages-du-morceau).
- **Un pad tenu + `▲ / ▼`** monte ou descend sa note d'un demi-ton (tenu, ça défile), **+ `OCTAVE − / +`** d'une octave : ce que joue le pad et les notes déjà posées sur sa ligne, sur cette piste, dans ce bloc (`TRK 2-4` et `KEY`). Seulement sur l'écran de la piste : dans `F8`, ces touches choisissent le son. Aide éteinte, un pad gardé tenu le rappelle un moment en bas de l'écran. La `GAMME` passe alors sur `PERSO`, sans rien changer aux autres pistes ; choisir une autre gamme remet tous les pads dessus, revenir sur `PERSO` retrouve tes notes. Pour remettre **une seule piste** sur la gamme : menu MIDI, `A` (NOTES), puis `A` tenu : tous ses pads reviennent, et sa `HAUTEUR` aussi (`CLR` tenu puis `OK` le fait avec les 4 réglages ; `CLR` + pad, pour ce pad seul) ; `FUNC + CLR` annule. L'écran le rappelle après chaque retouche. Batterie, `SPLIT` et `LOOPER` : `▲ / ▼` monte ou descend ce son ; `SPLIT` et `LOOPER` : `OCTAVE − / +` aussi, d'une octave (les notes posées sur sa ligne).
- **Le charley long joué au pad** sonne par-dessus la séquence : ses charleys courts ne le coupent pas, seul un charley court joué au pad le coupe. Dans la séquence, chaque charley court coupe le long, comme toujours (aussi pour un charley long enregistré avec `REC`, dès le tour suivant).
- **ARP** en bas de l'écran : l'arpège de la piste est allumé, une note tenue se répète.

### Ce qui fait une note

| | Ce que c'est | En jouant | Une seule note posée | Toutes les notes de la piste |
|---|---|---|---|---|
| **Hauteur** | grave ou aiguë ; à la batterie, quel son | le pad, `OCTAVE − / +` | `STEP` tenu + `▲ / ▼` | `HAUTEURS` |
| **Durée** | combien de temps elle tient | garder le pad appuyé | `STEP` tenu + `◀ / ▶` | `DUREES` |
| **Force** | douce ou forte | frapper plus ou moins fort | `STEP` tenu + `VALUE` | `FORCES` |
| **Moment** | un peu avant ou après son pas | | `STEP` tenu, page `A NOTE`, `DECAL` | |

La colonne « une seule note posée » est expliquée dans [SEQUENCE](#step-tenu--chaque-note-à-part) ; la dernière, juste en dessous.

### Le menu MIDI

Toucher encore le `TRK` de la piste ouvre ses menus, MIDI d'abord. Rien ici ne change le son lui-même : seulement quelles notes jouent, quand, et à quelle force.

| Groupe | Batterie | KEY, LOOPER | Basse | Piano, Nappe | SPLIT |
|---|---|---|---|---|---|
| **A NOTES** | HAUTEURS, DUREES, FORCES, SWING | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH |
| **B VARIATION** (piano, nappe : **ARPEGE**) | FANTOMES, TROUS, HASARD, HUMAIN | KEY : FANTOMES, TROUS, HASARD, HUMAIN ; LOOPER : TOUR ENVERS, TROUS, HASARD, TOUR BEGAIE | FANTOMES, TROUS, HASARD, HUMAIN | ARPEGE, OCTAVE ARP, RYTHME ARP, HUMAIN | FANTOMES, TROUS, HASARD, HUMAIN |
| **C ECHO MIDI** (pas sur le LOOPER) | COMBIEN, TOUS LES, FORCE | KEY : COMBIEN, TOUS LES, FORCE | COMBIEN, TOUS LES, FORCE | COMBIEN, TOUS LES, FORCE | COMBIEN, TOUS LES, FORCE |
| **D CANAUX** | CANAL OUT, CANAL IN, HORLOGE OUT, HORLOGE IN | CANAL OUT, CANAL IN, HORLOGE OUT, HORLOGE IN | CANAL OUT, CANAL IN, HORLOGE OUT, HORLOGE IN | CANAL OUT, CANAL IN, HORLOGE OUT, HORLOGE IN | CANAL OUT, CANAL IN, HORLOGE OUT, HORLOGE IN |

- `HAUTEURS`, `DUREES`, `FORCES` agissent sur toutes les notes sans les effacer : `HAUTEURS` transpose, `DUREES` allonge ou raccourcit toutes les notes d'un nombre de pas (0 = telles quelles ; `-1/2` = un demi-pas de moins, `+2` = deux pas de plus : par quarts de pas jusqu'à 2, puis par pas entiers jusqu'à 16 ; une note garde toujours au moins un quart de pas ; batterie et SPLIT, dont les sons jouent leur propre durée : de -1 à +1), `FORCES` règle le niveau. Ces trois-là ne s'enregistrent pas. Pour une seule note : tenir son `STEP`.
- `SWING` (batterie) : le swing propre à la batterie, par-dessus celui du morceau (`GLOBAL`, groupe D). À 0, au milieu, elle suit le morceau ; à droite, elle va vers le swing serré, à gauche vers le large. Rien de tenu, tout le kit ; **pad tenu**, ce son seulement (les deux s'ajoutent). S'enregistre par pas. Les autres pistes ne bougent pas.
- `PITCH` : comme la molette d'un clavier, les notes qui jouent montent ou descendent (jusqu'à 2 demi-tons) ; lâché, il revient à 0 tout seul. Avec `REC`, le geste s'enregistre. Il agit aussi sur `PIANO`, `METAL`, `MARIMBA` et `KALIMBA`.
- `ARPEGE` : OFF, HAUT, BAS, HAUT-BAS, BAS-HAUT ou HASARD. `OCTAVE ARP` : 1 à 3 octaves, réparties autour de l'accord (des notes plus basses et plus hautes). `RYTHME ARP` : le temps entre deux notes, écrit comme il est joué, au tempo du morceau : `1/2` tout à gauche (une note tous les deux temps), puis `1/4.` `1/4` (un nouvel arpège part de là, sur le temps) `1/8.` `1/8` `1/16` `1/32`. L'écran nomme toujours le temps le plus proche : `▲` ou `▼` dit de quel côté tourner, souligné, on est pile dessus. Après `1/32`, le dernier tiers du bouton (un point marque où il commence) : le nom devient `STRUM` et la valeur, l'écart entre deux notes ; l'accord est balayé une seule fois, comme sur une guitare, avec ses notes à lui seulement et un petit silence entre chacune (de 80 à 10 millisecondes), puis plus rien jusqu'à l'accord suivant. `ARPEGE` choisit le sens (HAUT-BAS et BAS-HAUT : un sens, puis l'autre à l'accord suivant), et `OCTAVE ARP`, grisé, n'y fait rien. L'accord d'un coup : `ARPEGE` sur OFF.
- `VARIATION` : le séquenceur varie tout seul, jamais deux fois pareil, sans rien changer aux notes écrites. À 0, tout joue comme écrit ; ce qu'on joue aux pads n'est jamais modifié. Chaque réglage s'enregistre par pas (sauf le `HASARD` de SPLIT).
  - `FANTOMES` : des notes fantômes, très douces et courtes, sur les pas vides juste à côté des notes de la même ligne. À la basse, elles attendent que la note d'avant soit finie.
  - `TROUS` : des notes sautent de temps en temps, jusqu'à 6 sur 10 ; le premier temps de la mesure saute 4 fois moins.
  - `HASARD` : un autre pad joue à la place. Batterie : seulement un son qui a déjà des notes dans ton rythme, de la même famille s'il y en a un (charley pour charley ; claire, clap ou rim ; tom pour tom), jamais à la place de la grosse caisse. Basse, KEY : une note voisine de la gamme. SPLIT : un autre morceau du son. LOOPER : une autre boucle.
  - `HUMAIN` : la force et la durée de chaque note changent un peu.
  - LOOPER : `TOUR ENVERS` et `TOUR BEGAIE` à la place de `FANTOMES` et `HUMAIN`. De temps en temps, une boucle fait un tour à l'envers, ou un tour qui bégaie ; plus le bouton est tourné, plus ça arrive.
  - Batterie : rien de tenu, tout le kit varie ; **pad tenu**, ce son seulement, et aucun autre pad ne joue à sa place. Son `HASARD` change alors sa hauteur et son timbre d'un coup à l'autre. Les deux s'ajoutent (pas pour `HASARD`, où chacun fait son effet).
- `HUMAIN` sur un piano ou une nappe : la même chose, avec ou sans arpège. Avec un arpège, passé la moitié du bouton, des accidents en plus : une note sautée, doublée, ou jouée à une autre octave.
- `ECHO MIDI` (toutes les pistes sauf le LOOPER) rejoue les notes elles-mêmes (le délai, lui, répète le son) : `COMBIEN` de fois, `TOUS LES` combien de pas (de 1 à 16 ; à gauche de `1 PAS`, une partie de pas, pour un écho très serré : `1/2 P` à `1/16 P`, soit 8 millisecondes à 120) ; `FORCE` : chaque répétition est plus douce que la précédente. À 0, la baisse normale ; vers la gauche, l'écho s'éteint plus vite ; vers la droite, moins vite, et tout à droite elles restent aussi fortes que la note. L'écho passe après ce que tu joues : une répétition d'une note qui sonne encore se fait toujours entendre, celle d'une autre note seulement s'il reste de la place, et jamais à la place d'une vraie note.
- Le LOOPER n'a pas de groupe C : `ENVERS`, `BEGAIE` et `ACCELERE` d'une boucle sont dans `SYNTHESE`, groupe `D LECTURE`, sa vitesse suit `HAUTEURS` (une octave = deux fois plus vite). Pour une seule note : son `STEP` tenu, page `B LECTURE`.
- `CANAL OUT` (OFF, 1-16) : chaque note de la piste (séquence, pads, arpège, écho) part aussi en MIDI, par la prise MIDI et l'USB. `CANAL IN` (OFF, 1-16) : un clavier MIDI sur ce canal joue la piste comme ses pads, et s'enregistre avec `REC`. Batterie, SPLIT et LOOPER : les notes 36 à 43 (DO 1 à SOL 1) = les 8 pads ; les autres pistes jouent la note exacte reçue.
- `HORLOGE OUT` et `HORLOGE IN` (de -50 à +50 ms) : pour caler EasyDAW avec une autre machine, à l'oreille. `HORLOGE OUT` : l'horloge envoyée part plus tôt (`+`) ou plus tard (`-`) que le son, pour une machine qui met du temps à répondre. `HORLOGE IN` : EasyDAW joue plus tôt (`+`) ou plus tard (`-`) que l'horloge qu'il suit. À 0, le son tombe sur l'horloge. Les mêmes sur toutes les pistes et tous les morceaux, gardés sur la carte.

**Et ensuite** : la note est envoyée au son de la piste, la couche 2.

---

## 2. SON : l'instrument

**Quel son joue la note ?** Un instrument calculé en direct, une batterie, ou un son enregistré au micro. Chaque piste en a un, et on le règle sans toucher aux notes.

<img src="img/couche-son.png" width="420" alt="Les touches de la couche SON : les TRK pour la piste et le menu SYNTHESE, F8 pour l'instrument">

**À essayer** : touche `TRK 3`, puis `F8`. Garde un pad tenu et appuie sur `▼` : le pad rejoue avec chaque instrument. `OK` prend celui qui te plaît.

### Choisir le son (`F8`, le crayon)

- **Batterie** : `▲ / ▼` change tout le kit. Toucher un pad : la liste de tous les sons de ce pad dans tous les kits, `◀ / ▶` d'une famille à l'autre ; le son change tout de suite. Sous la liste, `IMPORTER UN KIT` ; à côté, l'onglet `SON` (voir [Tes sons de batterie](#tes-sons-de-batterie)).
- **TRK 2-4** : la liste de tous les instruments ; `▲ / ▼` un par un, `◀ / ▶` d'une famille à l'autre, `OK` choisit, `OK` encore ouvre ses réglages (comme sur un son de batterie). **Pour écouter avant de choisir** : garder un pad tenu pendant qu'on change avec `▲ / ▼` ou `◀ / ▶` ; le pad rejoue avec chaque instrument, musique en route ou non, et tous les pads le jouent. `OK` le prend ; quitter la page sans `OK` rend l'instrument d'avant, avec ses réglages. Les boutons A-D y règlent la `SYNTHESE`.
- **Voix** : toucher un pad montre son son : A `VOLUME`, B `DEBUT`, C `FIN`, D `HAUTEUR` ; SPLIT : `◀ / ▶` choisit une coupe. `HAUTEUR` corrige le son jusqu'à 2 tons (4 demi-tons) vers le bas ou vers le haut, plus finement près du milieu.
- **`F8` tenu** : les sons enregistrés du morceau : `▲ / ▼` choisir (musique arrêtée, on l'entend), `OK` ouvre ses réglages, `CLR` supprimer (après une question).

**Les pistes 2, 3 et 4 sont interchangeables** : chacune peut prendre n'importe quel instrument. Changer d'instrument garde les notes et les effets de la piste ; les réglages de l'instrument (menu `SYNTHESE`) repartent comme il est fait.

### Les instruments

- **Basses** (une note à la fois) : `BASSE`, `ACIDE`, `DOUCE`, `PINCEE`, `CONTREBAS` (`ARCHET` : de l'archet lent à la corde pincée), `TUBA`.
- **Pianos** (8 notes à la fois) : `PIANO`, `RHODES`, `CYMBALUM`, `METAL`, `MARIMBA`, `KALIMBA`, `GUITARE`. `PIANO` est un piano à queue au feutre : doux et sombre joué doucement, plus ouvert joué fort, avec sa caisse en bois en stéréo.
- **Nappes** (6 notes à la fois) : `NAPPE`, `CORDES`, `VIOLONCEL`, `ORGUE`, `CHOEUR`, `FLUTE`, `SHAKU`, `CLARINET`, `HAUTBOIS`, `SAXO`.
- Rejouer la même note ne remplit pas la machine : chaque note prend 2 voix au plus sur `SPLIT` et `KEY` (la nouvelle, et la fin de celle d'avant), une seule sur les autres pistes.
- **La main d'abord** : sur les pianos, les nappes et les voix, une note jouée au pad (ou au clavier MIDI) sonne toujours. S'il n'y a plus de place, c'est une note du séquenceur ou de l'écho qui cède, jamais une note que tu tiens. Pendant que tu joues un piano ou une nappe aux pads, et 4 secondes après, les notes déjà enregistrées de cette piste cèdent plus tôt : au-delà de 5 notes en tout sur un piano, de 3 sur une nappe. Les tiennes gardent toutes les places, et les autres pistes ne changent pas.

### Les trois 8 bits

En fin de liste, un par famille (`8B BASSE`, `8B PIANO`, `8B NAPPE`) : une même synthèse 8 bits, les mêmes 16 boutons aux mêmes places, seul leur départ change (basse ronde, piano court et percussif, nappe à deux oscillateurs). Du blip de vieille console aux textures sculptées :

- **A TIMBRE** : `BITS` (de 8 bits à 1 : la crasse, et le volume en marches), `RESONANCE`, `SUB SALE` (un carré une octave en dessous, qui passe par les mêmes bits), `OCTAVE +`.
- **B MOUVEMENT** : `VIBRATO`, `ARP CONSOLE` (l'accord joué très vite dans une seule voix : OFF, OCTAVE, MAJEUR, MINEUR ou QUINTES), `LOGIQUE` (un 2e oscillateur ajouté, puis mélangé bit à bit), `RAPPORT` (sa hauteur : unisson, quinte, octave... ou faux entre les deux).
- **C ENVELOPPE** : `ATTAQUE`, `RELACHE`, `TENUE` (le niveau tant que la touche est tenue : 0 un blip, au bout un orgue), `BALAYAGE` (un filtre qui se referme à chaque note).
- **D ONDE** : `FORME` (triangle, carré, puis bruit de console), `BLIP` (un saut de hauteur à l'attaque, le « piou »), `LARGEUR` (l'impulsion plus fine, le triangle vers une dent de scie), `ECHANT` (à droite 24 kHz, propre ; vers la gauche, jusqu'à 500 Hz : l'aliasing).

### Le menu SYNTHESE

Sur la batterie, il règle tout le kit, par-dessus les réglages de chaque son (affiché `+10`, `-5` : les différences entre les sons restent) ; **pad tenu**, ce son seulement. `NOTE ANNEAU` monte ou descend alors d'autant de notes de la gamme sur chaque son. Un réglage commun à plusieurs instruments est toujours à la même place ; les places qui restent servent aux réglages propres à chacun.

| Groupe | Batterie | Basse | Piano | Nappe | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|---|
| **A TIMBRE** | TIMBRE SON, DOSE BRUIT, VARIATION, FILTRE | COUPURE, RESONANCE, SUB, OCTAVE + | BRILLANT, INHARMONIE, SUB, OCTAVE + | BRILLANT, RESONANCE, SUB, OCTAVE + | ROBOT, VOIX ROBOT, DEBUT, FIN | UNISSON, ECART, DEBUT, FIN | ROBOT, VOIX ROBOT, DEBUT, FIN |
| **B MOUVEMENT** | FLANGER, TEMPS FLANG, ANNEAU, NOTE ANNEAU | VIBRATO, SYNC, WAH, BALAYE | VIBRATO, TON, TREMOLO, RYTHME TREMOLO | VIBRATO, RETARD VIB, VAGUE, RYTHME VAGUE | VIBRATO, RETARD VIB, TREMOLO, RYTHME TREMOLO | ENVERS, VARIATION, TREMOLO, RYTHME TREMOLO | VIBRATO, RETARD VIB, TREMOLO, RYTHME TREMOLO |
| **C ENVELOPPE** | ATTAQUE CLIC, TENSION, ENVELOPPE, TENUE | ATTAQUE, RELACHE, CLAQUE, GLISSE | ATTAQUE, RELACHE, DECLIN, DURETE | ATTAQUE, RELACHE, PARTIELS, DURETE | ATTAQUE, RELACHE, SCRATCH, CHUTE HAUTEUR | ATTAQUE, RELACHE, SCRATCH, GLISSE | ATTAQUE, RELACHE, SCRATCH, ARRET BANDE |
| **D ONDE** (SPLIT, LOOPER : **LECTURE** ; KEY : **GRAIN**) | FORME, DISTO SON, CRUNCH SON, ABIME | FORME, DISTO OSC, LARGEUR ONDE, DETUNE | MARTEAU, CORPS, TENUE, DETUNE | SOUFFLE, VOYELLE, EVOLUTION, DETUNE | ENVERS, VARIATION, BEGAIE, ACCELERE | GRAIN SON, TAILLE GRAIN, NUAGE SON, HAUT NUAGE | ENVERS, ENVEL BEGAIE, BEGAIE, ACCELERE |

#### Toute la piste, ou un seul pad

- Sur `SPLIT`, `KEY` et `LOOPER`, **pad tenu** + bouton tourné = ce pad seulement ; rien de tenu = toute la piste (sauf `DEBUT` et `FIN` de `SPLIT` et du `LOOPER`, et `ENVERS` de `SPLIT` : le dernier pad touché, car chaque pad a son propre son). Chaque pad peut avoir ses propres :
  - sur les trois : `ENVERS`, `DEBUT`, `FIN`, `ATTAQUE` et `RELACHE` ;
  - `SPLIT` : `ROBOT`, `VOIX ROBOT`, `CHUTE HAUTEUR`, `VARIATION`, `BEGAIE` et `ACCELERE` ;
  - `KEY` : `GRAIN SON`, `TAILLE GRAIN`, `NUAGE SON`, `HAUT NUAGE`, `GLISSE` et `VARIATION` ;
  - `LOOPER` : `ROBOT`, `VOIX ROBOT`, `ARRET BANDE`, `BEGAIE`, `ENVEL BEGAIE` et `ACCELERE`.
- **Pad tenu**, le haut de l'écran dit ce que tu règles : le nom du pad (`FA 1`, `BOUT 3`, `BOUCLE 2`) et `CE PAD`, suivi des lettres des boutons qui règlent ce pad s'ils ne le font pas tous les quatre (`CE PAD: C, D`), ou le nom de la piste et `TOUTE LA PISTE`. Quand tu tournes ensuite le réglage de la piste, chaque pad garde son décalage. Pad tenu, garder le doigt sur le bouton lui rend le réglage de la piste.

#### Batterie

- `FORME` rend le son plus carré, de rond à 8 bits, sans monter le volume (sur les sons déjà carrés du kit `BIP`, elle l'arrondit).
- `TENUE` garde le coup à son plus fort, jusqu'à une demi-seconde, avant qu'il s'éteigne : une grosse caisse devient une basse. Il tient la note du son ; le souffle n'est tenu que sur les sons qui ne sont que du souffle, comme le charley.
- `TENSION` tend la peau à droite, la détend à gauche, sans adoucir la frappe. Grosse caisse et toms : la note du corps seule, un demi-ton par cran, deux octaves au plus (pour l'accorder sur la basse sans toucher à la frappe). Caisse claire, dès la frappe : plus sèche et étouffée à droite, presque un rimshot ; plus grave et plus longue à gauche. Charleys, cymbales et claps : plus aigus et plus courts à droite, plus sombres et ouverts à gauche.
- Sur un son à toi, enregistré ou importé, les mêmes boutons font la même chose avec ce qu'il y a dans le son : voir [Tes sons de batterie](#tes-sons-de-batterie).
- `ANNEAU` multiplie le son par une note, d'une résonance de cloche à une voix de robot ; `NOTE ANNEAU` choisit cette note dans la gamme du morceau, sur 5 octaves (enregistrée pas à pas, elle fait jouer une petite mélodie au son). Les graves du son restent intacts.
- `DISTO SON` : une pédale overdrive, douce, qui laisse les graves propres.

#### Basses

- `BASSE`, `ACIDE`, `DOUCE`, `PINCEE` : `COUPURE` ouvre le filtre de la basse et `RESONANCE`, juste à côté, le fait siffler. `CONTREBAS` et `TUBA` n'ont pas ce filtre : le bouton s'y appelle `BRILLANT` et rend le son plus clair.
- `ARCHET` (`VIOLONCEL` à la place de `PARTIELS`, `CONTREBAS` à la place de `CLAQUE`) = la vitesse de l'archet, d'une note à la suivante. À gauche, un coup d'archet lent dont le frottement couvre le changement de note ; au milieu, un archet rapide ; à droite, le doigt seul, net. Sur la `CONTREBAS`, le doigt est aux trois quarts et la fin de la course pince la corde : c'est son réglage de départ.
- `CLAQUE` = l'attaque de la note, un peu distordue. Plus on le monte, plus elle est forte et longue, sans jamais dépasser quelques centièmes de seconde ; les graves restent propres, et à 0 il ne fait rien. Sur le `TUBA`, le souffle du départ.
- `WAH` et `BALAYE` partent du milieu (`WAH` au milieu : rien). `WAH` à droite : chaque note part claire, le filtre haut, puis il redescend ; à gauche, elle part grave et s'ouvre. `BALAYE` = la durée du mouvement, de 15 millièmes de seconde au milieu à un quart de seconde aux deux bouts ; à gauche, il va dans l'autre sens. Un morceau d'avant garde son `WAH`.
- `DISTO OSC` = un ampli de basse à lampe. La basse reste entière et propre, un grondement dans les médiums vient s'y ajouter. `DISTO` (PISTE) = une pédale overdrive, les graves restent propres.
- `SUB` (aussi sur les pianos et les nappes) ajoute la même note une octave plus bas ; `OCTAVE +` ajoute l'octave du dessus, avec un grain qui monte avec le bouton.
- `VIBRATO` : la note commence droite, puis il entre en douceur ; `RETARD VIB` le fait arriver plus tard encore.
- `SYNC` (basses) : une deuxième onde, de plus en plus aiguë ; son volume ne bouge pas et la note de base reste dessous.

#### Pianos

- `BRILLANT` : au milieu, l'instrument comme il est fait ; à droite plus clair, à gauche plus sombre.
- `MARTEAU` = la frappe (sur la `GUITARE` : le doigt, puis un médiator, puis un **archet** qui fait tenir la corde) ; `CORPS` = une caisse en bois qui résonne.
- `TENUE` = au bout, la note sonne en entier ; vers la gauche, elle s'étouffe, les aigus d'abord. `TON` = au bout, le son entier ; vers la gauche, plus sourd.
- `RELACHE` dit combien de temps la note sonne une fois lâchée : une corde étouffée à gauche, une corde qui résonne plusieurs secondes à droite. `DECLIN` fait durer aussi la note tenue.
- `CYMBALUM` : deux cordes frappées par une mailloche. `DURETE` = du feutre au bois ; `MARTEAU` = plus près du chevalet, plus clair ; `INHARMONIE` désaccorde les deux cordes ; `CORPS` = la caisse en bois.
- `METAL` : du métal frappé. `INHARMONIE` change la pièce de métal : une lame de xylophone (0), une cloche tubulaire (vers 42), une cloche (vers 85), puis une plaque proche du gong (127). `DURETE` = une mailloche plus dure ; `MARTEAU` = le bruit du coup lui-même ; `CORPS` = une caisse en bois ; `TENUE` vers la gauche l'étouffe ; `ATTAQUE` la fait chanter comme frottée à l'archet. Relâchée, la note résonne encore un peu (`RELACHE`, `DECLIN` : plus longtemps).

#### Nappes

- `SOUFFLE` = de l'air dans le son.
- `VOYELLE` = le son « parle » (a, o, ou) ; sur le `CHOEUR`, elle choisit la voyelle chantée, de A à E, I, O puis U, comme un filtre qui parle (à enregistrer pas à pas).
- `EVOLUTION` = le son change lentement tout seul.
- `VIBRATO` est seul à bouger la hauteur : sur les vents et les cordes, il amplifie le vibrato naturel de l'instrument. `VAGUE` fait monter et descendre le volume et la brillance ensemble, à la vitesse de `RYTHME VAGUE`.
- `PARTIELS` : les harmoniques de chaque note montent, d'abord l'octave, puis les suivantes, à volume presque égal. Une flûte saute à l'octave, comme quand on souffle trop fort ; à fond, le son devient sale.
- `ARCHET` (`VIOLONCEL`, à la place de `PARTIELS`) : voir [Basses](#basses), le même réglage que sur la `CONTREBAS`.
- `FLUTE`, `SHAKU`, `CLARINET`, `HAUTBOIS`, `SAXO` : **les notes qui se suivent sont liées**, comme jouées d'un seul souffle. La hauteur passe d'une note à l'autre sans nouvelle attaque ; la même note deux fois de suite est séparée par un léger coup de langue. Pour lier deux notes au séquenceur, la première doit durer jusqu'à la suivante ; après un silence, l'attaque est entière. Les accords, l'arpège et l'écho MIDI ne sont pas liés.
- `SHAKU` : une flûte à souffle. On entend l'air au départ de chaque note, et le vibrato, lent, arrive tard. `CHOEUR` : plusieurs voix qui montent doucement ; `ATTAQUE` dit en combien de temps.

#### Voix : SPLIT, KEY, LOOPER

- `ENVERS` : le son joué à l'envers, OUI à droite, NON à gauche.
- `GLISSE` (KEY) : la note part de la précédente.
- `CHUTE HAUTEUR` (SPLIT) : 0 au milieu ; à droite, le son part de plus haut et descend sur sa note ; à gauche, il part de plus bas et monte.
- `VARIATION` : chaque coup un peu différent (départ, hauteur, force).
- `SCRATCH` : la main sur le disque. Tourner à gauche ramène la tête de lecture en arrière, à droite l'avance ; main immobile, le disque s'arrête. Lentement, le scratch est grave ; vite, il est aigu. Lâché un quart de seconde, le bouton revient à 0 et le son repart ; une boucle du LOOPER reprend pile sur le tempo. Avec `REC`, le geste s'enregistre, une position par pas : il est rejoué un peu moins finement. Avec `GRAIN SON`, la main tourne le son tel qu'on l'entend, avec ses grains, en avant comme en arrière.
- `TREMOLO` = le volume qui ondule ; `RYTHME TREMOLO` tout à gauche = une lente dérive au hasard, puis un vrai trémolo, jusqu'à un grésillement (40 fois par seconde).
- KEY : `UNISSON` = la même voix doublée, un peu décalée et désaccordée (un chœur, une nappe) ; `ECART` = de combien.
- `VOIX ROBOT` : la hauteur du robot, plus grave à gauche du milieu, plus aiguë à droite.
- `BEGAIE` : la part du son qui tourne en rond, `1/2` à `1/32`.
- `ACCELERE` (SPLIT, LOOPER) : 0 au milieu, le bégaiement reste régulier ; à droite, il part lentement et accélère, comme une balle qui rebondit ; à gauche, il part vite et ralentit.
- `ARRET BANDE` (LOOPER) : quand la boucle est lâchée, elle ralentit et descend jusqu'à l'arrêt, comme un magnétophone qu'on éteint ; plus le bouton est tourné, plus c'est long.
- `RELACHE` : `SPLIT`, le son continue après sa fin en s'éteignant (0 : il s'arrête net) ; `KEY` et `LOOPER`, le son lâché s'éteint doucement.

### Enregistrer un son au micro

Le micro intégré ne marche qu'avec un casque branché ; sinon, un micro sur l'entrée INPUT R.

- **Batterie** : `REC` tenu, puis toucher le pad qui prendra le son (2,5 s). Sur cet écran, `CLR` = remettre le son d'origine du pad.
- **SPLIT, KEY** : pad tenu + `REC` (ou `REC` tenu) enregistre la voix (6 s).
- **LOOPER** : pad tenu + `REC` enregistre sa boucle ; pendant que la musique joue, voir [plus bas](#looper--empiler-des-boucles-sur-la-musique). `CLR` + pad efface sa boucle et ses steps, après une question (`FUNC + CLR` la rend) ; pareil dans `F8`, la liste des 8 boucles : `▲ / ▼` choisir, `CLR` effacer, `OK` ouvre ses réglages. Une boucle qui ne joue que dans une autre mesure le dit en bas de l'écran (`JOUE EN MESURE 2`), comme une boucle muette ou sans step. Les pistes d'un morceau exporté, ou un dossier de WAV, peuvent aussi venir sur ses pads (voir [MORCEAUX](#7-morceaux--la-carte-sd)). Pad 8 = **CHANSON** : pad 8 + `REC`, et `REC` encore pour finir.
- **Le début et la fin** se placent tout seuls : le temps d'hésitation après `REC`, le silence de la fin, les petits chocs de la main ne sont pas joués. Sur `KEY`, rien n'est perdu : `DEBUT` et `FIN` sont posés autour du son, il suffit de les tourner pour retrouver le reste. Au `LOOPER`, musique arrêtée, la boucle part du premier son ; pendant que la musique joue, elle reste calée sur la mesure, silence compris.
- **Le niveau** : pendant la prise, une barre le montre, avec un trait là où les sons les plus forts devraient arriver. L'écran dit `BAISSE LE GAIN` si ça sature, `MONTE LE GAIN` si c'est trop faible, et une flèche indique le petit bouton `GAIN` à tourner sur la machine : celui du micro intégré, ou celui d'INPUT R.
- Les grondements très graves (la main sur l'appareil) sont enlevés du micro intégré. Un micro ou un instrument sur INPUT R garde ses graves.
- **Le souffle** de la pièce est baissé tout seul entre les sons (SPLIT, KEY, LOOPER, couches comprises) : les boucles qu'on empile n'ajoutent presque plus de souffle. Il n'est pas enlevé sous la voix.

### LOOPER : empiler des boucles sur la musique

La musique tourne, et on ajoute des boucles l'une après l'autre.

- `REC`, puis toucher un pad vide : l'écran compte (`DANS 3`), la prise part sur le premier temps de la mesure. Un pad touché juste après ce temps compte pour cette mesure.
- `REC` encore : fini. La boucle tourne toute seule dès la mesure suivante, sur 1, 2 ou 4 mesures (la piste s'allonge s'il le faut). Appuyé trop tôt, la mesure se termine ; un peu trop tard, la mesure d'avant était la dernière. Sans rien faire, elle s'arrête à 4 mesures (16 secondes au plus).
- Toucher un autre pad vide au lieu de `REC` : la boucle suivante s'enchaîne, sans mesure de vide.
- Toucher un pad plein (ou celui qu'on enregistre) : **une couche par-dessus**, tour après tour, jusqu'à `REC` ou un autre pad. Ce qu'on ajoute s'entend au tour suivant. Pas sur une boucle dont on a changé la hauteur, `DEBUT`, `FIN` ou `ENVERS`, ni étirée ou transposée, ni à un autre tempo que le sien (l'écran le dit).
- `FUNC + CLR` enlève la dernière prise ou la dernière couche, `FUNC + OK` la remet. Une seule prise en arrière : pour les plus anciennes, seules les notes reviennent.
- Pad tenu + `STOP` rend une boucle muette, pad tenu + `PLAY` la fait revenir : elle a continué à tourner sans bruit, elle revient donc pile en place. Pareil pour toute la piste. Toucher le pad d'une boucle qui tourne la choisit sans la relancer.
- `STOP` pendant une prise la garde, en mesures entières.
- **LOOPER, le tempo** : une boucle enregistrée suit ensuite le tempo du morceau, plus vite et plus aigu, comme un vinyle. Pour l'éviter : `F8`, onglet `ETIRER`, bouton D, `SUIT TEMPO` sur `NON`. Un enregistrement chargé depuis la carte, ou une boucle d'un ancien morceau, commence sur `NON`.

### LOOPER : la cassette

Moins précis, plus joueur. `F8`, puis la touche sous l'onglet `K7`. Le LOOPER habituel ne change pas : c'est le `MODE NORMAL`.

- A `MODE` : `CALEE`, les boucles tournent sur les mesures ; `LIBRE`, la vitesse de la bande est sous la main. B `MESURES` : 1, 2 ou 4, la longueur d'une boucle neuve (une boucle plus longue garde la sienne).
- **Tenir un pad enregistre** par-dessus ce qu'il avait, sans `REC` ; le lâcher, et ça tourne. À l'arrêt, la musique part avec le pad. Un appui très court, ou un silence, ne change rien. `FUNC + CLR` : annule la prise. `CLR` : vide la boucle du pad choisi.
- C `GARDE` : ce qui reste de l'ancien son sous le nouveau. À 0, il est remplacé, comme sur une cassette ; à fond, les prises s'empilent. La boucle ne monte pas pour autant : la nouvelle prise entre au niveau de la première, et l'ensemble reste aussi fort que le plus fort des deux.
- D `VITESSE` (en `LIBRE`) : un cran = un demi-ton, deux octaves de chaque côté ; à gauche lent et grave, au milieu normal, à droite rapide et aigu. Une seule vitesse pour les 8 pads, à la lecture comme à l'enregistrement : ce qui est enregistré lentement ressort plus aigu à la vitesse normale. Elle change tout de suite, en glissant comme un moteur, même pendant une prise.
- Sur l'écran des pads, chaque ligne est une bande avec sa tête de lecture. Les boutons A-D : `FILTRE`, `VIBRATO`, `GARDE`, et `SCRATCH` en `CALEE` ou `VITESSE K7` en `LIBRE`. Avec `REC`, les gestes sur ces boutons s'enregistrent.
- En `LIBRE`, les boucles ne suivent plus le tempo ni les steps, et les gestes de `SCRATCH` déjà enregistrés sur le LOOPER se taisent ; ils reviennent en `CALEE` ou en `NORMAL`, où chaque boucle se remet sur sa mesure.
- Pas de cassette sur un pad étiré (`ETIRER`), une piste exportée ou `CHANSON`.

### Tes sons de batterie

Chaque pad de la batterie peut jouer un son à toi : enregistré au micro (`REC` tenu, puis le pad) ou un fichier WAV de la carte.

<img src="img/ecran-tes-sons.png" width="560" alt="L'onglet SON d'un son de batterie, et les fichiers d'un kit à importer">

**Importer un kit**, musique arrêtée :

- Sur l'ordinateur, mettre un dossier de WAV par kit dans `ENAGA/DATA/EASYDAW/KITS/` (créé la première fois qu'on ouvre l'import).
- `F8`, descendre sous la liste des kits jusqu'à `IMPORTER UN KIT`, `OK` : les dossiers, avec le nombre de WAV dedans. `OK` ouvre, `CLR` revient.
- En haut de la liste, `LES 8 SUR LES 8 PADS` : `OK` met un fichier par pad, dans l'ordre des noms. S'il y a moins de 8 fichiers, les autres pads gardent leur son.
- Ou un seul fichier : toucher le pad qui le prendra, choisir le fichier avec `▲ / ▼` (on l'entend), `OK`.
- WAV mono ou stéréo (mis en mono), 16 ou 24 bits, 44,1 ou 48 kHz. **2,5 secondes au plus** : un fichier plus long est coupé avec un fondu, et l'écran le dit (`COUPE`). Le silence du début et de la fin est enlevé. Les sons d'un kit gardent leurs différences de volume.
- Les sons sont copiés dans le morceau : le dossier peut ensuite changer ou partir. Remplacer un son enregistré demande d'abord, car il ne revient pas.

**L'onglet `SON`** (`F8`, puis la touche sous l'écran) : toucher un pad, puis A `VOLUME`, B `DEBUT`, C `FIN`, D `HAUTEUR`. `DEBUT` et `FIN` choisissent la partie jouée ; ils s'enregistrent sur les pas comme les autres réglages. Sur un son du kit, seuls `VOLUME` et `HAUTEUR` agissent.

**Dans `SYNTHESE`**, tous les boutons agissent sur un son à toi ; à 0, il joue tel quel :

| Bouton | À gauche | À droite |
|---|---|---|
| `TIMBRE SON` | plus sombre | plus brillant, avec des harmoniques, au même volume |
| `DOSE BRUIT` | enlève le souffle et les aigus au-dessus de 1,5 kHz | ajoute un souffle qui suit le volume du son |
| `ATTAQUE CLIC` | adoucit l'attaque | la renforce |
| `TENSION` | plus lâche : le corps plus grave, ou plus long | plus tendue : plus aigu, ou étouffé et sec |
| `FORME`, `DISTO SON` | | plus carré ; plus saturé |
| `TENUE` | | tient le son en boucle, une demi-seconde au plus |

`CLR` dans l'onglet `INSTRU` ôte tes sons (celui du pad touché, sinon les 8), après une question : ceux du kit reviennent. Changer de kit ne les ôte pas.

### Étirer et transposer un son enregistré

Sur la batterie, `SPLIT`, `KEY` et le `LOOPER` : `F8`, puis la touche sous l'onglet `ETIRER`, en bas de l'écran. Sur la batterie, toucher d'abord le pad du son. On tourne, le son est calculé, et on l'entend tout de suite si la musique est arrêtée (`OK` : encore). Pendant que la musique joue, l'ancien son continue, et le nouveau le remplace quand il est prêt.

- A `ETIREMENT` : la durée, de 25 à 400 %, sans changer la hauteur (16 secondes au plus). B `TRANSPOSE` : la hauteur, de -24 à +24 demi-tons, sans changer la durée.
- C `MODE` : trois façons de faire, chacune propre ou sale. `FRAPPE`, pour la batterie : `PROPRE` recopie chaque coup tel quel et n'étire que les silences, `SALE` étire aussi ce qui résonne. `TENU`, pour les accords et les notes longues : `PROPRE` garde les attaques et allonge la note, `SALE` en fait une nappe avec des grains. `VOIX`, pour une voix ou un instrument qui joue une note à la fois : `PROPRE` reste naturel, `SALE` cale la note sur le demi-ton le plus proche (autotune), change le timbre, sature et trébuche, de plus en plus quand on pousse les réglages.
- ◀ / ▶ `CALAGE` : étire au temps. Chaque appui prend la durée d'à côté qui tombe juste au tempo du morceau : 1/4, 1/2, 1 ou 2 temps, 1, 2, 4 ou 8 mesures, entre 25 et 400 %. La hauteur ne change pas. Au `LOOPER` et sur `KEY`, c'est la partie entre `DEBUT` et `FIN` du pad choisi qui tombe juste (un silence coupé là ne compte pas) ; ailleurs, le son entier. Si le tempo change ensuite, l'écran montre `A REFAIRE` : un appui recale. Au LOOPER avec `SUIT TEMPO` sur `OUI`, la boucle calée suit ensuite le tempo comme un vinyle.
- Une barre montre où en est le calcul. Il va plus vite quand la musique est arrêtée.
- L'enregistrement d'origine n'est jamais touché : chaque résultat est refait à partir de lui. `CLR` ou un bouton tenu : ce réglage par défaut. `CLR` tenu : tous. Un nouvel enregistrement sur ce pad repart des réglages par défaut ; au LOOPER, `FUNC + CLR` rend la prise d'avant avec les siens.
- Ces réglages valent pour le son entier : ils ne s'enregistrent pas pas par pas. Ils sont gardés avec le morceau, écrits sur la carte une fois la musique arrêtée. Sur un pad qui joue un long WAV (export, dossier), ils n'agissent pas.

**Et ensuite** : la note a un son. Les `STEP` peuvent maintenant la répéter, c'est la couche 3.

---

## 3. SEQUENCE : répéter

**Comment les notes se répètent, mesure après mesure ?** On pose des notes sur 16 pas, les `STEP`. `PLAY` les joue en boucle. Pour aller plus loin que 16 pas, on ajoute des mesures.

<img src="img/couche-sequence.png" width="420" alt="Les touches de la couche SEQUENCE : les 16 STEP, les flèches haut et bas, et les 2 touches sous l'écran">

**À essayer**, dans un morceau vide : touche `TRK 1` (la batterie), puis le pad 1. Appuie sur les `STEP` 1, 5, 9 et 13, puis sur `PLAY` : la grosse caisse marque les quatre temps.

### Poser des notes

- **`▲ / ▼`** choisissent la ligne (un son, ou une note) sans jouer. Toucher un pad choisit aussi sa ligne. **`STEP 1-16`** posent ou enlèvent la note de la ligne sur ce pas.
- **`◀ / ▶`** sautent à la note d'avant ou d'après, dans le temps : la ligne, la mesure et la page d'octave suivent (un accord : de la plus basse à la plus haute ; après la dernière, la première). La note choisie est encadrée, son `STEP` clignote, et `A-D` règlent sa `HAUTEUR`, sa `DUREE`, sa `FORCE` et son `DECALAGE`, écrits en bas. À l'arrêt, on l'entend. Une autre touche ou un pad la lâche.
- **Les pages d'octave** (basse, piano, nappe et `KEY`) : `OCTAVE − / +` change aussi la page de la séquence. Il y en a 5, une par octave ; en bas à droite, le numéro de l'octave entre les deux touches qui le changent, et une petite échelle, disent laquelle est affichée. Toutes les pages jouent ensemble, on ne modifie que celle qu'on voit. Une même ligne peut donc tenir un bourdon sur une page et des notes courtes deux octaves plus haut, chacune avec sa durée et sa force.
  - Sur la basse et `KEY`, une ligne garde une seule note par pas (la basse : une seule pour tout le pas). En poser une remplace celle d'une autre octave. Une note dont la `HAUTEUR` passe une octave change de page, et l'écran la suit.
  - Sur `SPLIT`, pas de pages : le numéro écrit est l'octave des pads. Au `LOOPER`, `OCTAVE` change la vitesse des pads : elle reste écrite (`X1/4` à `X4`) tant qu'elle n'est pas normale.
  - Sur l'écran, un trait au-dessus d'un pas : une autre note, une page plus haut ; deux traits : deux pages plus haut ou davantage. En dessous, pareil vers le bas. Les traits montrent la note la plus proche.
  - Les 16 `STEP` : vert = une note dans cette page, jaune = une autre octave joue aussi sur ce pas, jaune très faible = une note, mais sur une autre page.
  - `CLR` une fois efface la ligne sur la page affichée ; `CLR` tenu, toutes les notes affichées (après une question). Les autres pages gardent les leurs.
- **Arrêter une seule note** : pad tenu + `STOP` la met en pause ; pad tenu + `PLAY` la relance (aussi sur `GLOBAL`) ; `PLAY` seul relance tout.

### `STEP` tenu : chaque note à part

![STEP tenu, page LIGNE : PAS, ETIRE, DECALE, MIROIR](img/ecran-edition-ligne.png)

Tenir un `STEP` : la séquence reste à l'écran, le pas tenu est encadré et le titre dit `EDITION`. Tout de suite :

- **`▲ / ▼`** montent ou descendent la note d'un demi-ton (tenu, ça défile), comme avec un pad tenu ; **`◀ / ▶` = `DUREE`** (un pas par appui) ; **`VALUE` tourné = `FORCE`**. On voit la note s'allonger ou s'éclaircir ; une note dont la hauteur a changé porte **une petite flèche**, vers le haut ou vers le bas, même `STEP` lâché, et son vrai nom est écrit à côté de `NOTE` (et de `HAUT` quand on la choisit avec `◀ / ▶`).
- **La `DUREE` d'une note est écrite en pas**, jusqu'à 64 : 4 mesures (basse, piano, nappe, `KEY`, `LOOPER`). Sous un pas, la basse va par quarts et le piano par moitiés. Si la note devient plus longue que la piste ne tourne, la piste passe à 2 ou 4 mesures quand on lâche : les autres notes y sont répétées, la longue continue. Le trait se voit aussi sur les mesures d'après, jusqu'à la prochaine note de la même ligne. La basse ne joue qu'une note à la fois : la suivante arrête la longue. Batterie et `SPLIT` : `DUREE` raccourcit ou allonge le son, 16 = entier.
- **`OCTAVE − / +` = la note une octave plus bas ou plus haut**, avec sa durée et sa force. Basse, piano, nappe et `KEY` : la page la suit. Piano et nappe : s'il y a déjà une note à cet endroit, rien ne bouge et l'écran le dit. Basse et voix : 2 octaves au plus de chaque côté.
- **Tourner A-D sans appuyer** : le réglage de ce bouton (celui de départ, ou celui mis avec `FUNC` + bouton) monte ou descend **sur cette note seulement**, de -100 % à +100 % de sa course, jusqu'à la note suivante de la piste. Le réglage lui-même ne bouge pas. C'est lié au bouton : si on met autre chose sur A, la modulation de A pilote ce nouveau réglage. `STEP` tenu + `CLR` l'efface.
- **Appuyer sur une lettre** ouvre sa page (son nom s'affiche dans le titre), puis les boutons A-D la règlent :

| Page | A | B | C | D |
|---|---|---|---|---|
| **A NOTE** (batterie, basse, piano, nappe) | `HAUTEUR` | `DUREE` | `FORCE` | `DECAL` (la note part jusqu'à un demi-pas avant ou après) |
| **A NOTE** (SPLIT, KEY, LOOPER) | `HAUTEUR` | `DECAL` | `DEBUT` (où elle lit dans son son) | `FIN` |
| **B REPETE** (batterie, basse, piano, nappe, SPLIT) | `ROULE` (nombre de coups) | `DUREE` (sur combien de pas) | `PENTE` (les coups baissent ou montent) | `ACCEL` (les coups se resserrent à droite, s'écartent à gauche, comme une balle qui rebondit ; 0 = réguliers ; `ROULE` d'abord) |
| **B MATIERE** (KEY : ce que cette note prend dans le son) | `GRAIN` | `NUAGE` (`GRAIN` d'abord) | `FLOU` | `ENVERS` |
| **B LECTURE** (LOOPER : comment sa boucle est lue) | `VITES` (`X1/4` à `X4`) | `ENVERS` | `BEGAIE` | `ROBOT` |
| **C LIGNE** (la ligne, dans la mesure) | `PAS` (une ligne plus courte tourne en boucle : polyrythmie) | `ETIRE` (la ligne calée sur la mesure, jusqu'à 32 pas, 64 sur la batterie ; 12 = ternaire) | `DECALE` (un pas par cran ; ce qui sort revient de l'autre côté) | `MIROIR` (le dernier pas devient le premier) |
| **D MESURE** (toutes les lignes) | `TRANSPOSE` (d'une note de la gamme ; batterie et voix : les sons changent de ligne) | `HAUT/BAS` (la note la plus haute devient la plus basse) | `DECALE` (comme sur LIGNE) | `MIROIR` (dans le temps, comme sur LIGNE) |

**Un pas, une ligne ou toute la mesure** : les mêmes touches règlent ce que l'écran encadre. Sans page ouverte, et sur `A NOTE` et `B REPETE`, `▲ / ▼`, `◀ / ▶`, `OCTAVE` et `VALUE` règlent le pas tenu. Sur `C LIGNE`, toute la ligne affichée ; sur `D MESURE`, toutes les notes de la mesure affichée, avec celles des autres pages d'octave. La hauteur monte ou descend pour toutes les notes ou pour aucune (`TROP HAUT`, `TROP BAS`) ; durée et force gardent leurs différences tant qu'on tient le `STEP`. Le bandeau d'aide dit `TOUTE LA LIGNE` ou `TOUTE LA MESURE`.

Lâcher le `STEP` : fini. `CLR` pendant qu'on le tient (ou l'inverse) efface les réglages du pas, avec ce qui a été tourné sur A-D pour lui, ou seulement les 4 de la page ouverte. La note reste, et les automations de la piste aussi ; sur `C LIGNE` ou `D MESURE`, ceux de toute la ligne ou de toute la mesure, après une question. `FUNC + CLR` annule. Dans un accord, seule la note de la ligne choisie change.

**Un `STEP` vide tenu** : si la ligne choisie n'a pas de note sur ce pas mais qu'une autre ligne affichée en a une, c'est cette note qu'on règle ; s'il y en a plusieurs, la plus proche, d'abord en dessous. Quand on lâche, la ligne choisie revient. Un appui court pose toujours une note sur la ligne choisie.

### Enregistrer ce qu'on joue

`REC` (allumé) puis `PLAY` : les pads joués et les boutons tournés s'enregistrent sur les pas (une petite icône près d'un réglage qui bouge tout seul). Sans `REC`, tourner un bouton qui bouge efface ses mouvements (l'icône des automations, puis `EFFACEE`). Pour les enlever sans changer le réglage : `CLR` tenu, et tourner ce bouton. Toutes les automations du morceau se voient sur l'écran [AUTOMATIONS](#lécran-automations-f7-tenu). Tous les réglages s'enregistrent, sauf le mute / solo, les canaux MIDI et `HAUTEURS`, `DUREES`, `FORCES` du menu MIDI.

### Enchaîner les mesures

- **Les 2 touches sous l'écran** changent de mesure (16 pas par mesure, 1 à 4 mesures) : en bas de l'écran, une flèche au-dessus de chacune, et `MESURE` avec les 4 numéros entre les deux en onglets (la mesure montrée en blanc, celles qui jouent en gris, celles qui n'existent pas sans fond ; montrée, un simple cadre). Sur la page vide après la dernière mesure, **`OK`** ajoute une mesure ; sur la dernière, `OK` l'enlève.
- **Chaque piste a sa propre longueur** : une batterie d'une mesure tourne quatre fois pendant qu'une basse en joue quatre.
- **Copier / coller / doubler** : `FUNC + ▲` copie la mesure affichée, `FUNC + ▼` la colle sur une autre mesure de la piste. `FUNC + ▶` double la mesure affichée sur la suivante (la piste s'allonge si besoin) et l'affiche : rappuyer continue ; `FUNC + ◀` la double sur la précédente. `FUNC` avec les 2 touches sous l'écran fait pareil : gauche avant, droite après.
- Les mesures de toutes les pistes forment un **bloc**, long comme sa plus longue piste. Un morceau a jusqu'à 4 blocs : voir [GLOBAL](#les-4-blocs).

### Jouer avec d'autres machines

- **EasyDAW mène** : dans les `SETTINGS` d'Enaga, `CLOCK OUT` sur `ON` (MIDI, prise ou USB) ; la prise SYNC envoie toujours (2 impulsions par temps), sauf si `SYNC OUT` est coupé.
- **EasyDAW suit** : `CLOCK SRC` sur `MIDI` ou `SYNC`. C'est l'autre machine qui lance, arrête et donne le tempo : ici, `PLAY` et le tempo ne changent rien, et `STOP` arrête seulement l'enregistrement. La toute première note arrive environ 40 ms après l'autre machine, puis tout est calé.

**Et ensuite** : la séquence joue le son, et le son passe dans les effets de sa piste, la couche 4.

---

## 4. PISTE : les effets de la piste

**Qu'est-ce qui arrive au son ensuite ?** Il traverse les effets de sa piste, puis son volume. Le menu est **le même sur les 7 pistes**.

<img src="img/couche-piste.png" width="420" alt="Les touches de la couche PISTE : les TRK pour le menu PISTE, VALUE pour le volume">

**À essayer** : touche `TRK 3`, puis encore `TRK 3` jusqu'au menu `PISTE`. Appuie sur `B` (ESPACE), tourne `A` (`> REVERB`) vers la droite et joue un pad.

### Le menu PISTE

| Groupe | A | B | C | D |
|---|---|---|---|---|
| **A FILTRE** | FILTRE | ENVELOPPE | TYPE | RESO |
| **B ESPACE** | > REVERB (voix : FLOU) | > DELAI | FLANGER | LARGEUR |
| **C DYNAMIQUE** | COMPRESSE | POMPE (batterie : PUNCH) | HACHE | AUTOPAN |
| **D SALE** | CRUNCH | ECRASE | DISTO | LOFI |

- **FILTRE** : à la manière d'un filtre analogique. `ENVELOPPE` au centre = rien ; à droite chaque note ouvre le filtre puis il se referme, à gauche l'inverse. `TYPE` = LP24 (coupe les aigus), BP12 (garde le milieu), HP24 (coupe les graves). `RESO` = le pic qui chante (au-dessus de 100 il chante tout seul).
- **ESPACE** : `> REVERB` et `> DELAI` envoient le son vers la réverbe et le délai du morceau (réglés dans `GLOBAL`, groupe B). `FLOU` est l'effet propre des voix : un nuage juste après la voix, dans la piste (il passe dans ses effets). Batterie sans pad tenu : ces deux-là règlent tout le kit par-dessus chaque son (affiché `+3`, `-5`). `FLANGER` : 0 au milieu ; à droite, un sifflement plein qui monte ; à gauche, le même balayage mais creux, avec moins de graves. Pareil pour celui de chaque son de batterie (`SYNTHESE`, groupe B).
- **DYNAMIQUE** : `COMPRESSE` : 0 au milieu ; à droite, il rapproche le fort et le doux ; à gauche, il les éloigne (un expanseur) : les attaques restent, les queues, le souffle et la pièce descendent (la caisse du `PIANO` résonne après lui, elle reste). `POMPE` : 0 au milieu ; à droite, la piste baisse à chaque grosse caisse puis remonte. Jusqu'à la moitié, c'est discret, d'autant plus creusé que la grosse caisse est forte : pour un mixage propre. De la moitié au fond, le creux devient profond, le même pour une grosse caisse douce ou forte, et la remontée suit le tempo. À gauche, l'inverse, elle ne s'ouvre que pendant la grosse caisse (à fond, silence sans batterie). `PUNCH` (batterie) : à droite les attaques claquent, à gauche elles s'adoucissent (balais). `HACHE` = le son repart en rythme (blanche, noire, croche, double, 1/32, et les triolets `NOIRE T`, `CROCHE T`, `DOUBLE T`, rangés entre elles par vitesse) : au milieu, rien ; vers la droite, sur les temps ; vers la gauche, à contretemps ; plus on s'éloigne du milieu, plus c'est rapide. Le nom sous le bouton dit de quel côté on est. `AUTOPAN` = le son va et vient de gauche à droite.
- **SALE** : `LOFI` = jusqu'au milieu une cassette, au-delà une petite radio. `CRUNCH` = une pédale fuzz de guitare : les graves restent propres, le reste est poussé à fond, au même volume (sur la batterie, `ABIME` l'étouffe comme une pile usée).

### Toute la piste, ou un seul son

- **Batterie** : la même règle dans tous les menus et sur A-D : un `STEP` tenu = ce pas, un **pad tenu** = ce son seulement, rien de tenu = tout le kit (par-dessus ce que chaque son a de propre). En haut de l'écran, le nom du son quand on règle un son seul, celui du kit quand on règle toute la batterie. Dans un menu ouvert (A-D), toucher un pad choisit son son et il **reste choisi** une fois lâché : on peut le rejouer autant qu'on veut pendant qu'on le règle ; un autre pad passe à l'autre son, `TRK 1` revient à tout le kit, et le menu se rouvre toujours sur le kit. Dans le crayon (`F8`), pareil.
- **KEY** : tournés sans pad, `DEBUT` et `FIN` bougent sur tous les pads à la fois et chacun garde son décalage ; `ENVERS` met tous les pads pareil.
- Les autres réglages (`UNISSON`, `TREMOLO`, `SCRATCH`, tous ceux de `PISTE`) valent pour toute la piste. Si tu en tournes un avec un pad tenu, l'écran le dit : `TOUTE LA PISTE`.

### Le mix de la piste (`VALUE`)

`VALUE` tourné = le volume de la piste (la barre en haut le suit, et son chiffre s'affiche tant qu'on tourne) ; appuyé, `VOLUME`, `PAN`, `GRAVE`, `AIGU` sur A-D (appuyé encore : retour). Le volume général est le bouton VOLUME de la machine.

### Couper une piste

- Sur `GLOBAL`, et dans une song qui joue, toucher un `TRK` puis le lâcher rend la piste muette (ou la remet), pendant un solo aussi. Tout se décide quand tu lâches.
- **Solo**, pareil sur tous les écrans, menu ouvert ou non (sauf une song à l'arrêt et la liste des prises, où `TRK` a un autre rôle) : tenir un `TRK` seul (l'écran dit `LACHE: SOLO`), puis le lâcher = **SOLO** : toutes les autres pistes deviennent muettes, et celle-là s'entend, même si elle était muette. Un solo est donc un simple mute des autres. Tenir encore ce `TRK` l'enlève : les pistes muettes d'avant le solo reviennent, comme elles étaient. Tenir un autre `TRK` : on n'entend plus que lui. Pour entendre une piste de plus pendant un solo, remets-la comme d'habitude (`TRK` + `PLAY`, ou toucher son `TRK` sur `GLOBAL`). Rien d'autre ne le signale que les pistes muettes : barrées sur `GLOBAL`, `TRK` blancs, carrés vides en haut de l'écran.
- **Tenir un `TRK` pour jouer ne met jamais en solo** : dès qu'un pad, un bouton ou une autre touche sert pendant qu'il est tenu, le lâcher ne change aucune piste, même tenu longtemps. Sur `GLOBAL` et dans une song qui joue, un bouton ou un pad choisit alors cette piste, comme `▲ / ▼`. Un bouton qui tournait déjà quand tu touches le `TRK` garde ce qu'il règle, et le `TRK` coupe quand même.
- Dans un menu, le solo ne le ferme pas : on règle la piste en l'écoutant seule.
- **De n'importe quel écran** : tenir un `TRK` + `STOP` coupe cette piste, `TRK` + `PLAY` la remet (on reste où l'on est). Dans une song qui joue, comme `TRK` touché : la song coupe la piste, le morceau ne change pas ; à l'arrêt, sur la grille d'une song, il n'y a rien à couper. Tant qu'un `TRK` est tenu, `STOP` n'arrête jamais la musique : là où `TRK` fait autre chose (un `STEP` tenu dans une song, la fenêtre d'un passage, le clavier des noms), il ne fait rien.
- `PLAY` seul pendant la lecture remet tout, pistes coupées et notes en pause, et finit le solo. `FUNC + CLR` rend les mutes, les pauses et le solo d'avant, `FUNC + OK` remet tout de nouveau ; plus après avoir coupé ou remis une piste à la main.
- Mute et solo se jouent en direct, ils ne s'enregistrent pas, et `FUNC + CLR` ne rend que ceux que `PLAY` a enlevés ; les pads jouent toujours. Le morceau garde ses pistes muettes, pas le solo.
- Une piste coupée ou cachée par un solo finit tout de suite ses notes sur `CANAL OUT` : rien ne reste tenu sur l'instrument branché. Une note tenue au pad continue.
- **En haut à gauche**, le numéro du `TRK` de la piste ouverte (1 à 7), son icône, puis son nom ; lecture ou arrêt tout à droite. Le numéro est là sur tous ses écrans, aide allumée ou non.
- **Les 7 petits carrés** au-dessus de la barre de volume sont les 7 pistes, dans l'ordre des `TRK` : plein = on l'entend, vide = muette, un trait dessous = la piste ouverte. Avec l'aide allumée, ils sont à droite de sa deuxième ligne quand il y a la place, et toujours sur le séquenceur dès qu'une piste est muette (`ON ENTEND`).

### Les 4 boutons prêts à jouer

Hors menu, les boutons A-D ont déjà 4 réglages, les mêmes rôles sur toutes les pistes : **A le filtre** (la brillance sur les pianos), **B ce qui bouge**, **C la forme de la note** (basses : la résonance du filtre), **D la vedette du son**. Ils ne changent rien tant qu'on ne les tourne pas, et ils suivent l'instrument choisi. En arrivant sur une piste, leurs 4 noms s'affichent un court moment.

| Son | A | B | C | D |
|---|---|---|---|---|
| `BATTERIE`, `TECHNO`, `BIP`, `ANALOG`, `ACOUSTIC` | FILTRE | FLANGER | TENSION | CRUNCH SON |
| `PERCUS`, `NATURE` | FILTRE | FLANGER | TIMBRE SON | CRUNCH SON |
| `ACIDE` | COUPURE | WAH | RESONANCE | DISTO OSC |
| `BASSE`, `DOUCE`, `PINCEE`, `TUBA` | FILTRE | WAH | RESO | DISTO OSC |
| `CONTREBAS` | FILTRE | WAH | RESO | ARCHET (à fond : la corde pincée) |
| `PIANO` | BRILLANT | TREMOLO | DECLIN | CORPS |
| `CYMBALUM` | BRILLANT | TREMOLO | DECLIN | MARTEAU |
| `RHODES`, `METAL`, `MARIMBA`, `KALIMBA` | BRILLANT | TREMOLO | DECLIN | INHARMONIE (METAL : du xylophone au gong) |
| `GUITARE` | BRILLANT | TREMOLO | DECLIN | MARTEAU (à fond : l'archet) |
| `NAPPE`, `CORDES`, `VIOLONCEL`, `SAXO` | FILTRE | VAGUE | ATTAQUE | DURETE |
| `CHOEUR` | FILTRE | VAGUE | ATTAQUE | VOYELLE |
| `ORGUE`, `FLUTE`, `SHAKU`, `CLARINET`, `HAUTBOIS` | FILTRE | VAGUE | RELACHE | DURETE |
| `8B BASSE` | FILTRE | ARP CONSOLE | RESO | FORME |
| `8B PIANO` | FILTRE | ARP CONSOLE | RELACHE | FORME |
| `8B NAPPE` | FILTRE | ARP CONSOLE | ATTAQUE | FORME |
| `SPLIT`, `LOOPER` | FILTRE | VIBRATO | ATTAQUE | SCRATCH |
| `LOOPER`, cassette | FILTRE | VIBRATO | GARDE | SCRATCH (`LIBRE` : VITESSE K7) |
| `KEY` | FILTRE | GRAIN SON | ATTAQUE | SCRATCH |
| GLOBAL (`F7`) | FILTRE | DUB | PEIGNE | NOTE PEIGNE |

Sur la batterie, ils règlent tout le kit ; pad tenu, ce son seulement (`FILTRE` est toujours celui de toute la piste). Sur les basses, C est la résonance du filtre : A et C se jouent ensemble.

**Les boutons sont assignables** : tourner un réglage dans un menu, puis `FUNC + A` (ou B, C, D) le met sur ce bouton, pour cette piste. Un cadre dit ce qui a été mis sur quel bouton, et le bandeau d'aide le rappelle quand on tourne A-D. `FUNC + ce bouton tenu` remet le réglage de départ. Un réglage n'est jamais sur deux boutons : celui qu'il quitte reprend un réglage de départ. Un bouton choisi est gardé avec le morceau et reste en place quand on change d'instrument, si le nouvel instrument a ce réglage.

### L'ordre des effets

L'ordre dans lequel les effets s'enchaînent change beaucoup le son : une disto avant un filtre n'a pas la même couleur qu'après. Beaucoup de logiciels laissent le choisir ; EasyDAW le fige, pour rester simple. Voici le chemin du son, de haut en bas :

![L'ordre des effets : instrument, grain fort, mouvement, filtre, saturation, égaliseur, grain fin, compression, rythme, mix, envois, puis les effets du morceau et le master](img/ordre-des-effets.svg)

En bref : le grain fort (`CRUNCH`, `ECRASE`), le `FLANGER` et le `WAH` des basses passent avant le filtre, qui les adoucit ; `DISTO` et la petite radio (`LOFI` au-delà du milieu) après, pour salir le filtre. Puis l'égaliseur pour corriger, la cassette de `LOFI` gardée telle quelle (jamais refiltrée), `COMPRESSE`, et le rythme (`POMPE`, `HACHE`) en dernier, juste avant le mix : la compression ne remonte pas ce que `POMPE` et `HACHE` baissent. Les envois (`> REVERB`, `> DELAI`) partent après le volume de la piste. Sur les voix, le `FLOU` vient juste après la voix : son nuage passe dans tous les effets de la piste. Sur la batterie, `GRAVE` et `AIGU` agissent sur chaque son, et `PUNCH` vient en dernier, sur tout le kit. Le master commence par un coupe-bas de sécurité (20 Hz, pente raide) et finit toujours par le limiteur, qui retient les crêtes.

**Et ensuite** : le son de la piste rejoint celui des 6 autres, dans GLOBAL, la couche 5.

---

## 5. GLOBAL : tout le morceau

**Comment les 7 pistes et les blocs font un morceau ?** Les 7 pistes jouent ensemble. Leurs mesures forment un bloc, et jusqu'à 4 blocs se suivent. Ce qu'on règle ici agit sur tout le morceau.

<img src="img/couche-global.png" width="420" alt="Les touches de la couche GLOBAL : F7, et les 2 touches sous l'écran pour le bloc">

**À essayer** : lance un morceau avec `PLAY`, appuie sur `F7`, puis tourne `A` (`FILTRE`) vers la gauche. Tout le morceau devient sourd. Ramène-le au milieu.

### L'écran et ses 8 lignes

`F7` montre les 7 pistes et leurs pas (plus clair = joué plus fort), à gauche le niveau de chaque piste, à droite sa mesure qui joue et l'icône des automations (une petite courbe avec ses points) si elle en a ; `F7` encore revient à la piste (quand une ligne de piste est choisie, `F7` remet d'abord les boutons sur `GLOBAL`, puis encore : retour).

**`▲ / ▼` choisit une ligne**, une piste (1 à 7) ou `GLOBAL`, en bas (`F7` s'ouvre dessus). Les boutons suivent la ligne :

| Sur la ligne | A-D | `VALUE` | `◀ / ▶` |
|---|---|---|---|
| **d'une piste** | ses 4 réglages prêts, ceux de son écran (et ceux mis avec `FUNC` + bouton) ; appuyés : ses groupes, sur l'écran de la piste (`F7` : retour) | son volume ; appuyé : son mix | la longueur de la boucle de ses automations |
| **`GLOBAL`** | les réglages du morceau (plus bas) | l'amplitude des automations ; appuyé : toutes immobiles, encore : comme avant | la longueur de la boucle des automations du morceau |

En arrivant sur une piste, le nom de ses 4 réglages s'affiche en bas un moment.

Pour couper une piste ou l'écouter seule, voir [PISTE](#couper-une-piste).

### Les 4 blocs

Les 2 touches sous l'écran choisissent un bloc, `OK` l'allume ou le coupe, `FUNC + ▲ / ▼` copie / colle un bloc, `FUNC + ▶ / ◀`, ou `FUNC` et ces 2 touches, le double sur le suivant / le précédent. En bas de `GLOBAL`, entre les flèches de ces deux touches, `BLOC` et les 4 numéros : blanc = celui qu'on règle, gris = actif, sans fond = coupé ; un bloc demandé pendant la lecture clignote jusqu'à ce qu'il démarre.

Chaque bloc a sa propre `GAMME` et sa propre `NOTE` (`GLOBAL`, groupe C) : un bloc copié ou nouveau garde celles du bloc d'où il vient, puis on peut les changer pour ce bloc seul.

### Les réglages du morceau

A-D appuyés ouvrent ses 4 groupes. Hors groupe, les boutons A-D ont 4 réglages prêts : `FILTRE`, `DUB`, `PEIGNE` et `NOTE PEIGNE` (elle ne s'entend que si `PEIGNE` est monté) ; `FUNC` + bouton en met un autre, comme sur les pistes ; `VALUE` règle l'amplitude des automations (voir plus bas), `FUNC + VALUE` règle le **tempo** (le volume général = bouton VOLUME de la machine).

![GLOBAL, groupe A : FILTRE, SATURATION, PEIGNE, NOTE PEIGNE](img/ecran-global-couleur.png)

| Groupe | A | B | C | D |
|---|---|---|---|---|
| **A COULEUR** | FILTRE | SATURATION | PEIGNE | NOTE PEIGNE |
| **B ESPACE** | DUB | TPS DELAI | REV TAILLE | REV TON |
| **C NOTES** | GAMME | NOTE | HAUTEUR | DUREE |
| **D RYTHME** | TEMPO | SWING | TRITURE | COMPRESS |

- `GAMME` et `NOTE` : les notes que jouent les pads. 10 gammes : PENTA-, PENTA+, MAJEUR, MINEUR, BLUES, DORIEN, JAPON, MIN.HAR (mineur harmonique), MIXO (mixolydien), ORIENT ; puis `PERSO`, tes propres notes (MAJEUR tant qu'aucun pad n'a bougé).
- Sur `PERSO`, le groupe C montre un **piano** : les numéros des pads sur les touches, et en dessous la note de chaque pad (`+1` = une octave plus haut). Toucher un pad le joue ; pad tenu + `▲ / ▼` = un demi-ton, + `OCTAVE − / +` = une octave, pour toutes les pistes. `CLR` une fois remet le pad bougé en dernier sur la gamme d'où `PERSO` est partie ; `CLR` + un pad, ce pad ; `CLR` tenu puis `OK`, les 8 (et `NOTE`, `HAUTEUR` et `DUREE` par défaut), sans quitter le piano ; les retouches faites sur une piste restent, `FUNC + CLR` annule. A, B, C et D règlent toujours `GAMME`, `NOTE`, `HAUTEUR` et `DUREE`. Une retouche faite sur une piste s'ajoute par-dessus.
- `PEIGNE` fait chanter tout le morceau sur une note (`NOTE PEIGNE` : les notes de la gamme, `PERSO` comprise, d'une octave sous `NOTE` à une octave au-dessus ; un cran = une note, affichée avec son octave).

![GLOBAL, groupe C avec GAMME sur PERSO : le piano, le pad 3 tenu](img/ecran-global-perso.png)

- `DUB` : un écho de cassette sur tout le morceau, joué comme un instrument. Le bouton règle le temps de la répétition, librement du 1/32 à une mesure entière ; l'écran nomme toujours le temps calé sur le tempo le plus proche (1/32, 1/16, 1/8, 1/8 pointée, 1/4, 1/4 pointée, 1/2, 1/2 pointée, `1 MES`), sans s'y bloquer. Une flèche dit où tourner pour le toucher (▲ : monte un peu, vers la droite ; ▼ : redescends un peu), et la valeur est soulignée quand tu es pile dessus. Chaque cran le réveille : le morceau part dans l'écho, qui répète presque sans fin tant qu'on tourne ; on lâche, et les répétitions s'éteignent en une mesure et demie. Au-delà de 1/2, elles durent plus longtemps : sur `1 MES`, le morceau part dans l'écho pendant une mesure entière, qui revient de plus en plus faible sur trois mesures (en dessous de 46 BPM, la répétition s'arrête à 5,3 secondes). Changer de temps fait glisser la bande (un scratch). Ça s'enregistre comme le reste. Le morceau lui-même n'est jamais baissé : les répétitions s'ajoutent derrière lui, avec une petite saturation dans les aigus.
- `TPS DELAI` : le temps du délai des pistes, réglé comme `DUB`, mais jusqu'à la blanche seulement : librement du 1/32 au 1/2, avec les mêmes temps nommés et les mêmes flèches ; pour le décaler un peu du tempo, arrête-toi juste à côté d'une valeur soulignée. Changer de temps y glisse aussi (la hauteur se plie un instant).
- `REV TAILLE`, `REV TON` : la réverbe des pistes.
- `SWING` : 0 au milieu, tout tombe droit. **À droite, le swing serré** : un pas sur deux (2, 4, 6...) arrive en retard, le balancement du hip-hop ou de la house. **À gauche, le swing large** : le contretemps (pas 3, 7, 11, 15) arrive en retard et les pas autour s'étirent avec lui, le balancement du blues, du shuffle ou du jazz ; il s'entend même sur un rythme sans pas pairs. Les coups en retard sont un peu plus doux et jamais tout à fait pareils. Une mesure étirée (`ETIRE` autre que 16) ne swingue pas.
- `DUREE` : allonge ou raccourcit les notes de toutes les pistes, comme `DUREES` d'une piste (les deux s'ajoutent) : 0 = telles quelles, `-1` = un pas de moins, `+1` = un pas de plus, jusqu'à 16.
- `HAUTEUR` : toutes les notes montent ou descendent, en demi-tons.
- `FILTRE` : un filtre de DJ (à gauche les aigus partent, à droite les graves).
- `TRITURE` : un broyeur calé sur le tempo ; il rattrape des petits bouts du morceau et les répète, les joue à l'envers ou les ralentit, au hasard. Il part du milieu. Vers la droite, ces bouts prennent la place du morceau : un peu tourné, un accroc de temps en temps ; à fond, tout est haché, toujours en rythme. Vers la gauche, ils s'ajoutent au morceau : des petits détails dans les aigus, sans basses, qui s'effacent sur les attaques et jouent dans les creux. Au milieu, le morceau continue où il en est.
- `COMPRESS` rapproche le fort et le doux.
- `SATURATION` ajoute du grain dès les premiers crans, sans monter le volume.

### La boucle des automations

`◀ / ▶` choisit la longueur de la boucle où s'enregistrent les mouvements des réglages, ligne par ligne : un filtre qui s'ouvre sur 8 mesures sur la basse, un autre qui tourne sur 1.5 mesure sur le piano, pendant que la batterie joue sur une seule.

- De `1/2` à `16` mesures, par demi-mesures jusqu'à 4. Avec `1.5` ou `2.5` mesures, les mouvements se décalent un peu plus à chaque tour par rapport au rythme.
- La ligne `GLOBAL` part à 4 mesures. Une piste part sur `BLOC` : ses automations suivent ses blocs, chacun les siennes. Quand on choisit une longueur, elle reprend celles de ses blocs, l'une après l'autre ; de retour sur `BLOC`, chaque bloc retrouve les siennes.
- C'est une boucle à part : elle continue quand le bloc change et repart au début à chaque `PLAY`. Un bouton lâché garde sa valeur jusqu'au bout de la boucle. Un `STEP` tenu règle ce pas à chaque tour des mesures du bloc.
- Les notes ne changent pas, ni ce que chacune porte (hauteur, durée, force, roulement).

En bas de `GLOBAL`, la boucle de la ligne choisie, avec sa longueur à droite : un trait par mesure, blanc là où un réglage bouge, gris là où il reste où on l'a laissé, et la tête de lecture ; dans les groupes, `3/8` veut dire 3e mesure sur 8. Changer la longueur n'efface rien, `FUNC + CLR` revient en arrière. `$  PLUS DE PLACE` : les pistes ont ensemble 128 réglages qui bougent, le plus possible.

### L'amplitude des automations

Sur la ligne `GLOBAL`, `VALUE` règle l'ampleur de **toutes les automations**, celles du morceau et des 7 pistes (`AMPLITUDE AUTO`). Rien n'est effacé.

- **100 %** : comme enregistré.
- **Moins** : chaque mouvement se resserre autour de son propre milieu (sa valeur moyenne), comme une vague qui se calme. À **0 %**, le réglage reste sur ce milieu, sans bouger.
- **Plus** (jusqu'à 150 %) : il reste plus longtemps en haut et en bas, sans jamais dépasser le plus haut et le plus bas enregistrés.
- `VALUE` appuyé : 0 % d'un coup ; encore : comme avant. `CLR` : 100 %.
- Un choix (`GAMME`, `TYPE FILTRE`, `ENVERS`, un rythme) n'a pas de milieu : sous 50 %, il reste sur celui qu'on entend le plus longtemps.
- Un bouton tourné pendant `REC` s'entend et s'écrit toujours comme la main le règle. Lâché (0,7 s sans tourner), l'automation déjà écrite reprend, et rien n'est effacé après le dernier cran. S'il n'y en avait pas, la valeur reste. Un morceau s'ouvre toujours à 100 %.

### L'écran AUTOMATIONS (`F7` tenu)

**Qu'est-ce qui bouge dans ce morceau ?** Tenir `F7`, depuis n'importe quel écran (sauf le mode simple ; dans une song, ce sont [les siennes](#les-automations-de-la-song)) : une ligne par piste et une pour `GLOBAL`, avec le nombre de réglages qui bougent et la courbe de l'un d'eux. `F7` encore ferme.

![AUTOMATIONS : les 8 lignes et leurs courbes ; puis les réglages de la basse, un par un](img/ecran-automations.png)

| Geste | Ce que ça fait |
|---|---|
| `▲ / ▼`, ou un `TRK` | choisir la ligne |
| `OK` | ses réglages un par un, chacun avec sa courbe ; `▲ / ▼` en choisit un ; `OK` : retour |
| `CLR` | enlève les automations de la ligne choisie, ou du réglage choisi |
| `CLR` tenu | celles des 8 lignes, ou de toute la ligne ouverte ; la question dit combien |
| `CLR` + `A`-`D` | l'automation de ce bouton |
| `REC` + `PLAY`, puis `A`-`D` | en enregistre sur la ligne choisie |
| une ligne ouverte, `REC` + `PLAY`, puis `VALUE` | redessine la courbe choisie, là où passe le curseur |
| `◀ / ▶`, sur les 8 lignes | la longueur de la boucle de toute la ligne |
| `◀ / ▶`, une ligne ouverte | la longueur de la boucle de la courbe choisie seulement, 1/2 à 16 mesures |
| `VALUE`, sur les 8 lignes | l'amplitude de toutes les automations ; appuyé : 0 %, encore : comme avant |
| `TRK` tenu seul, puis lâché | cette piste en solo |

- Le nombre à droite d'une courbe est sa longueur en mesures : gris, celle de sa ligne ; blanc, la sienne. Un filtre sur 3 mesures et un volume sur 4 ne retombent ensemble que toutes les 12 mesures : la boucle bouge toujours.
- Une courbe réglée à part garde sa longueur quand on change celle de sa ligne. Ramenée à la longueur de la ligne, elle la suit de nouveau.
- `STEP + A-D` et les roulements restent sur le bloc.
- `VALUE` redessine n'importe quelle courbe de la liste, même celle d'un réglage absent de `A`-`D`. Sans `REC` et `PLAY`, il ne change rien.
- Enlever une automation ne change pas le réglage : il reste où il est. `FUNC + CLR` la rend.
- Quand la boucle d'une piste est sur `BLOC`, on voit (et on enlève) les automations du bloc qui joue, pas celles des autres blocs.
- `STEP + A-D`, dans la liste : ce qui a été tourné avec un `STEP` tenu.

**Et ensuite** : le morceau est complet. Il peut prendre sa place parmi d'autres, dans une song, la couche 6.

---

## 6. SONG : enchaîner les morceaux

**Comment les morceaux s'enchaînent ?** On met chaque morceau dans une place, et la song les joue à la suite, sans trou entre eux. Ils peuvent avoir des instruments, des sons et des tempos différents.

<img src="img/couche-song.png" width="420" alt="Les touches de la couche SONG : F4">

**À essayer** : `F4`, onglet `SONG` (les touches sous l'écran). `STEP 1`, puis `A` choisit un morceau. `STEP 2`, `A` en choisit un autre. `STEP 1`, et `PLAY`.

### Les 16 songs et leurs copies

- **16 songs** : `VALUE`, musique arrêtée, montre leur liste ; un `STEP` en choisit une, `VALUE` enfoncé lui donne un nom. Chaque song a 64 places (16 par page).
- **Chaque place joue une copie** du morceau choisi, faite toute seule. On peut la changer sans toucher à l'original, ni aux autres places. Le même morceau à 4 places : 4 copies, à varier une par une. Le même, répété sans changement : `B` **FOIS**.
- Quand les copies d'un même morceau sont différentes, une lettre les distingue : `4A`, `4B`. `N1` : un morceau commencé dans la song.
- **Reprendre l'original** : tourner `A` et choisir de nouveau son numéro ; la copie est refaite. Tourné d'un coup, aller et retour, `A` ne change rien : `COPIE GARDEE`. Le plus sûr : `FUNC + ▲` sur le morceau dans `MORCEAUX`, puis `FUNC + ▼` sur la place.
- **Pas besoin de STOP avant de copier** : un morceau fait ou retouché en jouant est copié tel qu'il est. `STOP D'ABORD` s'affiche seulement si la mémoire manque ; rien n'est copié alors.
- Les sons enregistrés ne sont pas recopiés tant qu'ils ne changent pas : les copies lisent le même fichier.
- Sur la carte, chaque song a son dossier : `ENAGA/DATA/EASYDAW/SONGS/SONG01/`, avec un dossier par copie (`M01`, `M02`...), les sons dans `SONS`, et `LISTE.TXT`, l'ordre des places à lire sur un ordinateur.

### Remplir les places

| Geste | Ce que ça fait |
|---|---|
| `STEP 1-16`, flèches | choisir une place |
| `A` **MORCEAU** | lequel des 64, avec son tempo |
| `B` **FOIS** | combien de fois de suite (1 à 16) |
| `A` à gauche, sur la place vide juste après la dernière | pose la case `LOOP` : la song repart à la première place, sans fin. Sans elle, la song s'arrête. `CLR`, ou `A` à droite, l'ôte |
| `C` **ENTREE** | comment il commence : `NET`, `FILTRE` (le son s'ouvre), `FONDU` (le volume monte) |
| `D` **SORTIE** | comment il finit : `QUEUE`, `NET`, `FILTRE`, `DUB`, `FONDU` |
| `STEP` tenu + `C` ou `D` | la durée de l'entrée, de la sortie : une demi-mesure, 1, 2, 4, 8 mesures, ou `TOUT` (toute la place, FOIS compris) |
| `STEP` tenu + `TRK` ou pads 1-4 | une piste ou un bloc coupé à cette place seulement |
| `FUNC + ▲ / ▼`, `FUNC + ◀ / ▶` ou les 2 touches sous l'écran | copier, coller la place ; la doubler à côté. Le morceau et FOIS sont copiés, pas l'entrée, la sortie ni les automations |
| `CLR` | une fois : ôte la place ; tenu : vide la song, après une question ; + `STEP` : les réglages de cette place par défaut. `FUNC + CLR` annule, `FUNC + OK` refait (une seule fois en arrière) |

### Jouer la song

`PLAY` part de la place choisie. `STEP` saute à une autre place, à la fin du tour en cours. `STOP` arrête et écrit tout sur la carte ; `STOP` encore revient au début. Avant le premier départ, les morceaux se chargent en mémoire (`CHARGE %`). La durée de toute la song est écrite sur l'écran, en minutes et secondes (avec `LOOP` : celle d'un tour).

Pendant qu'elle joue, l'écran est celui de `GLOBAL`, et les gestes aussi. En grand, la place qui joue ; à côté, la suivante et le temps qui reste ; dessous, les 7 pistes et `GLOBAL`, une mesure à la fois :

![La song qui joue : la place en cours, les pistes, et les 4 réglages de la ligne choisie](img/ecran-song.png) ![La fenêtre d'un passage : la fin d'un morceau à gauche, le début du suivant à droite](img/ecran-passage.png)

| Geste | Ce que ça fait |
|---|---|
| `TRK` | coupe la piste, la remet, quand tu le lâches |
| `TRK` tenu seul, puis lâché | cette piste en solo ; encore : les coupures d'avant |
| `▲ / ▼` | choisir la ligne : une piste, ou `GLOBAL` |
| `TRK` tenu + `A` à `D`, `VALUE` ou un pad | choisit cette piste d'un coup, et la règle ou la joue : ni coupure ni solo quand tu lâches. Elle reste choisie |
| `A` à `D` | les 4 réglages de la ligne |
| `VALUE` | le volume de la piste choisie ; sur `GLOBAL`, celui de toute la song |
| les pads du bas | jouer la piste choisie par-dessus la song, même coupée |
| `OCTAVE − / +` | l'octave des pads de cette piste (pas la batterie), écrite sur sa ligne. Elle reste d'une place à l'autre jusqu'à `STOP` ; les morceaux gardent la leur |
| `◀ / ▶` | choisir une autre place ; `STEP` : y aller au tour suivant |
| `OK` | entrer dans la place choisie ; l'écran la nomme si ce n'est pas celle qui joue |
| `F7` | une piste est choisie : `A` à `D` et `VALUE` reviennent à `GLOBAL`, l'écran reste. Déjà sur `GLOBAL` : [les automations](#les-automations-de-la-song) |
| `F7` tenu + `VALUE` | baisser les automations des morceaux ; `VALUE` appuyé : aucune, encore : comme avant ([plus bas](#baisser-les-automations-des-morceaux)) |
| `REC` | enregistre tout ça dans la song, à la piste choisie comme à `GLOBAL`, [les notes](#les-notes-de-la-song) aussi ; `REC` encore : fin |

**La song ne garde qu'un écart**, jamais le réglage du morceau. L'écran dit les deux : `BRILLANT +20 = 84`, 20 de plus que le morceau, donc 84. Les volumes sont en pour cent, 100 % : comme le morceau. Un réglage à choix (l'arpège, par exemple) est remplacé.

**Une piste coupée le reste** aux places suivantes, tant que tu ne la rends pas ; une piste remise aussi, si le morceau suivant l'avait coupée. Ta main passe avant ce que la song a enregistré pour cette piste. `PLAY` pendant la lecture : toutes les pistes se jouent (`FUNC + CLR` remet les coupures). Avec `REC`, la coupure s'écrit dans chaque place où elle dure, sur ce qui y était pour cette piste, et seulement là où la song est passée ; au retour au début par `LOOP`, elle s'entend encore mais ne s'écrit plus.

**Sans `REC`**, rien n'est gardé : les réglages reviennent comme le morceau dès qu'un autre morceau arrive, et tout, coupures comprises, à `STOP`.

**À savoir** : quand un morceau passe au suivant, un pad peut répondre un peu plus tard que d'habitude, 27 millièmes de seconde au plus, pendant une demi-seconde environ. `CHANSON` (le pad 8 du `LOOPER`) ne joue pas pendant la song.

### Entrer dans un morceau

`OK` ouvre le morceau de la place sur `GLOBAL`, avec ses blocs ; `F7` descend aux pistes et aux mesures, pour l'éditer comme d'habitude ; `F4` remonte à la song. Pendant la lecture, il tourne en boucle tant qu'on y est, puis la song reprend à la fin de son tour. On peut aussi y enregistrer (voix, batterie, LOOPER) : si on remonte pendant une prise, la song attend qu'elle soit finie. On y entend le morceau avec ses propres réglages, sans ceux de la song. En haut, `S3` dit qu'on est dans la 3e place : plein quand la song avance, en contour quand le morceau tourne en boucle ou que la musique est arrêtée. `OK` sur une place vide commence un nouveau morceau, au tempo du précédent.

### Le passage d'un morceau à l'autre

Pousser `B`, `C` ou `D` ouvre sa fenêtre : à gauche la fin du morceau, à droite le début du suivant. `PLAY` joue seulement cet endroit, en boucle, pour le régler en l'écoutant.

| Dans la fenêtre | Ce que ça fait |
|---|---|
| `A` **SORTIE** | `QUEUE` : les échos et la reverb continuent sur le suivant ; `NET` : tout s'arrête d'un coup, échos compris ; `FILTRE` : le son se ferme peu à peu, jusqu'au silence ; `DUB` : la fin part en échos, calés sur la noire (4 pas), qui s'éteignent sur 5 temps du suivant ; `FONDU` : le volume descend jusqu'à zéro |
| `B` | la durée de la sortie : une demi-mesure, 1, 2, 4, 8 mesures, ou `TOUT` (toute la place, FOIS compris) |
| `C` **ENTREE**, `D` | comment le suivant commence, et sa durée |
| `◀ / ▶` puis `TRK` | choisir la fin ou le début, et y couper une piste pendant le passage |
| `REC`, puis `A` à `D` | enregistre les réglages de `GLOBAL`, ou d'une piste avec son `TRK` tenu, à cet endroit |
| `OK` | ouvre le morceau du côté choisi ; `F4` revient à la fenêtre |
| `▲ / ▼` | le passage d'avant, celui d'après |

Les deux morceaux ne jouent jamais en même temps (la machine n'y suffirait pas) : au changement, seuls les échos et la reverb du premier restent.

### Les automations de la song

`F7` les montre, onglet `REGLAGES` (les deux touches sous l'écran passent à `NOTES`) : cinq lignes, `A` à `D` et le volume, le long des places. `TRK` montre celles d'une piste, `TRK` encore, ou `F7`, celles de `GLOBAL`. Sur la ligne `VOLUME, MUET`, le trait en bas montre où la piste est coupée. Le trait du milieu, c'est le morceau tel qu'il est.

- **Écrire** : `REC` pendant que la song joue, puis tourner. La courbe s'écrit sur toute la place, FOIS compris ; lâché, la courbe déjà écrite reprend.
- **À l'arrêt**, sans `REC` : une seule valeur pour la place choisie.
- **Effacer** : `CLR` ôte la ligne du dernier bouton tourné à cette place (`CLR` + un bouton : la sienne ; `CLR` tenu : les 5 affichées).
- **Le tempo** : `FUNC` + `VALUE`, de -60 à +60 BPM autour du tempo du morceau.

**`F7` tenu** : les automations d'une seule place, comme l'[écran AUTOMATIONS](#lécran-automations-f7-tenu) d'un morceau. `F7` encore ferme. `VALUE` y règle l'ampleur des automations du morceau ([plus bas](#baisser-les-automations-des-morceaux)).

![Les automations d'une place : ses 8 lignes ; puis celles de la basse, une par une](img/ecran-song-lignes.png)

| Geste | Effet |
| --- | --- |
| `▲ / ▼`, ou `TRK` | choisir une ligne : une piste, ou `GLOBAL` |
| `◀ / ▶` | la place d'avant, celle d'après |
| `OK` | ouvrir la ligne : `A` à `D`, le volume, et `MUET` (une piste) ou `TEMPO` (`GLOBAL`) ; `OK` encore : retour |
| `REC` + `PLAY`, puis `VALUE` | redessiner la courbe choisie avec `▲ / ▼`, là où la song joue ; lâché, la courbe déjà écrite reprend. `MUET` : à gauche coupe la piste, à droite la remet, jusqu'à la coupure écrite ensuite |
| `CLR` | ôter la ligne, ou la courbe ouverte, choisie ; tenu : tout ce qui est affiché |

Les automations sont à la place : elles la suivent si on en ajoute ou en ôte une avant elle. Celles du morceau continuent dessous. Ce qui se règle avec un STEP ou un pad tenu, et les canaux MIDI, n'ont pas de ligne dans la song.

### Baisser les automations des morceaux

Un morceau garde ses propres automations sous la song : si son filtre bouge déjà, il se bat avec ta main. **Tenir `F7` et tourner `VALUE`** règle leur ampleur (`AMPLITUDE AUTO`), par pas de 10 % : 100 % comme enregistré, **0 % elles ne bougent plus**, jusqu'à 150 %. Lâcher `F7` ramène à la page d'avant.

- **Ce qui est réduit** : toutes les automations enregistrées dans les morceaux, celles de `GLOBAL` et des 7 pistes ensemble.
- **À 0 %**, chaque réglage s'arrête sur la valeur moyenne de son automation, pas sur celle d'avant l'enregistrement ([le détail](#lamplitude-des-automations)).
- **Ce qui ne change pas** : ce qui est écrit avec les notes (`FORCE`, `DUREE`, `HAUTEUR`), et les pistes muettes enregistrées dans un morceau.
- **`F7` tenu + `VALUE` appuyé** : 0 % d'un coup ; encore : comme avant. Avec `F7` déjà ouvert (les 8 lignes d'une place), `VALUE` seul suffit.
- Les automations de la song, et ce que fait ta main, gardent toute leur ampleur.
- **Pendant la lecture**, sans `REC` : elle reste aux morceaux suivants, jusqu'à `STOP`, comme une piste coupée. Rien n'est gardé.
- **Avec `REC`, ou à l'arrêt** : elle est gardée dans la place, une valeur pour toute la place, et reprise à l'export. Avec `REC`, dans chaque place où elle dure.
- Autre chose que 100 % : la valeur s'affiche à côté de `GLOBAL`, sur la page `SONG`.
- `CLR` sur l'écran des 8 lignes, juste après l'avoir réglée, ou `CLR` tenu + `VALUE` : 100 %.
- Descendu dans un morceau (`OK`), c'est le réglage du morceau seul.

### Les notes de la song

**Une longue piste de notes, le long de toute la song.** Elle se joue **par-dessus** les notes des morceaux : elle ne les remplace jamais, et les morceaux ne changent pas. Pour ne plus entendre les notes du morceau dessous, coupe sa piste (`TRK`) : la coupure fait taire le morceau, pas les notes de la song.

- **Enregistrer** : `REC`, `PLAY`, puis choisis la piste (`▲ / ▼`, ou `TRK` tenu + un pad) et joue aux pads : ces notes sont gardées au moment exact où tu les joues. Chaque note garde sa piste, son instrument et ses réglages. Un clavier MIDI marche aussi.
- **Recommencer au même endroit** : avec le même `TRK`, les notes s'ajoutent (une octave, un accord). Avec un autre `TRK`, elles remplacent la mesure : une seule piste joue à la fois.
- **`FUNC + CLR`** ôte la dernière prise, et seulement elle ; `FUNC + OK` la remet.
- **Répétitions** : une note est à un seul endroit de la place. Avec `FOIS` à 4, elle s'entend une fois, dans le tour où tu l'as jouée. Avec `LOOP`, elle revient à chaque tour de la song.
- Sur les basses, qui jouent une note à la fois, celle de la song passe avant celle du morceau.
- Une place emporte ses notes si on en ajoute ou en ôte une avant elle. Copier une place ne copie pas ses notes ; l'ôter les enlève (`FUNC + CLR` les rend). 2048 notes au plus par song.

**Les retoucher** : `F7`, puis `NOTES`. En haut, la piste de notes le long des places, avec le numéro du `TRK` ; en dessous, une mesure et la suivante. Les notes de la song sont claires, celles du morceau en gris derrière.

![Les notes de la song, une note choisie ; puis l'export de toute la song](img/ecran-song-notes.png)

| Geste | Effet |
| --- | --- |
| `◀ / ▶` | la note d'avant, la suivante |
| `▲ / ▼` | la mesure d'avant, la suivante |
| `TRK`, puis un pad | la piste et la ligne des notes à poser |
| `STEP` | pose une note, ou l'ôte ; dans la mesure d'une autre piste, une question avant de la remplacer |
| `A` **HAUT** | la hauteur, de note en note dans la gamme |
| `B` **DUREE** | la longueur |
| `C` **FORCE** | la force |
| `D` **TEMPS** | la place dans la mesure, par petits pas ; `-` ou `+` : un peu avant ou après le `STEP` |
| `STEP` tenu + `A` à `D`, ou `OCTAVE` | règle les notes de ce pas |
| `OCTAVE` | la page d'octave, comme dans un morceau |
| `CLR` | ôte la note choisie ; + `STEP` : celles de ce pas ; + `▲ / ▼` : la mesure ; tenu : toutes celles de la place, après une question |

**Et ensuite** : c'est la couche du haut. La song et ses morceaux sont gardés sur la carte SD, le chapitre suivant.

---

## 7. MORCEAUX : la carte SD

**Où va ma musique ?** Sur la carte SD, à chaque `STOP`. On y ouvre, copie et nomme les morceaux, et on les en sort vers un ordinateur.

### Ouvrir et garder un morceau

- **`F4` : les morceaux** (en bas, trois onglets, `MORCEAUX`, `SONG` et `PRISES` ; les deux touches sous l'écran passent de l'un à l'autre) : 64 places (4 banques de 16, comme les `STEP`). `STEP` ou `OK` ouvre un morceau (celui en cours est gardé ; pendant la lecture, ça la couperait : appuyer deux fois), `▲ / ▼` choisissent dans la liste, `◀ / ▶` changent de colonne ou de banque. La liste montre 16 morceaux : le numéro, puis le nom (ou le tempo d'un morceau sans nom), et son dessin.
- **Quand la carte est écrite** : jamais pendant la lecture, sauf si tu enregistres directement dessus (`CHANSON`, ou `FUNC + REC`). Un son enregistré en jouant attend en mémoire (`GARDE AU STOP`) ; `STOP`, ou changer de morceau, écrit tout. `STOP` attend d'abord que les échos et les reverbs se taisent (de 1 à 4 secondes, jusqu'à 12 après un `DUB`), pour ne pas les couper : `SAUVE...` veut dire que ce n'est pas encore écrit, attendre avant d'éteindre ; `STOP: MORCEAU SAUVE`, que c'est fait. `PLAY` avant la fin : ce sera écrit au `STOP` suivant. Changer de morceau n'ouvre l'autre qu'une fois tout écrit ; si la carte refuse, `PAS SAUVE: ENCORE` : le morceau reste là, appuyer encore l'ouvre quand même (ce qui n'est pas écrit est perdu).
- **Pendant l'ouverture** : dès que ça dure plus de 0,3 seconde, un écran donne le numéro du morceau, `CHARGE 45%` et les 7 pistes, chacune allumée quand elle est en mémoire. `PLAY` appuyé là attend (`PLAY ATTEND`) et le morceau part dès qu'il est ouvert ; `STOP` annule ce départ. Les autres touches attendent la fin. Un WAV perdu ou abîmé n'empêche pas le morceau de s'ouvrir, avec tout le reste. Un son abîmé, ou une piste importée qui n'est plus sur la carte, est dit une fois le morceau ouvert, puis à chaque appui sur son pad (`TRK1 PAD3 ILLISIBLE`, `TRK7 PAD4 ABSENT`). Un morceau que la carte ne peut pas lire ne s'ouvre pas (`MORCEAU ILLISIBLE`, `PAS DE CARTE`) : celui en cours reste là.
- **Après un arrêt brutal** de l'appli, tant que la machine est restée allumée : rouvre EasyDAW, il propose de retrouver le morceau (`ARRET BRUTAL`, `RETROUVER MORCEAU ?`), même ce qui n'était pas encore écrit. `OK` = oui : il revient sur une place libre, celui de la carte ne change pas. `CLR` = non. Une machine éteinte, elle, a tout oublié depuis le dernier `STOP`.

### Nommer et copier

- **Donner un nom** : `VALUE` appuyé sur un morceau. Les touches deviennent un clavier, dessiné à l'écran : `STEP 1-16` = A à P, `TRK 1-7` = Q à W, pads 1 à 3 = X, Y, Z. `OCTAVE +` montre les chiffres et `- + ! ( )`, `OCTAVE -` revient aux lettres. `◀ / ▶` déplacent le curseur (`▶` à la fin : un espace), `CLR` efface une lettre. `OK`, ou `VALUE` encore, garde le nom ; `F4` annule. 7 lettres au plus. Pendant ce temps les pads ne jouent pas ; `PLAY` et `STOP` marchent toujours. Un nom vidé redonne le tempo.
- **Un dessin** : `VALUE` tourné sur un morceau, ou les pads 4 à 8 du clavier : étoile, cœur, flamme, éclair, robot, ou aucun. À toi de dire ce qu'ils veulent dire.
- Une copie entière prend le nom avec un numéro (`DEPART`, puis `DEPART2`) ; supprimer un morceau enlève aussi son nom et son dessin.
- **Copier** : `FUNC + ▲` copie le morceau choisi, `FUNC + ▼` le colle à la place choisie en demandant quoi : `◀` les **NOTES**, `▶` les **REGLAGES** (sons, effets, mix), `▼` **TOUT** (une place déjà prise demande d'appuyer encore). `FUNC + ◀ / ▶`, ou `FUNC` et les 2 touches sous l'écran, double le morceau sur la place d'à côté. Pendant la lecture, la copie est le morceau tel qu'il est quand tu colles ; elle est écrite au `STOP` (`COPIE EN 21 AU STOP`) : pas d'autre copie d'ici là, et ne pas éteindre avant.
- **Reprendre un morceau du mode simple** : après la quatrième banque, `▶` montre `MODE SIMPLE`, les 32 morceaux du [mode simple](#le-mode-simple-pour-apprendre). `OK` ou un `STEP` en fait une copie sur ta première place libre et l'ouvre (`COPIE EN 7`) ; `FUNC + ▲`, puis `FUNC + ▼` sur une de tes places, la met où tu veux. L'original ne change pas et reste dans le mode simple ; rien ne va de tes autres morceaux vers ceux-là. La copie sonne pareil, au même tempo. Ses 16 pas, qui valent 2 mesures, deviennent 2 mesures de 16 pas : une note tous les 2 pas, et des pas libres entre elles pour en ajouter.

### Exporter vers un ordinateur

Pour Ableton ou un autre logiciel : `REC` sur un morceau, puis `OK`. L'appli range dans un dossier un WAV par piste, plus le mix entier : `ENAGA/DATA/EASYDAW/EXPORT/M03_01 120BPM/`, avec `0-MIX.WAV`, `1-BATTERIE.WAV`, `2-BASSE.WAV`... (le numéro du morceau, celui de l'export, le tempo ; le numéro de la piste sur les pads et son instrument). Si le morceau a un nom, il y est aussi : `M03_01 DEPART 120BPM/` et `0-MIX DEPART.WAV`. Le dessin, lui, n'y est pas.

- **Tout démarre au même instant et a la même longueur** : pose les fichiers côte à côte au début, règle le logiciel sur le tempo du dossier, c'est calé.
- **Une piste** garde son instrument, ses effets, son volume, son pan, et sa part du `DELAI` et de la `REVERB`. Les effets de `GLOBAL` ne sont que dans le mix. Une piste muette ou vide n'est pas exportée ; pendant un `SOLO`, seule sa piste est exportée.
- **La longueur** : les blocs actifs, une fois chacun, puis la fin des échos (8 secondes au plus). Si `CHANSON` joue, le morceau tourne jusqu'à sa fin.
- Rien ne sort des enceintes pendant ce temps : le son est calculé, pas joué, donc sans craquement possible. `STOP` annule et ne laisse rien sur la carte. Un autre morceau que celui en cours s'ouvre d'abord (pendant la lecture, appuyer deux fois).
- **Toute la song en un seul WAV stéréo** : page `SONG`, musique arrêtée, tiens `REC`, puis `OK`. Elle est recalculée du début à la fin, avec ses passages, ses automations, ses coupures et ses notes, jusqu'à la fin des derniers échos (avec `LOOP` : un tour). L'écran montre l'avancement ; `STOP` annule. Le fichier est dans `F4`, onglet `PRISES`, au nom de la song. Le plus sûr : jouer avec `REC`, retoucher, puis exporter.
- Pour enregistrer ce que tu joues en direct, c'est `FUNC + REC`, voir [plus bas](#enregistrer-ce-qui-sort).

### Mettre des pistes ou des WAV dans le LOOPER

- **Reprendre un export dans le LOOPER, pour ajouter des pistes** : à la fin de l'export, `OK` (dans un nouveau morceau). Ou plus tard : `F4`, onglet `PRISES`, l'export est dans la liste après les enregistrements (`OK` écoute son mix), toucher `TRK 7`, choisir avec `▲ / ▼`, puis `OK` :
  - **`NOUVEAU MORCEAU`** : il s'ouvre au même tempo, avec les réglages de `GLOBAL` (pas leurs automations) : chaque piste est sur un pad du `LOOPER`, et les 6 autres pistes sont vides. Le morceau d'origine ne change pas. Le mix n'est pas repris : il doublerait les pistes.
  - **`CE MORCEAU`** : remplit le `LOOPER` du morceau ouvert ; ses autres pistes, son tempo et `GLOBAL` ne bougent pas. Si des boucles vont être remplacées, l'écran dit combien.
  - Les pistes sont en stéréo et en pleine qualité. Elles tournent d'un bout à l'autre, calées entre elles, et la fin des échos continue sous le tour suivant. Jusqu'à **64 secondes** (4 blocs de 4 mesures à 60 BPM) pour 7 pistes, elles tiennent en mémoire ; plus long, la suite est lue sur la carte pendant la lecture.
  - Après l'ouverture du morceau, ces pistes finissent de se charger (`CHARGE 45%`), plus longtemps si elles sont longues : l'icône de `TRK 7` est grise, et un pad pas encore prêt le dit. `PLAY` appuyé avant la fin attend que tout soit là (`PLAY ATTEND`, la touche clignote), puis le morceau part avec toutes ses pistes ; `STOP` annule. Si une autre machine donne l'horloge, rien n'attend : chaque piste entre à sa place dès qu'elle est là.
  - Sur ces pads : le `VOLUME` de chacun (`F8`), couper un pad (pad tenu + `STOP`) ou toute la piste ; le volume, le pan et le `DELAI` de la piste. `SYNTHESE` et les autres effets de `PISTE` n'y font rien (`PISTE: SANS EFFET`) : ils sont déjà dans le son. Les effets de `GLOBAL` marchent.
  - **Le tempo** : `F8`, onglet `ETIRER`, bouton D, `SUIT TEMPO`, pour chaque pad. `OUI` : la piste va plus vite et plus aigu quand le tempo monte, comme un vinyle. `NON` : toujours pareille. Un export commence sur `OUI`.
  - `CLR` + pad l'enlève du morceau (le fichier reste sur la carte). Effacer l'export (onglet `PRISES`, `CLR`) enlève aussi ces pistes des morceaux qui s'en servent (`PISTE ABSENTE`).
- **Un dossier de WAV à toi dans le LOOPER** : sur l'ordinateur, le mettre dans `ENAGA/DATA/EASYDAW/EXPORT/` ; il apparaît dans `F4`, onglet `PRISES`, et `TRK 7` le charge en une fois, comme un export. Du `LOOPER`, on y va aussi par `F8` : `IMPORTER UN DOSSIER`, sous la liste des 8 boucles.
  - Un fichier par pad, dans l'ordre des noms. Le `LOOPER` a 7 pads (le 8 est `CHANSON`) : s'il y a plus de fichiers, l'écran le dit et prend les 7 premiers.
  - WAV mono ou stéréo, 16 ou 24 bits, 44,1 ou 48 kHz, courts ou longs. Chaque son est lu du début à la fin.
  - Des fichiers tous de la même longueur suivent le tempo (celui écrit dans le nom du dossier, comme `JAM 100BPM`, sinon celui du morceau) ; de longueurs différentes, non. `SUIT TEMPO` change ça pad par pad.

### Enregistrer ce qui sort

- **Ce qui sort, en direct** : `FUNC + REC` (de l'écran de la piste, de `GLOBAL`, de `F8` ou de la page `SONG`), puis `PLAY` lance l'enregistrement, `STOP` le finit (30 minutes au plus). Sur la page `SONG`, c'est toute la song, passages compris, avec ce que tu joues dessus ; il finit tout seul après les derniers échos, ou à `STOP` si la song est en `LOOP`. Les fichiers se retrouvent dans `F4`, onglet `PRISES`.
- **`F4`, onglet `PRISES` : les enregistrements** (WAV) : `▲ / ▼` choisir, `OK` écouter, le bouton A = à partir de quelle seconde, VALUE tourné = son dessin, VALUE appuyé = renommer (le même clavier que pour un morceau, 8 lettres au plus), un `TRK 5-7` = le charger sur cette piste (LOOPER : puis toucher un pad).

### Annuler, et répondre aux questions

- **Annuler / refaire** : `FUNC + CLR` annule, `FUNC + OK` refait (10 fois). Chaque annulation agit dans le bloc où tu avais fait le changement ; si ce n'est pas celui qu'on entend, l'écran dit lequel.
- Dans les listes (morceaux, sons, enregistrements), **`CLR`** supprime ce qui est choisi, toujours après une question.
- Quand une question est à l'écran, `OK` = oui, une autre touche = non ; `STOP` dit non et arrête la musique.
- `PLAY` et `STOP` ne changent pas d'écran (ils quittent seulement l'enregistrement au micro).

---

## Le mode simple, pour apprendre

**Et pour jouer sans rien risquer ?** Musique arrêtée, tiens `F4` : EasyDAW passe en `MODE SIMPLE`. C'est la même appli, avec les mêmes pistes, les mêmes noms et les mêmes gestes, mais moins de choses : un bouton n'y a qu'une fonction et il n'y a pas de menus de réglages. C'est un mode simplifié pour apprendre : il a ses 32 morceaux, à part des autres, et n'ouvre pas ceux du mode normal. De là, tu peux [ouvrir une copie des siens](#nommer-et-copier). Tout se sauvegarde tout seul, à l'arrêt.

![Une piste du mode simple : la grille, et les 4 boutons en dessins](img/simple-piste.png) ![Les morceaux du mode simple, en cartes](img/simple-morceaux.png) ![Une song du mode simple : un morceau par place](img/simple-song.png)

**Pour en sortir** : `FUNC` et `F4` tenus ensemble 3 secondes. Tu retrouves ton dernier morceau.

Éteindre la machine n'en fait pas sortir : l'appli se rouvre en mode simple.

### Jouer et poser des notes

- **Les pads du bas** jouent, **la rangée du haut** (`TRK 1` à `TRK 7`) change de piste, `PLAY` lance et `STOP` arrête.
- **Les 16 `STEP`** posent ou enlèvent les notes, sur la ligne du dernier pad touché. Ils font 2 mesures de 8 pas, toujours toutes visibles.
- **`REC` court**, puis `PLAY` : ce que tu joues sur les pads s'enregistre. Les boutons tournés aussi : [plus bas](#les-boutons-qui-bougent-tout-seuls).
- **`F8`** : un autre kit ou un autre instrument, avec `▲ / ▼`, puis `OK`.
- **Un seul son de la batterie** : `TRK 1`, `F8`, puis toucher un pad : la liste montre tous les sons, de tous les kits. `▲ / ▼` en prend un autre, entendu tout de suite ; `◀ / ▶` saute à la famille suivante. Les autres pads ne changent pas. `TRK 1` revient aux kits ; choisir un autre kit change les 8 sons.
- **`OCTAVE`** monte ou descend les pads d'une octave (pas la batterie ni le `LOOPER`), avec `F7` ouvert et pendant une song aussi. Toutes les notes restent sur le même écran : une note coupée en bas est plus haute, coupée en haut plus basse, un peu plus à chaque octave. Un `STEP` déjà rempli enlève sa note, quelle que soit l'octave.
- **`F7`** : tout le morceau. `A` à `D` y règlent le morceau entier ; `▼ / ▲` choisit une piste, et ils règlent alors celle-là (`F7` : de nouveau tout le morceau ; `F7` encore ferme). Un `TRK` y coupe ou remet sa piste ; tenu avec un bouton ou un pad, il la choisit. Sur tous les écrans, `TRK` tenu + `STOP` la coupe aussi, `TRK` + `PLAY` la remet ; `TRK` tenu seul, puis lâché, la fait entendre sans les autres (SOLO ; pas si un pad a joué pendant ce temps), et le tenir encore les fait revenir. En lecture, `PLAY` seul remet toutes les pistes coupées ; `FUNC` + `CLR` les recoupe.
- **La vitesse** : `FUNC` + `VALUE` tourné, ou `FUNC` + `PLAY` tapé en rythme, de 80 à 180 (sauf sur la page `SONG`).
- **Annuler** : `FUNC` + `CLR` ; `FUNC` + `OK` refait. `FUNC` touché seul ne change rien.
- **Effacer** : `CLR`, un appui court, efface la ligne choisie. `CLR` tenu efface toutes les notes de l'écran, après une question (`OK` : oui, une autre touche : non). `CLR` tenu + un pad n'efface que ses notes, après la même question. `CLR` tenu + un `STEP` remet la note de ce pas comme au départ, sans l'enlever.
- **Régler une note** : tenir son `STEP`. `VALUE` règle sa force, `▲ / ▼` sa hauteur par demi-tons, `◀ / ▶` sa durée (16 pas au plus), `OCTAVE` son octave (pas la batterie). Un `STEP` pose ou enlève sa note quand on le lâche ; s'il a servi à régler, la note reste.
- **`F3`** : l'aide de l'écran où l'on est ; `▲ / ▼` la font défiler, `VALUE` change la langue, `F3` encore la ferme.
- Une touche qui ne sert qu'au mode normal ne fait rien ici : avec `FUNC`, l'écran dit `PAS EN MODE SIMPLE`.

### Les 4 boutons

Tourner un bouton montre son nom et son dessin en grand. Le tenir remet le réglage comme au départ. `VALUE` règle le volume de la piste. Les réglages extrêmes, qui rendraient la piste muette ou trop forte, sont hors d'atteinte. `FILTRE` et `TRITURE` partent du milieu et vont dans les deux sens. `FILTRE` à gauche coupe les aigus, à droite les graves.

| Piste | A | B | C | D |
|---|---|---|---|---|
| **BATTERIE** | FILTRE | > DELAI | TENSION | CRUNCH SON |
| **BASSE** | FILTRE | WAH | DUREE | DISTO OSC |
| **PIANO** | BRILLANT | RELACHE | > DELAI | ARPEGE |
| **NAPPE** | HACHE | VAGUE | > REVERB | DURETE |
| **SPLIT** | HAUTEUR | ROBOT | > DELAI | SCRATCH |
| **KEY** | FILTRE | GRAIN SON | > DELAI | SCRATCH |
| **LOOPER** | FILTRE | ROBOT | > DELAI | SCRATCH |
| **`GLOBAL`** (`F7`) | FILTRE | DUB | PEIGNE | TRITURE |

Un autre instrument ou un autre kit peut changer un de ces réglages.

### Les boutons qui bougent tout seuls

![A bouge tout seul : le signe est à côté de sa lettre](img/simple-automation.png)

- **Enregistrer** : `REC`, `PLAY`, puis tourner `A` à `D`, ou `VALUE` sur une piste. Le mouvement dure les 2 mesures et recommence. Ça marche sur les 7 pistes et sur `F7`. `REC` encore : c'est fini.
- **Le voir** : un petit signe de courbe à côté de la lettre du bouton, et sa valeur qui bouge toute seule. Le volume n'a pas de signe : c'est sa barre, en haut, qui bouge.
- **Refaire un bout** : `REC`, et tourner. Bouton lâché, l'ancien mouvement reprend.
- **Effacer** : `CLR` tenu et tourner le bouton. Le tourner sans `REC` l'efface aussi (`EFFACEE`) : la main reprend le réglage.
- **`FUNC` + `CLR`** annule : tout ce qui a été tourné pendant un enregistrement part d'un coup, ou ce qui a été effacé revient.

Une copie du morceau garde ses mouvements, et la song les joue.

### Ta voix et tes sons

Le micro intégré ne marche qu'avec un casque branché ; sinon l'écran le demande (`BRANCHE UN CASQUE`).

- **`SPLIT` et `KEY`** : `REC` long, puis parle ou chante. `REC` encore finit. `SPLIT` coupe ta voix en 8 bouts, un par pad.
- **`KEY`, puis `F8`** : le son enregistré. `A` = `ENVERS`, `B` = `DEBUT`, `C` = `FIN`, `D` = `HAUTEUR`, demi-ton par demi-ton, pour l'accorder. Un bouton tenu revient comme au départ ; `OK` sort.
- **`LOOPER`** : tenir un pad enregistre par-dessus, comme une cassette. Le lâcher fait jouer.
- **Batterie, un petit jeu** : choisir un pad, `REC` long, puis faire un son juste après 1, 2, 3, 4. Trop tôt ou trop tard, l'ancien son reste et tu recommences. `REC` long puis `CLR` : le son du kit revient.

### Les morceaux et la song du mode simple

- **`F4`** : les 32 morceaux du mode simple, en cartes, sur 2 pages. Les flèches en choisissent un (son cadre clignote), `OK` l'ouvre ; un `STEP` l'ouvre directement. `VALUE` tourné choisit son dessin parmi 16.
- **Copier, pour faire une variation** : `FUNC` + `▲` copie le morceau choisi, les flèches ou un `STEP` choisissent une place vide (rien ne s'ouvre), `FUNC` + `▼` colle. `FUNC` + `▶` fait tout d'un coup, sur la prochaine place vide. Une copie ne va jamais sur un autre morceau : l'écran dit `PLACE PRISE`. En lecture, la copie s'écrit à `STOP`.
- **Effacer** : musique arrêtée, `CLR`, puis `OK` à la question. Le morceau choisi disparaît ; les copies que joue une song restent. `FUNC` + `CLR` ne le rend pas.
- **Les 4 songs** : `F4`, puis la touche sous `SONG`. `VALUE` montre les 4, `STEP 1` à `4` en ouvre une. Une touche `STEP` choisit une place, `A` y met un morceau, `B` dit combien de fois il joue (1 à 4). `PLAY` joue la song à partir de la place choisie. `CLR` enlève la place.
- **Pendant qu'elle joue** : `TRK` coupe une piste et la remet, `TRK` tenu seul la fait entendre sans les autres, `▲ / ▼` choisit une piste ou `GLOBAL` : `A` à `D`, `VALUE` et les pads sont alors les siens. `TRK` tenu + un bouton ou un pad la choisit aussi. `F7` remet les boutons sur tout le son. Une piste coupée le reste aux morceaux suivants ; `PLAY` les remet toutes. Rien ne s'enregistre : les réglages reviennent au morceau suivant, et tout à `STOP`.
- **En boucle** : sur la place vide juste après la dernière, `A` à gauche pose la case `LOOP`, la song repart au début sans s'arrêter. `CLR` l'ôte.
- **Les transitions**, à l'arrêt : `C` dit comment la place commence (`NET`, `FILTRE` qui s'ouvre, `FONDU`), `D` comment elle finit (`NET`, `QUEUE`, `FILTRE`, `DUB`, `FONDU`), comme dans [la song du mode normal](#le-passage-dun-morceau-à-lautre). `STEP` tenu + `C` ou `D` règle leur durée : 1, 2, 4, 8 mesures ou toute la place. `CLR` tenu + un `STEP` remet la place comme au départ, son morceau reste.
- **La song joue des copies** : les morceaux ne changent pas. `OK` ouvre la copie d'une place : en haut, `S3` rappelle qu'on est dans la 3e place de la song.

---

## 8. Les raccourcis, triés

### `CLR` : effacer

Partout la même règle : **`CLR` n'efface que ce que l'écran montre**.

- **Une fois** : ce qui est choisi, tout de suite.
- **Tenu** : tout l'écran, après une question (`OK` = oui, n'importe quelle autre touche = non).
- **Avec une chose** (un bouton, un `STEP`, un pad), dans un ordre ou dans l'autre : cette chose seule.

Pendant qu'on appuie, l'écran rappelle ce que `CLR` fait ici ; après, un cadre dit ce qui vient de partir, et `FUNC + CLR` le rend.

| Où | Une fois | Tenu |
|---|---|---|
| **Écran de la piste** | la note choisie avec `◀ / ▶`, sinon les notes affichées de la ligne choisie | toutes les notes affichées |
| **4 réglages affichés** (groupe A-D, page d'un son dans `F8`) | le dernier bouton tourné, par défaut, son automation avec | ces 4 réglages par défaut |
| **`GLOBAL`** (ligne `GLOBAL` ; sur la ligne d'une piste : pareil, pour cette piste) | le dernier bouton tourné, par défaut (l'amplitude : 100 %) | les 4 réglages affichés, par défaut |
| **`AUTOMATIONS`** (`F7` tenu) | la ligne ou le réglage choisi | les 8 lignes, ou toute la ligne ouverte |
| **La piste, dans `F8`** (liste des instruments, des kits, page d'un enregistrement) | batterie : ôte tes sons ; `LOOPER` : vide la boucle choisie (après une question) | **toute la piste par défaut** : MIDI, SYNTHESE, PISTE, volume, automations. La question dit ce qui part ; les notes, l'instrument et les enregistrements restent |
| **`SONG`** (`F4`) | ôte la place ; fenêtre du passage et `F7` : le dernier bouton tourné | vide la song (les morceaux restent) ; fenêtre du passage : tout ce passage par défaut ; `F7` : les automations affichées, ou les notes, à cette place |
| **Listes** (morceaux, sons, enregistrements) | supprime ce qui est choisi, après une question | pareil |

**Avec une chose** :

| `CLR` + | Ce qui part |
|---|---|
| un bouton tourné | son automation, `REC` allumé ou non ; le réglage ne bouge pas. Sur une note choisie avec `◀ / ▶` : ce réglage de la note, par défaut |
| un `STEP` | les réglages de ce pas, la note reste ; sur `C LIGNE` ou `D MESURE`, de toute la ligne ou de toute la mesure (après une question) ; dans la `SONG` : les réglages de cette place |
| un pad, sur la séquence | ses notes affichées, après une question. `LOOPER`, l'ordre compte : pad puis `CLR`, ses notes ; `CLR` puis pad, sa boucle et ses steps |
| un pad, menu ouvert | ceux des 4 réglages affichés que ce pad a à lui, par défaut, après une question |

Pas touchés : `ETIREMENT`, `TRANSPOSE` et `MODE` des sons enregistrés (`F8`, onglet `ETIRER`), et `DEBUT` et `FIN` de `KEY`, placés autour du son pendant l'enregistrement.

**Le petit point** : il dit qu'un réglage n'est plus à sa valeur par défaut. Dans la barre du menu, il est sous l'icône du menu concerné (MIDI, SYNTHESE, PISTE), et sous la lettre de l'onglet du groupe ; dans le groupe, il est à côté de la lettre du bouton. Une automation garde son propre signe.

`FUNC + CLR` ne rend pas ce qui est un fichier : un morceau, un son enregistré, un enregistrement. La question le dit avant : `(PAS D'ANNULATION)`. La dernière prise du LOOPER, ou la dernière boucle effacée, revient avec son son.

### Appuyer encore : revenir

- `TRK` de la piste où l'on est : ouvre ses menus, puis passe de MIDI à SYNTHESE à PISTE, et de nouveau à MIDI. `OK` en sort.
- `A`, `B`, `C`, `D` : ouvre le groupe. `OK` : en sort, et ne touche pas aux mesures pendant une seconde. `VALUE` : le mix ; encore, ou `OK` : retour.
- `F3` : le bandeau d'aide, allumé ou éteint. `F4` (morceaux), `F7` (GLOBAL), `F8` (son) : encore = retour. `F7`, si les boutons sont sur une piste : d'abord `GLOBAL`.

### Tenir une touche

| Touche tenue | Ce que ça fait |
|---|---|
| `TRK` | seul, puis lâché, partout : sa piste seule (solo), le menu reste ouvert ; tenu encore : les mutes d'avant |
| `A`-`D` | 4 réglages affichés : celui de ce bouton par défaut, sur tous les écrans (rien si on tourne un bouton en même temps) ; les 4 d'un coup : `CLR` tenu. `A` dans MIDI, NOTES : les pads retouchés de la piste aussi |
| `STEP` | l'édition de ce pas ([voir plus haut](#step-tenu--chaque-note-à-part)) |
| `REC` | sur une piste : un son au micro (batterie : puis toucher un pad ; voix : la voix) ; page `SONG`, musique arrêtée : exporter toute la song |
| `F7` | toutes les [automations](#lécran-automations-f7-tenu) du morceau |
| `F8` | les sons enregistrés du morceau |
| `F3` | le manuel de l'écran où l'on est |
| `CLR` | voir le tableau `CLR` |

### Tenir une touche et en toucher une autre

| Tenu | + | Ce que ça fait |
|---|---|---|
| un pad | `▲ / ▼` | sa note un demi-ton plus haut / bas (jouée et posée) ; dans `F8` : le son d'avant ou d'après, entendu tout de suite (`TRK 1-4`) |
| un pad | `OCTAVE − / +` | sa note une octave plus bas / haut (`TRK 2-4`, `KEY`) ; dans `F8` : l'octave de tous les pads |
| un pad | `STOP` / `PLAY` | met sa note en pause / la relance (LOOPER : la boucle, qui revient en place) |
| un pad | `CLR` | ses notes affichées ; menu ouvert : ses réglages affichés, par défaut (après une question) |
| un pad | `REC` | voix : enregistre ce pad (LOOPER : sa boucle) |
| un pad | un bouton tourné | batterie, `SPLIT`, `KEY`, `LOOPER` : ce pad seulement |
| un `TRK` | `STOP` / `PLAY` | coupe cette piste / la remet, de n'importe quel écran |
| un `STEP` | `▲ / ▼`, `◀ / ▶` | la note un demi-ton plus haut / bas, sa `DUREE` |
| un pad ou un `STEP` | dans `F8` aussi | les mêmes gestes que sur la séquence, sauf un pad + `▲ / ▼` ou `OCTAVE` (ci-dessus) et `CLR`, qui n'y touche pas aux notes (`FUNC` + `CLR` / `OK` : annuler / refaire) |
| un `STEP` | `VALUE` tourné | la `FORCE` de la note |
| un `STEP` | `OCTAVE − / +` | la note une octave plus bas / plus haut |
| un `STEP` | `A`-`D` | les pages NOTE, REPETE, LIGNE, MESURE |
| `CLR` | un bouton tourné | enlève son automation, le réglage reste |
| `CLR` | un pad (LOOPER) | efface sa boucle et ses steps, après une question |

### Avec `FUNC`

`FUNC` touché seul montre les raccourcis `FUNC` de l'écran où l'on est (dans l'aide).

| Avec `FUNC` | Écran de la piste | `GLOBAL` | Morceaux (`F4`) |
|---|---|---|---|
| `▲` | copier la mesure | copier le bloc | copier le morceau |
| `▼` | coller la mesure | coller le bloc | coller (NOTES / REGLAGES / TOUT) |
| `▶` / `◀`, ou les 2 touches sous l'écran | doubler la mesure sur la suivante / précédente | doubler le bloc | doubler le morceau à côté |
| `CLR` / `OK` | annuler / refaire | annuler / refaire | |
| `A`-`D` | mettre le dernier réglage tourné sur ce bouton (tenu : le libérer) | pareil | |
| `REC` | enregistrer ce qui sort en WAV (`PLAY` lance, `STOP` finit) | pareil | |
| `VALUE` tourné | le **tempo** | pareil | pareil |
| `PLAY` tapé en rythme | **TAP TEMPO** : le tempo suit les taps (dès le 2e), sans lancer la musique | pareil | pareil |

### L'aide

`F3` allume ou éteint le **bandeau d'aide** : deux lignes en haut de l'écran, sur toutes les pages, qui disent ce que font les touches ici. Il suit ce qu'on tient : `STEP`, un pad (une seconde), `TRK`, `FUNC` ont chacun leurs gestes. Le haut de l'écran grandit alors un peu, et le bandeau prend la place du nom de la piste et de son volume, qui reviennent un instant quand on les change ; la lecture reste en petit à droite (dans `GLOBAL`, le tempo aussi). Il est allumé la première fois ; ensuite l'appli garde ton choix. Dans toute l'aide, un signe dit comment appuyer : **une flèche vers le bas** sur une touche = une fois, **deux flèches** = deux fois, **une flèche et une longue touche** = tenu (l'écran d'ouverture et la première ligne du manuel le rappellent). **Une petite courbe avec ses points** = les automations, partout où l'écran en parle : à côté d'un bouton qui bouge, dans `GLOBAL`, dans l'aide et les questions. Dans un menu `A`-`D`, il rappelle que `TRK` change de menu, que `OK` en sort et qu'une lettre tenue remet le réglage de ce bouton par défaut ; si un des réglages affichés a des automations, il montre plutôt comment les enlever (`CLR` + le bouton).

`F3` tenu ouvre le **manuel** de l'écran où l'on est, avec ses raccourcis `FUNC` et ceux de partout ; `▲ / ▼` le font défiler, `F3` encore le ferme. Dans le manuel, `VALUE` change la langue (français / anglais) ; tourner `A-D` ouvre le test des boutons (les crans reçus de la machine, le temps entre eux ; `▲ / ▼` revient au manuel). La charge du processeur n'est plus à l'écran, sauf une petite puce en haut à droite quand il arrive au bout (plus de 75 % pendant quelques secondes) : n'ajoute plus rien, ou enlève un effet, elle s'en va toute seule. Si la puce **clignote**, l'appareil raccourcit la fin de certaines notes pour que le son ne craque jamais ; et si le réglage tourné ne peut plus s'entendre à cause de ça, l'écran le dit (`FLOU: CPU PLEIN`, pareil pour `RELACHE` et `ECHO MIDI`). La charge est notée dans le journal de la carte (`DEBUG.TXT`), écrit à chaque arrêt.

---

## 9. Touche par touche

![Qui fait quoi : la rangée du haut choisit la piste, celle du bas joue, les STEP posent les notes, et les touches principales](img/commandes.svg)

| Touche | Appui court | Tenue | Avec `FUNC` |
|---|---|---|---|
| `FUNC` | les raccourcis `FUNC` de l'écran | + une touche : son raccourci | |
| `REC` | enregistrer les pads et les boutons ; `F4` : exporter le morceau | un son au micro ; page `SONG`, à l'arrêt : exporter la song | enregistrer ce qui sort (`PLAY` lance, `STOP` finit) |
| `F3` | le bandeau d'aide, allumé ou éteint | le manuel de l'écran | |
| `F4` | les morceaux ; onglet `SONG` : les enchaîner ; onglet `PRISES` : enregistrements et exports | musique arrêtée : le [mode simple](#le-mode-simple-pour-apprendre) | |
| `PLAY` | lancer ; en lecture : tout ce qui est coupé revient (`FUNC + CLR` : comme avant) | | tapé en rythme : le tempo |
| `STOP` | arrêter, et écrire sur la carte | | |
| `F7` | `GLOBAL` : tout le morceau ; si une piste est choisie, les boutons reviennent à `GLOBAL`, l'écran reste | toutes les automations | |
| `F8` | le son de la piste ; batterie : onglet `SON`, `IMPORTER UN KIT` ; onglet `ETIRER` : étirer, transposer | les sons enregistrés du morceau | |
| Les 2 touches sous l'écran | la mesure ; `GLOBAL` : le bloc ; `F4` et `F8` : l'onglet au-dessus | | doubler la mesure, le bloc, le morceau ou la place avant / après (`F8`, `PRISES` : l'onglet) |
| `▲ / ▼` | la ligne (un son, une note ; `GLOBAL` : une piste ou le morceau) ; listes : choisir | la note monte ou descend, avec un pad ou un `STEP` tenu | copier / coller |
| `◀ / ▶` | la note d'avant / d'après ; `GLOBAL` : la boucle des automations de la ligne ; listes : la famille | | doubler avant / après |
| `OK` | un menu ouvert : en sortir ; ajouter ou enlever une mesure ; `GLOBAL` : le bloc allumé ou coupé ; listes : choisir ; question : oui | | refaire |
| `CLR` | effacer ce qui est choisi | tout l'écran ; + un bouton, un `STEP`, un pad : lui seul | annuler |
| `VALUE` | tourné : le volume de la piste (ligne `GLOBAL` : l'amplitude des automations ; `F4` : le dessin du morceau) ; appuyé : le mix (`F4` : le nom du morceau) | | tourné : le tempo |
| `A` `B` `C` `D` | tournés : 4 réglages ; appuyés : ouvrir ce groupe | ce réglage par défaut | y mettre le dernier réglage tourné ; tenu : celui de départ |
| `STEP 1-16` | poser ou enlever la note ; `F4` : ouvrir un morceau ; `SONG` : choisir une place | régler cette note seule | |
| `OCTAVE − / +` | l'octave des pads et la page, sur `GLOBAL` et dans une song qui joue aussi ; batterie : pas 17 à 64 | | |
| `TRK 1-7` (rangée du haut) | choisir la piste ; encore : ses menus, l'un après l'autre (`OK` en sort) ; `GLOBAL`, song qui joue : muette ou non ; tenu + un bouton ou un pad : la choisir | solo en le lâchant, partout, si rien d'autre n'a servi (tenu encore : les mutes d'avant) | |
| Les 8 pads (rangée du bas) | jouer | + une autre touche : [les gestes à deux](#tenir-une-touche-et-en-toucher-une-autre) | |

---

## Lofi-12 XT et CyDrums : volontaires bienvenus

**Et sur les autres machines Sonicware ?** EasyDAW est fait et essayé sur la SmplTrek. La **Lofi-12 XT** et la **CyDrums** ont la même carte électronique, le même écran et les mêmes touches aux mêmes places : ça devrait marcher. À notre connaissance, **personne ne l'a encore essayé** sur une vraie. On a seulement vérifié dans l'émulateur que la même appli y démarre, joue et s'arrête en se croyant sur chacune des deux.

### Les touches

Seuls les noms imprimés changent. Dans ce manuel, les touches ont les noms de la SmplTrek ; voici où elles sont :

<img src="img/autres-machines.png" width="700" alt="Les touches de la Lofi-12 XT et de la CyDrums, et ce qu'elles font dans EasyDAW">

| Imprimé sur la touche | Dans EasyDAW |
|---|---|
| `func` | `FUNC` |
| `PTN` | `REC` : enregistrer |
| `COPY` | `F3` : l'aide |
| `PAD` | `F4` : les morceaux |
| **`● REC`** | **`PLAY`** |
| **`▶`** | **`STOP`** |
| `MIX` | `F7` : `GLOBAL` |
| `MUTE` | `F8` : le son de la piste |
| Les 7 pads du haut | `TRK 1` à `TRK 7` : les pistes |
| Les 8 pads du bas (`TRK 1` à `TRK 8`) | les 8 pads qui jouent |

Le piège est en jaune sur l'image : `● REC` lance la musique, et `▶` l'arrête.

### Avant d'essayer

- Il faut **Enaga**, dans le fichier de ta machine : `Lofi-12 XT.bin` ou `CyDrums.bin`, sur [la page d'Enaga](https://github.com/seawaffle/enaga/releases). **Son auteur les donne comme non testés.** Le fichier `SmplTrek.bin` n'est pas pour ces machines.
- **Sache d'abord revenir en arrière.** Télécharge la mise à jour officielle de ta machine sur le site de Sonicware et garde-la sous la main. Pour la remettre : copie-la à la racine de la carte, allume en tenant `PAD`, puis choisis `SYSTEM UPDATE`. C'est la marche à suivre donnée par Enaga.
- Sauvegarde ta carte SD, et branche l'USB ou mets des piles neuves pendant l'installation.
- L'essai se fait sous ta responsabilité. Si tu n'es pas à l'aise avec ces étapes, attends qu'un autre l'ait fait.

### Raconte-nous

Que ça marche ou non, **[écris un message ici](https://github.com/komak1983/easydaw/issues)** (il faut un compte GitHub, gratuit), en français ou en anglais. Ce qui nous aide :

- ta machine, et la version d'Enaga et d'EasyDAW ;
- si l'appli démarre, si l'écran, les pads, les boutons et le son répondent bien ;
- quelles touches te gênent, et où tu mettrais `PLAY`, `STOP` et `REC`.

On adaptera les touches à ces machines d'après vos retours.
