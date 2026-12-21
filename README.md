# EasyDAW

> **Développeurs d'apps SmplTrek / Enaga, lisez ceci d'abord :** [docs/DEVELOPERS.md](docs/DEVELOPERS.md). Sur cette machine, c'est le cache du processeur (256 Ko pour le code et les données) qui limite, pas le calcul. Ce qu'on a appris en supprimant les clics d'EasyDAW, avec la méthode de mesure dans l'émulateur. Et une astuce qui a divisé par deux le processeur : compiler les boucles audio avec le compilateur gratuit de TI (cl6x), que GitHub télécharge tout seul ([comment faire](docs/DEVELOPERS.md#loops-give-the-hot-ones-to-tis-compiler)).
>
> **SmplTrek / Enaga app developers, read this first:** [docs/DEVELOPERS.md](docs/DEVELOPERS.md). On this unit the processor's cache (256 KB for code and data) is the limit, not the arithmetic: what we learned removing EasyDAW's clicks, and how to measure it in the emulator. And the trick that halved the processor load: build your audio loops with TI's free compiler (cl6x), which GitHub Actions can download on its own ([how](docs/DEVELOPERS.md#loops-give-the-hot-ones-to-tis-compiler)).

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW : une groovebox dessinée, et le nom EASYDAW"></p>

Une groovebox **simple à démarrer, profonde à explorer**, pour **Sonicware SmplTrek** avec le firmware [Enaga](https://github.com/seawaffle/enaga) (v1.0.0 ou plus récente).

- **Simple à démarrer** : des pads, des pas, **PLAY**. Un rythme tourne en quelques secondes, sans menu à fouiller.
- **Profonde à explorer** : chaque son est de la synthèse en direct, et chaque réglage s'enregistre pas à pas. De quoi composer de vrais morceaux.

**En bref**

- **7 pistes** : une batterie (6 kits), trois pistes d'instruments (chacune peut être une basse, un piano ou une nappe), et trois pistes de voix enregistrées au micro (**SPLIT**, **KEY**, **LOOPER**).
- **Séquenceur** : 16 pas par mesure, 1 à 4 mesures, 4 blocs par morceau. Chaque ligne peut avoir son propre nombre de pas (polyrythmies) et être étirée (ternaire). Chaque note garde sa hauteur, sa durée, sa force, son roulement et un léger décalage.
- **Sons** : batterie analogique façon années 80 (avec toms, claves, triangle, bol...), 6 basses, 7 pianos (dont **GUITARE**, kalimba, marimba), 8 nappes et vents, et 6 sons 8 bits.
- **Effets** : sur chaque piste un filtre analogique, réverbe, délai, compresseur, pompe, hache, distorsion, cassette ; sur tout le morceau un peigne accordé, un écho dub, un filtre de DJ, un compresseur.
- **MIDI** : chaque piste a son canal de sortie et d'entrée (prise MIDI et USB). Un clavier joue et enregistre la piste, et les notes (séquence, pads, arpège, écho) partent vers d'autres machines.
- **Morceaux** : 64 sur la carte SD, annuler / refaire (12 fois), export en WAV.
- **Léger** : les calculs du son passent par le compilateur de Texas Instruments (le fabricant du processeur) : 4 pistes chargées tournent autour de 10 à 15 % du processeur.

| La batterie : forces, roulements, une ligne en triolets, une en 5 pas | Un instrument : le piano | GLOBAL (`F7`) : tout le morceau, les blocs |
|---|---|---|
| ![La grille de la batterie en train de jouer : la force en clair ou foncé, des roulements découpés en coups](docs/img/ecran-batterie.png) | ![Le piano : chaque note longue tire un trait jusqu'à sa fin](docs/img/ecran-piano.png) | ![GLOBAL : les 7 pistes, leurs pas plus ou moins forts, un vumètre par piste, la mesure qui joue, les 4 blocs en bas](docs/img/ecran-home.png) |
| **Choisir un son : 27 instruments** | **SYNTHESE : régler l'instrument** | **PISTE : les effets de la piste** |
| ![F8 sur une piste d'instrument : basses, pianos, CLAVINET, CLOCHES, MARIMBA, KALIMBA, GUITARE...](docs/img/ecran-instruments.png) | ![SYNTHESE A : BRILLANT, DETUNE, SUB, TON sur les boutons A-D](docs/img/ecran-synthese.png) | ![PISTE C : COMPRESSE, POMPE, HACHE, AUTOPAN sur les boutons A-D](docs/img/ecran-piste.png) |
| **`STEP` tenu : chaque note à part** | **MIDI : entrée et sortie par piste** | **Les morceaux (`F4`)** |
| ![STEP tenu, page NOTE : HAUTEUR, DECALAGE, GAMME, TONALITE de la note](docs/img/ecran-edition.png) | ![MIDI D : CANAL OUT et CANAL IN de la piste](docs/img/ecran-midi.png) | ![Les 64 morceaux en 4 banques de 16 : ouvrir, copier, coller, effacer](docs/img/ecran-morceaux.png) |

![Qui fait quoi : la rangée du haut choisit la piste, celle du bas joue, et les touches principales](docs/img/commandes.svg)

---

## Installer

1. Sur la page [Releases](https://github.com/komak1983/easydaw/releases), télécharger **easydaw-carte-sd.zip** (dans « Assets »), puis le dézipper.
2. Copier le dossier `ENAGA` à la racine de la carte SD de la SmplTrek (s'il existe déjà, accepter de fusionner).
3. Sur la machine (avec Enaga 1.0 ou plus récent), choisir **EASYDAW** dans le menu.
4. Au tout premier démarrage, choisir la langue : `◀` **FRANCAIS** ou `▶` **ENGLISH**. C'est gardé sur la carte ; pour changer plus tard, tourner `VALUE` dans l'aide (`F3`).
   L'anglais est traduit par **Robert Taylor** ([son fork](https://github.com/robthecunninglinguist-web/easydaw-en)). Merci à lui !

(Le fichier `EASYDAW.ENA` seul sert à la page Apps d'Enaga ; à la main, il doit s'appeler `APP.ENA` dans `ENAGA/APPS/EASYDAW/`.)

---

## Démarrage rapide

1. **Choisir une piste** : les 7 pads du haut (`TRK 1` à `TRK 7`). TRK 1 = batterie, TRK 2 à 4 = instruments, TRK 5 à 7 = voix.
2. **Jouer** : les 8 pads du bas jouent les sons (batterie) ou les notes (instruments, toujours dans la gamme : pas de fausse note).
3. **Poser des notes** : `▲ / ▼` choisit la ligne (un son, ou une note), puis `STEP 1-16` pose ou enlève la note sur ce pas. Toucher un pad choisit aussi sa ligne. Un pad tenu + `▲ / ▼` monte ou descend toutes ses notes d'un demi-ton (batterie : ce son).
4. **Écouter** : `PLAY` lance, `STOP` arrête.
5. **Changer de son** : `F8` (le crayon) ouvre la liste des sons de la piste.
6. **Régler** : toucher encore le `TRK` de la piste ouvre ses menus, puis `A`, `B`, `C` ou `D` (appuyés) montrent 4 réglages sur les 4 boutons.
7. **Enregistrer ce qu'on joue** : `REC` puis `PLAY` ; les pads joués et les boutons tournés sont gardés dans le morceau.
8. **Perdu ?** `F3` montre l'aide de l'écran où l'on est, avec ses raccourcis `FUNC` et ceux de partout ; `▲ / ▼` la font défiler, `F3` encore la ferme. `FUNC` touché seul montre les raccourcis de cet écran. Dans l'aide, `VALUE` change la langue (français / anglais).

---

## Les 7 pistes

| Piste | Couleur | Ce qu'elle joue |
|---|---|---|
| **TRK 1 BATTERIE** | Rouge | 8 sons de batterie, 6 kits ; chaque pad peut prendre un autre son de n'importe quel kit, ou un son enregistré au micro |
| **TRK 2** | Orange | Au départ une basse |
| **TRK 3** | Jaune | Au départ un piano |
| **TRK 4** | Vert | Au départ une nappe |
| **TRK 5 SPLIT** | Bleu ciel | Une voix (6 s) coupée toute seule en 8 morceaux, un par pad |
| **TRK 6 KEY** | Bleu | Une voix (6 s) jouée comme un clavier, en grains |
| **TRK 7 LOOPER** | Violet | 7 boucles (16 s) + le pad 8 = **CHANSON** (un long enregistrement, jusqu'à 3 min, joué en entier) |

**Les pistes 2, 3 et 4 sont interchangeables** : chacune peut prendre n'importe quel son de la liste. Changer d'instrument garde les notes et les effets de la piste ; les réglages de l'instrument (menu `SYNTHESE`) repartent comme il est fait.

- **Basses** (une note à la fois) : `BASSE`, `ACIDE`, `DOUCE`, `PINCEE`, `CONTREBAS` (`CLAQUE` au-delà de 60 % = archet), `TUBA`.
- **Pianos** (8 notes à la fois) : `PIANO`, `RHODES`, `CLAVINET`, `CLOCHES`, `MARIMBA`, `KALIMBA`, `GUITARE`.
- **Nappes** (6 notes à la fois) : `NAPPE`, `CORDES`, `ORGUE`, `CHOEUR`, `FLUTE`, `CLARINET`, `HAUTBOIS`, `SAXO`.
- **8 bits**, en fin de liste : `8B CARRE`, `8B ONDE`, `8B ESCALIER` (basses), `8B PIANO`, `8B CLOCHE` (pianos), `8B NAPPE`.

Les pistes ont les couleurs de l'arc-en-ciel ; une piste muette est blanche. En haut de l'écran, à côté du tempo, une icône rappelle la piste choisie.

---

## Jouer et poser des notes

- **Les 8 pads du bas** jouent la piste choisie, sensibles à la force. Un pad s'allume fort au début de la note et reste allumé tant qu'elle sonne. Les touches noires `OCTAVE − / +` changent l'octave des pads (sur la batterie : voir les pas 17 à 64 d'une ligne étirée).
- **`▲ / ▼`** choisissent la ligne sans jouer. **`STEP 1-16`** posent ou enlèvent la note de la ligne sur ce pas.
- **Les 2 touches sous l'écran** changent de mesure. Sur la page vide après la dernière mesure, **`OK`** ajoute une mesure ; sur la dernière, `OK` l'enlève.
- **Copier / coller / doubler** : `FUNC + ▲` copie la mesure affichée, `FUNC + ▼` la colle sur une autre mesure de la piste. `FUNC + ▶` double la mesure affichée sur la suivante (la piste s'allonge si besoin) et l'affiche : rappuyer continue ; `FUNC + ◀` la double sur la précédente.
- **Arrêter une seule note** : pad tenu + `STOP` la met en pause ; pad tenu + `PLAY` la relance ; `PLAY` seul relance tout.
- **ARP** en bas de l'écran : l'arpège de la piste est allumé, une note tenue se répète.

### `STEP` tenu : l'édition des pas

![STEP tenu, page LIGNE : PAS, ETIRE, DECALE, MIROIR](docs/img/ecran-edition-ligne.png)

Tenir un `STEP` : la séquence reste à l'écran, le pas tenu est encadré et le titre dit `EDITION`. Tout de suite :

- **`▲ / ▼` = `FORCE`** de la note (par 10 ; tenu, ça défile) ; **`◀ / ▶` = `DUREE`** (un pas par appui). On voit la note s'éclaircir ou s'allonger.
- **`OCTAVE ▶` = l'octave au-dessus en plus**, **`OCTAVE ◀` = celle du dessous** (piano, nappe ; encore = l'enlève) : la note sonne doublée, un trait au-dessus ou en dessous du pas le montre. En enregistrant, rejouer le même pad dans une autre octave sur le même pas fait pareil.
- **Appuyer sur une lettre** ouvre sa page (son nom s'affiche dans le titre), puis les boutons A-D la règlent :

| Page | A | B | C | D |
|---|---|---|---|---|
| **A NOTE** | `HAUTEUR` | `DECAL` (la note part jusqu'à un demi-pas avant ou après) | `GAM` : la `GAMME` de `GLOBAL` (raccourci, tout le morceau) ; voix : `DEBUT` (où elle lit dans son son) | `TON` : la `TONALITE` de `GLOBAL` ; voix : `FIN` |
| **B REPETE** (pas sur les voix) | `ROULE` (nombre de coups) | `DUREE` (sur combien de pas) | `PENTE` (les coups baissent ou montent) | |
| **C LIGNE** (la ligne, dans la mesure) | `PAS` (une ligne plus courte tourne en boucle : polyrythmie) | `ETIRE` (la ligne calée sur la mesure, jusqu'à 32 pas, 64 sur la batterie ; 12 = ternaire) | `DECALE` (un pas par cran ; ce qui sort revient de l'autre côté) | `MIROIR` (le dernier pas devient le premier) |
| **D MESURE** (toutes les lignes) | `TRANSPOSE` (d'une note de la gamme ; batterie et voix : les sons changent de ligne) | `HAUT/BAS` (la note la plus haute devient la plus basse) | `DECALE` (comme sur LIGNE) | `MIROIR` (dans le temps, comme sur LIGNE) |

Lâcher le `STEP` : fini. `CLR` pendant qu'on le tient efface les réglages du pas. Dans un accord, seule la note de la ligne choisie change. `VALUE` tourné règle aussi la `FORCE`.

---

## Les réglages : A, B, C, D et les 3 menus

Toucher le `TRK` de la piste où l'on est ouvre ses menus, puis passe de l'un à l'autre : **PISTE** (le son de la piste, après l'instrument) → **SYNTHESE** (l'instrument lui-même) → **MIDI** (les notes, avant tout son). **Tenir** un `TRK` referme les menus et montre la séquence de cette piste. Changer de piste garde le menu et le groupe ouverts.

- **Appuyer** sur A, B, C ou D ouvre ce groupe de 4 réglages (le titre dit lequel, par exemple `PISTE C: DYNAMIQUE`) ; rappuyer le referme. Le même réglage est à la même place sur toutes les pistes.
- **Tenir** A, B, C ou D remet ce groupe comme au début.
- **Hors menu**, les 4 boutons sont **libres** : tourner un réglage dans un menu, puis `FUNC + A` (ou B, C, D) le met sur ce bouton, pour cette piste. Un cadre dit ce qui a été mis sur quel bouton. `FUNC + ce bouton tenu` le libère. Sur la batterie, un réglage pris sur un seul son reste à ce son.
- **VALUE** = le mix de la piste : tourné, son volume ; appuyé, `VOLUME`, `PAN`, `GRAVE`, `AIGU` sur A-D. Le volume général est le bouton VOLUME de la machine.
- **Batterie** : par défaut les réglages valent pour tout le kit ; **pad tenu** + bouton tourné = ce son seulement.
- Les réglages à quelques choix (TYPE, HACHE, ARPEGE...) avancent d'un choix par cran.

### PISTE (la même sur les 7 pistes)

| Groupe | A | B | C | D |
|---|---|---|---|---|
| **A FILTRE** | FILTRE (instruments : FREQUENCE) | ENVELOPPE | TYPE | RESO |
| **B ESPACE** | > REVERB (voix : FLOU) | > DELAI | FLANGER | LARGEUR |
| **C DYNAMIQUE** | COMPRESSE | POMPE (batterie : PUNCH) | HACHE | AUTOPAN |
| **D SALE** | DISTO | ECRASE | LOFI | CRUNCH |

- **FILTRE** : un vrai filtre analogique. `ENVELOPPE` au centre = rien ; à droite chaque note ouvre le filtre puis il se referme, à gauche l'inverse. `TYPE` = LP24 (coupe les aigus), BP12 (garde le milieu), HP24 (coupe les graves). `RESO` = le pic qui chante (au-dessus de 100 il chante tout seul).
- **ESPACE** : `> REVERB` et `> DELAI` envoient le son vers la réverbe et le délai du morceau (réglés dans `GLOBAL`, groupe B). `FLOU` est l'effet propre des voix. Batterie sans pad tenu : ces deux-là règlent tout le kit par-dessus chaque son (affiché `+3`, `-5`).
- **DYNAMIQUE** : `POMPE` = la piste baisse à chaque grosse caisse puis remonte. `PUNCH` (batterie) : à droite les attaques claquent, à gauche elles s'adoucissent (balais). `HACHE` = le son repart en rythme (blanche, noire, croche, double, 1/32). `AUTOPAN` = le son va et vient de gauche à droite.
- **SALE** : `LOFI` = jusqu'au milieu une cassette, au-delà une petite radio. `CRUNCH` = moins d'échantillons, un son usé.

### SYNTHESE (l'instrument)

| Groupe | Batterie (le son choisi) | Basse | Piano | Nappe | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|---|
| **A TIMBRE** | TIMBRE SON, DOSE BRUIT, VARIATION, FILTRE | BRILLANT, DETUNE, SUB, SYNC | BRILLANT, DETUNE, SUB, TON | BRILLANT, DETUNE, SUB, PARTIELS | ROBOT, VOIX ROBOT, DEBUT, FIN | UNISSON, ECART, DEBUT, FIN | ROBOT, VOIX ROBOT, DEBUT, FIN |
| **B MOUVEMENT** | FLANGER, TEMPS FLANG | VIBRATO, OCTAVE, WAH, BALAYE | VIBRATO, OCTAVE, TREMOLO, VIT TREMOLO | VIBRATO, OCTAVE, VAGUE, VIT VAGUE | BEGAIE | GRAIN SON, TAILLE GRAIN, NUAGE SON, HAUT NUAGE | BEGAIE, RALENTI, ENVEL BEGAIE |
| **C ENVELOPPE** | ATTAQUE CLIC, CHUTE HAUTEUR, ENVELOPPE | ATTAQUE, RELACHE, CLAQUE, GLISSE | ATTAQUE, RELACHE, DECLIN, DURETE | ATTAQUE, RELACHE, RETARD VIB, DURETE | ATTAQUE, RELACHE, TREMOLO, VIT TREMOLO | ATTAQUE, RELACHE, TREMOLO, VIT TREMOLO | ATTAQUE, RELACHE, TREMOLO, VIT TREMOLO |
| **D ONDE** | DISTO SON, CRUNCH SON, ABIME | FORME, DISTO OSC, LARGEUR ONDE, RESONANCE | MARTEAU, CORPS, AMORTI, INHARMONIE | SOUFFLE, VOYELLE, EVOLUTION, RESONANCE | | | |

- `SUB` ajoute la même note une octave plus bas ; `OCTAVE` ajoute l'octave du dessus, avec du grain. `RETARD VIB` : le vibrato n'arrive que sur les notes tenues.
- Piano : `MARTEAU` = la frappe (sur la `GUITARE` : le doigt, puis un médiator, puis un **archet** qui fait tenir la corde) ; `CORPS` = une caisse en bois qui résonne ; `AMORTI` = les aigus s'éteignent plus vite.
- Voix : `TREMOLO` = le volume qui ondule ; `VIT TREMOLO` tout à gauche = une lente dérive au hasard, puis un vrai trémolo, jusqu'à un grésillement (40 fois par seconde). KEY : `UNISSON` = la même voix doublée, un peu décalée et désaccordée (un chœur, une nappe) ; `ECART` = de combien. `VOIX ROBOT` : la hauteur du robot.
- Nappe : `SOUFFLE` = de l'air dans le son ; `VOYELLE` = le son « parle » (a, o, ou) ; `EVOLUTION` = le son change lentement tout seul.

### MIDI (les notes)

| Groupe | Batterie | KEY, LOOPER | Basse | Piano, Nappe | SPLIT |
|---|---|---|---|---|---|
| **A NOTES** | HAUTEURS, DUREES, FORCES | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH |
| **B ARPEGE** | | | | ARPEGE, OCTAVE ARP, VIT ARP | HASARD (quel morceau joue un pad) |
| **C ECHO MIDI** | | | ECHO REPET, ECHO TEMPS, ECHO BAISSE | ECHO REPET, ECHO TEMPS, ECHO BAISSE | |
| **D CANAUX** | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN |

- `HAUTEURS`, `DUREES`, `FORCES` agissent sur toutes les notes sans les effacer : `HAUTEURS` transpose, `DUREES` multiplie les durées (0 = telles quelles, -8 = moitié, +8 = double), `FORCES` règle le niveau. Ces trois-là ne s'enregistrent pas. Pour une seule note : tenir son `STEP`.
- `PITCH` : comme la molette d'un clavier, les notes qui jouent montent ou descendent (jusqu'à 2 demi-tons) ; lâché, il revient à 0 tout seul. Avec `REC`, le geste s'enregistre. Le piano acoustique, le marimba, la kalimba et les cloches ne se plient pas (comme les vrais).
- `CANAL OUT` (OFF, 1-16) : chaque note de la piste (séquence, pads, arpège, écho) part aussi en MIDI, par la prise MIDI et l'USB. `CANAL IN` (OFF, 1-16) : un clavier MIDI sur ce canal joue la piste comme ses pads, et s'enregistre avec `REC`. Batterie, SPLIT et LOOPER : les notes 36 à 43 (DO 1 à SOL 1) = les 8 pads ; les autres pistes jouent la note exacte reçue.
- `ARPEGE` : OFF, HAUT, BAS, HAUT-BAS, BAS-HAUT ou HASARD. `OCTAVE ARP` : 1 à 3 octaves. `VIT ARP` à 0 = l'accord d'un coup ; plus haut, plus rapide.
- `ECHO REPET` et `ECHO TEMPS` rejouent les notes elles-mêmes : combien de fois, tous les combien de pas ; `ECHO BAISSE` : chaque répétition plus douce.

---

## GLOBAL (`F7`) : tout le morceau

![GLOBAL, groupe A : GAMME, NOTE, PEIGNE, NOTE PEIGNE](docs/img/ecran-global-couleur.png)

`F7` montre les 7 pistes et leurs pas (plus clair = joué plus fort), à gauche le niveau de chaque piste, à droite sa mesure qui joue et un point si elle a des automations ; `F7` encore revient à la piste.

- **Couper une piste** : sur `GLOBAL`, toucher un `TRK` la rend muette (ou la remet) ; tenir un `TRK` = **SOLO**, on n'entend plus qu'elle (la tenir encore, ou toucher un `TRK`, arrête le solo). Mute et solo se jouent en direct, ils ne s'enregistrent pas ; les pads jouent toujours. **De n'importe quel écran** : tenir un `TRK` + `STOP` coupe cette piste, `TRK` + `PLAY` la remet (on reste où l'on est). `PLAY` seul pendant la lecture remet tout : les pistes coupées et les notes en pause (le solo reste, il sert à éditer).
- **Les 4 blocs** : les 2 touches sous l'écran choisissent un bloc, `OK` l'allume ou le coupe, `FUNC + ▲ / ▼` copie / colle un bloc, `FUNC + ▶ / ◀` le double sur le suivant / le précédent. En bas de l'écran de la piste, une ligne montre les 4 blocs : allumé = celui qui joue, gris = actif, pointillé = coupé ; un bloc demandé pendant la lecture clignote jusqu'à ce qu'il démarre.
- **Les réglages du morceau** : A-D appuyés ouvrent ses 4 groupes. Hors groupe, les boutons A-D sont libres comme sur les pistes ; VALUE ne fait rien (le volume général = bouton VOLUME de la machine).

| Groupe | A | B | C | D |
|---|---|---|---|---|
| **A COULEUR** | GAMME | NOTE | PEIGNE | NOTE PEIGNE |
| **B ESPACE** | DUB | TPS DELAI | REV TAILLE | REV TON |
| **C NOTE** | HAUTEUR | DUREE | TEMPO | SWING |
| **D SALE** | FILTRE | TRITURE | COMPRESS | SATURATION |

- `GAMME` et `NOTE` : les notes que jouent les pads. `PEIGNE` fait chanter tout le morceau sur une note (`NOTE PEIGNE`, une des notes de la gamme).
- `DUB` : un écho de cassette sur tout le morceau. `TPS DELAI` : le temps du délai des pistes (1 à 12 pas). `REV TAILLE`, `REV TON` : la réverbe des pistes.
- `FILTRE` : un filtre de DJ (à gauche les aigus partent, à droite les graves). `COMPRESS` rapproche le fort et le doux ; `SATURATION` pousse encore, sans jamais dépasser.

---

## Enregistrer

- **Les mouvements** : `REC` (allumé) puis `PLAY` : les pads joués et les boutons tournés s'enregistrent sur les pas (une petite icône près d'un réglage qui bouge tout seul). Sans `REC`, tourner un bouton qui bouge efface ses mouvements (`AUTO EFFACEE`). Tous les réglages s'enregistrent, sauf le mute / solo, les canaux MIDI et `HAUTEURS`, `DUREES`, `FORCES` du menu MIDI.
- **Le micro** : le micro intégré ne marche qu'avec un casque branché ; sinon, un micro sur l'entrée INPUT R.
  - **Batterie** : `REC` tenu, puis toucher le pad qui prendra le son (2,5 s). Sur cet écran, `CLR` = remettre le son d'origine du pad.
  - **SPLIT, KEY** : pad tenu + `REC` (ou `REC` tenu) enregistre la voix (6 s).
  - **LOOPER** : pad tenu + `REC` enregistre sa boucle. `REC` allumé, toucher un pad vide l'enregistre à la mesure suivante. `CLR` + pad vide sa boucle. Pad 8 = **CHANSON** : pad 8 + `REC`, et `REC` encore pour finir.
- **La sortie en WAV** : `FUNC + REC`, puis `PLAY` lance l'enregistrement, `STOP` le finit. Les fichiers se retrouvent dans `F4`, page 2.

---

## Effacer, annuler

- **`CLR` une fois** : la ligne choisie (dans la mesure affichée). **Deux fois** : les automations de la piste (les notes gardent leur hauteur, durée et force). **Tenu** : toutes les notes de la mesure affichée, après une question (`OK` = oui, autre touche = non).
- **Un groupe A-D ouvert** : `CLR` une fois = les automations de ces 4 réglages ; tenu = ces 4 réglages comme au début.
- **Sur `GLOBAL`** : une fois = les automations des 4 boutons, deux fois = toutes celles du morceau, tenu = les réglages du morceau à zéro (les notes restent).
- **Pad tenu + `CLR`** : toutes les notes de ce son.
- **`FUNC + CLR`** annule, **`FUNC + OK`** refait (12 fois).
- Dans les listes (morceaux, sons, enregistrements), **`CLR` tenu** supprime, avec la même question.

---

## Morceaux (`F4`) et sons (`F8`)

- **`F4` : les morceaux** (en bas, la barre des 2 pages : morceaux / enregistrements, les touches sous l'écran) : 64 places (4 banques de 16, comme les `STEP`). `STEP` ou `OK` ouvre un morceau (celui en cours est gardé), les flèches parcourent les banques, `FUNC + ▲` copie le morceau choisi, `FUNC + ▼` le colle à la place choisie en demandant quoi : `◀` les **NOTES**, `▶` les **REGLAGES** (sons, effets, mix), `OK` **TOUT** (une place déjà prise demande d'appuyer encore). `FUNC + ◀ / ▶` double le morceau sur la place d'à côté. `REC` exporte le morceau en WAV : il repart du début, `STOP` finit (dans le dossier `EXPORT` de la carte).
- **`F4`, puis une touche sous l'écran : les enregistrements** (WAV) : `▲ / ▼` choisir, `OK` écouter, le bouton A = à partir de quelle seconde, VALUE appuyé = renommer, un `TRK 5-7` = le charger sur cette piste (LOOPER : puis toucher un pad).
- **`F8` : le son de la piste** :
  - **Batterie** : `▲ / ▼` change tout le kit. Toucher un pad : la liste de tous les sons de ce pad dans tous les kits, `◀ / ▶` d'une famille à l'autre ; le son change tout de suite.
  - **TRK 2-4** : la liste de toutes les basses, pianos, nappes et sons 8 bits ; `▲ / ▼` un par un, `◀ / ▶` d'une famille à l'autre, `OK` choisit. Les boutons A-D y règlent la `SYNTHESE`.
  - **Voix** : toucher un pad montre son son : A `VOLUME`, B `DEBUT`, C `FIN`, D `HAUTEUR` ; SPLIT : `◀ / ▶` choisit une coupe.
- **`F8` tenu : les sons enregistrés** du morceau : `▲ / ▼` choisir, `OK` écouter, `CLR` tenu supprimer.
- **`F3` tenu** : la charge du processeur, piste par piste (`CLR` remet les pics à zéro).

---

## Carte détaillée des touches

Chaque touche, en appui court, long et avec FUNC. Les boutons A-D écran par écran sont sur [la carte des encodeurs](docs/carte-encodeurs.html).

![Chaque touche : appui court, appui long, avec FUNC](docs/img/commandes-detail.png)

## Merci

- **Robert Taylor** : la traduction anglaise d'EasyDAW ([son fork easydaw-en](https://github.com/robthecunninglinguist-web/easydaw-en)). / *English translation by Robert Taylor.*
