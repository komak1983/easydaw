# EasyDAW

> **Développeurs d'apps SmplTrek / Enaga, lisez ceci d'abord :** [docs/DEVELOPERS.md](docs/DEVELOPERS.md). Sur cette machine, c'est le cache du processeur (256 Ko pour le code et les données) qui limite, pas le calcul. Ce qu'on a appris en supprimant les clics d'EasyDAW, avec la méthode de mesure dans l'émulateur. Et une astuce qui a divisé par deux le processeur : compiler les boucles audio avec le compilateur gratuit de TI (cl6x), que GitHub télécharge tout seul ([comment faire](docs/DEVELOPERS.md#loops-give-the-hot-ones-to-tis-compiler)).
>
> **SmplTrek / Enaga app developers, read this first:** [docs/DEVELOPERS.md](docs/DEVELOPERS.md). On this unit the processor's cache (256 KB for code and data) is the limit, not the arithmetic: what we learned removing EasyDAW's clicks, and how to measure it in the emulator. And the trick that halved the processor load: build your audio loops with TI's free compiler (cl6x), which GitHub Actions can download on its own ([how](docs/DEVELOPERS.md#loops-give-the-hot-ones-to-tis-compiler)).

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW : une groovebox dessinée, et le nom EASYDAW"></p>

Une groovebox **simple à démarrer, profonde à explorer**, pour **Sonicware SmplTrek** avec le firmware [Enaga](https://github.com/seawaffle/enaga) (v1.0.0 ou plus récente).

- **Simple à démarrer** : des pads, des pas, **PLAY**. Un rythme tourne en quelques secondes, sans menu à fouiller.
- **Profonde à explorer** : chaque son est de la synthèse en direct (batterie analogique, basses, pianos, nappes, voix enregistrées au micro), et chaque réglage se module à fond et s'enregistre pas à pas. De quoi composer de vrais morceaux.

- **7 pistes** : batterie (6 kits), trois pistes d'instruments interchangeables avec presets réglables (basses, pianos, nappes), plus 3 pistes micro (**SPLIT**, **KEY**, **LOOPER**).
- **Séquenceur** : jusqu'à 4 bloc de 1 à 4 mesures, de 1 à 64 pas par mesure, automations pas à pas, 64 morceaux sur carte SD (4 banques de 16), annuler / refaire (12 coups). Export en temps réel en .wav (`FUNC + REC`, puis `PLAY` pour démarrer, `STOP` pour finir).
- **Sons** : batterie analogique façon années 80 avec résonateurs (toms, claves, triangle, bol...), basses, pianos (dont **GUITARE** en corde pincée, kalimba et marimba en résonateurs), nappes et vents, plus un groupe 8 BITS.
- **Léger** : depuis la 1.7.0, les calculs du son les plus lourds passent par le compilateur de Texas Instruments, le fabricant du processeur. Sur l'appareil, le même genre de morceau (4 pistes et beaucoup d'effets à fond) prend **deux fois moins de processeur** : les 4 premières pistes tournent entre 10 et 15 %.
- **Master & effets** : filtre, triture, dub, **pompe** (effet dance sur chaque temps), **peigne** accordé sur la note du morceau, **répète** (rejoue un bout du son à la blanche, la noire… jusqu'au glitch), gammes.

| Séquenceur : batterie | Séquenceur : piano | GLOBAL (F7) |
|---|---|---|
| ![La grille de la batterie en train de jouer : la force en clair ou foncé, les roulements en dents](docs/img/ecran-batterie.png) | ![Le piano : chaque note longue tire un trait jusqu'à sa fin](docs/img/ecran-piano.png) | ![GLOBAL : les 7 pistes et leurs pas, la tête de lecture](docs/img/ecran-home.png) |
| **Le menu PISTE, groupe C (le même sur toutes les pistes)** | **GLOBAL, groupe D : la pompe** | **Choix des sons, par famille** |
| ![Menu PISTE C : COMPRESSE, POMPE, HACHE, AUTOPAN sur les boutons A-D](docs/img/ecran-piste.png) | ![GLOBAL A : GAMME, NOTE, PEIGNE, NOTE PEIGNE](docs/img/ecran-global-couleur.png) | ![Un pad de batterie tenu : les caisses claires de tous les kits](docs/img/ecran-sons.png) |

![Qui fait quoi : la rangée du haut choisit la piste, celle du bas joue, et les touches principales](docs/img/commandes.svg)

---

## Installer

1. Sur la page [Releases](https://github.com/komak1983/easydaw/releases), télécharger **easydaw-carte-sd.zip** (dans « Assets »), puis le dézipper.
2. Copier le dossier `ENAGA` à la racine de la carte SD de la SmplTrek (s'il existe déjà, accepter de fusionner).
3. Sur la machine (avec Enaga 1.0 ou plus récent), choisir **EASYDAW** dans le menu.

(Le fichier `EASYDAW.ENA` seul sert à la page Apps d'Enaga ; à la main, il doit s'appeler `APP.ENA` dans `ENAGA/APPS/EASYDAW/`.)

---

## Démarrage rapide

1. **Choisir une piste** : les 7 pads du haut (`TRK 1` à `TRK 7`). TRK 1 = batterie, TRK 2 à 4 = instruments, TRK 5 à 7 = micro.
2. **Jouer** : les 8 pads du bas jouent les sons (batterie) ou les notes (instruments, toujours dans la gamme).
3. **Poser des notes** : `▲ / ▼` choisit la ligne (le son ou la note), puis `STEP 1-16` pose ou enlève la note sur ce pas.
4. **Écouter** : `PLAY` lance, `STOP` arrête.
5. **Changer de son** : `F8` (crayon) ouvre la liste des sons de la piste ; `▲ / ▼` pour choisir, `OK` pour garder. Un nouvel instrument arrive avec ses propres réglages (menu `SYNTHESE`) ; les notes et les effets de la piste restent. Toucher un `TRK` montre la séquence de cette piste ; le toucher encore ouvre ses menus et passe de l'un à l'autre : `PISTE`, `SYNTHESE`, `MIDI`. `TRK` tenu referme les menus et revient à la séquence.
6. **Enregistrer ce qu'on joue** : `REC` puis `PLAY` ; les pads et les boutons tournés sont gardés dans le morceau.
7. **Tout le morceau** : `F7` ouvre `GLOBAL` (les 7 pistes, couper une piste, effets du morceau). `F3` montre l'aide de l'écran où l'on est.

---

## Les 7 pistes
**Les pistes 2, 3 et 4 sont interchangeables** : chacune peut jouer n'importe quel son de basse, de piano ou de nappe. Au départ elles sont chargées en basse, piano et nappe ; pour changer, choisir la piste puis `F8` : la liste contient tous les sons des trois instruments.

| Piste | Couleur | Rôle | Particularités |
|---|---|---|---|
| **TRK 1 — BATTERIE** | Rouge | 8 sons, 6 kits (`F8`) | chaque pad peut prendre un son du micro (`REC` tenu, puis toucher le pad) |
| **TRK 2 — BASSES** | Orange | Synthé basse (au départ) | 6 sons (`BASSE`, `ACIDE`, `DOUCE`, `PINCEE`, `CONTREBAS`, `TUBA`) et 3 sons 8 bits en fin de liste (`8B CARRE`, `8B ONDE`, `8B ESCALIER`), glide possible ; `CONTREBAS` : `CLAQUE` au-delà de 60 % = archet |
| **TRK 3 — PIANOS** | Jaune | Percussif / accords (au départ) | 7 sons (`PIANO`, `RHODES`, `CLAVINET`, `CLOCHES`, `MARIMBA`, `KALIMBA`, `GUITARE`), 8 notes à la fois |
| **TRK 4 — NAPPES** | Vert | Sons tenus / accords (au départ) | 8 sons (`NAPPE`, `CORDES`, `ORGUE`, `CHOEUR`, `FLUTE`, `CLARINET`, `HAUTBOIS`, `SAXO`), 6 notes à la fois |
| **TRK 5 — VOICE SPLIT** | Bleu ciel | Voix découpée | Micro (pad tenu + `REC`, max 6 s), 8 coupes automatiques aux attaques |
| **TRK 6 — VOICE KEY** | Bleu | Voix au clavier | Micro (pad tenu + `REC`, max 6 s), 8 notes, granulaire (`GRAIN`, `NUAGE`) |
| **TRK 7 — VOICE LOOPER** | Violet | 7 boucles micro (16 s) + pad 8 = **CHANSON** (jusqu'à 3 min, jouée en entier) | Micro (pad tenu + `REC`) ; un enregistrement de F4 se charge aussi sur un pad ; états couleur : rouge (REC), jaune (joue), blanc (prêt), éteint (vide) |

En haut de l'écran, à côté du tempo, une icône rappelle la piste active.

---

## Règles transversales

- **Portée d'un réglage** : un bouton seul agit sur la piste ou le contexte actif. **Tenir un `STEP`** + tourner un bouton = régler ce pas seulement. Sur la batterie, **tenir un pad** + tourner = régler ce son seulement.
- **Automations** : actives en `REC` pendant la lecture (repère `auto` sur les paramètres animés). Sans `REC`, tourner un bouton efface ses mouvements (`AUTO EFFACEE`).
- **Effacement (`CLR`)** : 1 appui = la ligne active (sur `GLOBAL` : automations des 4 boutons) ; 2 appuis = les automations de la piste (du morceau) ; appui long = toutes les notes de la mesure affichée (toutes les lignes), après une question (`OK` = oui, autre touche = non). Les réglages se remettent groupe par groupe : `A`-`D` tenu. Dans les listes (morceaux, sons, enregistrements), appui long = supprimer, avec la même question. `FUNC + CLR` annule, `FUNC + OK` refait.
- **Mute / Solo** : dans `GLOBAL` (`F7`), toucher `TRK` mute/unmute, tenir `TRK` = SOLO : on n'entend plus que celle-là, même si elle était muette (la tenir encore, ou toucher un `TRK`, arrête le solo et on retrouve les mutes d'avant). Mute et solo se jouent en direct : ils ne s'enregistrent pas. Cela coupe le séquenceur de la piste : les pads jouent toujours. Une piste muette est blanche (les pistes ont les couleurs de l'arc-en-ciel). Un pointillé sous le nom indique qu'une autre piste est coupée ou en solo.
- **Couper une seule note** : pad tenu + `STOP` la met en pause ; pad tenu + `PLAY` la relance ; `PLAY` seul relance tout.

---

## Commandes essentielles

| Touche / geste | Action |
|---|---|
| **8 pads du bas** | Jouent les sons/notes de la piste choisie (sur la gamme choisie, pas de fausses notes). Un pad s'allume fort au début de la note et reste allumé tant qu'elle sonne. Un pad qui touche en deux fois (un effleurement puis le vrai coup, à moins de 30 ms) ne joue qu'une note : elle monte en 3 ms à la force la plus forte, sans clic. Un écho minuscule du même pad juste après un coup est ignoré « ARP » en bas de l'écran : l'arpège est allumé, une note tenue se répète |
| **▲ / ▼** | Choisissent la ligne (le son ou la note) sans jouer |
| **STEP 1–16** | Posent ou retirent le son/la note sur le pas |
| **STEP tenu : l'édition des pas** | La séquence reste à l'écran : le pas tenu est encadré, le titre dit `EDITION`, et en bas les 4 choix. Tout de suite : **▲ / ▼ = `FORCE`** de la note (par 10 ; tenu, ça défile) et **◀ / ▶ = `DUREE`** (un pas par appui) ; on voit la note s'éclaircir ou s'allonger. Puis **appuie sur une lettre** pour ouvrir sa page (une lettre blanche = un appui ouvre sa page ; le titre dit laquelle) : **A `NOTE`** : A `HAUTEUR`, B `DECAL` (la note part jusqu'à un demi-pas avant ou après son pas ; elle se déplace dans la grille), C `GAM` et D `TON` : la `GAMME` et la `TONALITE` de `GLOBAL` (tout le morceau, pads compris), un raccourci ; voix : C `DEBUT` et D `FIN` (où elle lit dans son son). **B `REPETE`** : A `ROULE` (nombre de coups), B `DUREE` (sur combien de pas, 1 à 16), C `PENTE` (les coups baissent ou montent) ; batterie, basse, piano, nappe. **C `LIGNE`** (la ligne choisie, dans la mesure affichée) : A `PAS` (combien de pas ; une ligne plus courte tourne en boucle : polyrythmie), B `ETIRE` (la ligne calée sur la mesure, jusqu'à 32 pas, 64 sur la batterie ; 12 = ternaire), C `DECALE` (un pas par cran, ce qui sort revient de l'autre côté), D `MIROIR` (le dernier pas devient le premier). **D `MESURE`** (toutes les lignes de la mesure affichée, avec leurs réglages) : A `DECALE`, B `TRANSPOSE` (toutes les notes montent ou descendent d'une note de la gamme ; celle du haut revient en bas une octave plus haut ; batterie et voix : les sons changent de ligne), C `MIROIR` (dans le temps), D `HAUT/BAS` (la note la plus haute devient la plus basse). Lâcher le STEP : fini. Dans un accord, seule la note de la ligne choisie (▲▼ avant de tenir le STEP, ou toucher son pad) change. `CLR` efface les réglages du pas |
| **HAUTEURS / DUREES / FORCES de piste** (menu `MIDI`, A) | Agissent sur toutes les notes sans les effacer : chaque note garde sa hauteur, sa durée et sa force (enregistrées avec elle). `HAUTEURS` transpose, `DUREES` multiplie les durées (0 = telles quelles, -8 = moitié, +8 = double), `FORCES` règle le niveau. Ces trois boutons ne s'enregistrent pas en automation |
| **◀ / ▶** | Seules : libres. STEP tenu : `DUREE` de la note (le nombre de pas et l'étirement d'une ligne sont dans la page `LIGNE`) |
| **FUNC + ▲ ▼ ◀ ▶** | Copier / coller / doubler : `FUNC + ▲` copie la mesure affichée, `FUNC + ▼` la colle sur une autre mesure de la piste. `FUNC + ▶` double la mesure affichée sur la suivante (la piste s'allonge si besoin), `FUNC + ◀` sur la précédente. Sur `GLOBAL`, pareil avec les blocs |
| **2 touches sous l'écran** | Changent de mesure (1 à 4) ; sur `GLOBAL`, choisissent l'un des 4 blocs |
| **Ligne tout en bas** | Les 4 blocs du morceau : allumé = le bloc qu'on édite (c'est aussi celui qui joue), gris = bloc actif, pointillé = bloc coupé. Un bloc demandé pendant la lecture clignote jusqu'à ce qu'il démarre |
| **OK** | Sur la page vide après la dernière mesure : ajoute une mesure ; sur la dernière : l'enlève |
| **TRK** | Choisit la piste et montre sa séquence ; la toucher encore ouvre ses menus, puis passe de l'un à l'autre : `PISTE` → `SYNTHESE` → `MIDI` ; tenue : referme les menus |
| **2 touches noires (OCTAVE)** | Changent l'octave des pads ; batterie : les pas 17 à 64 d'une ligne étirée |
| **VALUE** | Le mix de la piste : tourné, le volume (le volume général = bouton VOLUME de la machine ; sur `GLOBAL`, VALUE ne fait rien) ; appuyé : VOLUME, PAN, GRAVE, AIGU sur A-D |
| **A–D hors menu** | Libres : tourne un réglage dans un menu, puis `FUNC + A` (B, C, D) le met sur ce bouton |
| **F3 / F4 / F7 / F8** | `F3` : aide de l'écran (`F3` tenu : charge du processeur) ; `F4` : morceaux ; `F7` : `GLOBAL` ; `F8` : le son de la piste (`F8` tenu : sons enregistrés) |
| **FUNC (F1)** | Tenu : raccourcis cachés ; touché seul : leur aide à l'écran |
| **REC** | Enregistre les pads et boutons ; tenu : micro (batterie : puis toucher le pad ; voix : pad tenu + `REC`) |
| **FUNC + REC** | Prêt à enregistrer la sortie en WAV : `PLAY` lance, `STOP` finit |

---
## Les 4 boutons A, B, C, D et les 3 menus

**Hors menu**, sur une piste, les 4 boutons sont **libres** : à toi de leur donner les réglages que tu joues le plus. Tourne un réglage dans un menu, puis appuie sur **FUNC + A** (ou B, C, D) : ce bouton règle maintenant ce réglage-là, pour cette piste. N'importe quel réglage des 3 menus s'assigne. Tourner un bouton libre rappelle comment faire. Pour le libérer : **FUNC + ce bouton tenu**. Sur la batterie, un réglage pris sur un seul son reste à ce son. (Sur `GLOBAL`, les 4 boutons règlent COMPRESS, SATURATION, GRAVE, AIGU.)

**VALUE** = le mix de la piste, partout : tourné, le volume ; appuyé, `VOLUME`, `PAN`, `GRAVE`, `AIGU` sur A-D (sur la batterie, un pad tenu : ceux de ce son).

Chaque piste a **3 menus**, rangés par ce qu'ils touchent. Toucher le `TRK` de la piste où l'on est les ouvre, puis passe de l'un à l'autre : **PISTE** (le son de la piste, après l'instrument) → **SYNTHESE** (l'instrument lui-même) → **MIDI** (les notes, avant tout son). Changer de piste garde le menu et le groupe ouverts. Tenir un `TRK` referme les menus et montre la séquence de cette piste.

**Appuyer** sur A, B, C ou D ouvre le groupe de 4 réglages du menu (le titre dit lequel, par exemple `PISTE C: DYNAMIQUE`) ; rappuyer le referme. Tenir le bouton remet le groupe comme au début. Même réglage = même place partout.

### PISTE

Le même menu sur les 7 pistes :

| Groupe | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| **A FILTRE** | FILTRE | ENVELOPPE | TYPE | RESO |
| **B ESPACE** | > REVERB (voix : FLOU) | > DELAI | FLANGER | LARGEUR |
| **C DYNAMIQUE** | COMPRESSE | POMPE (batterie : PUNCH) | HACHE | AUTOPAN |
| **D SALE** | DISTO | ECRASE | LOFI | CRUNCH |

- **FILTRE** : un vrai filtre analogique, après l'instrument. `FILTRE` = où il coupe ; `ENVELOPPE` = curseur au centre : à droite chaque note ouvre le filtre puis il se referme, à gauche l'inverse ; `TYPE` = LP24 (coupe les aigus), BP12 (garde le milieu) ou HP24 (coupe les graves) ; `RESO` = le pic qui chante (au-dessus de 100 il sature et chante tout seul, sans devenir plus fort).
- **ESPACE** : `> REVERB` et `> DELAI` sont des **envois** : combien de son part vers la réverbe et le délai du morceau, qui se règlent dans `GLOBAL` (groupe B : `TPS DELAI`, `REV TAILLE`, `REV TON`). `FLOU` est l'effet propre des voix. `FLANGER` : un seul bouton, tourner fait le balayage. `LARGEUR` : de mono à large.
- **DYNAMIQUE** : `POMPE` = la piste baisse à chaque coup de grosse caisse puis remonte (le « pompage ») ; elle écoute le grave de la batterie, donc ça marche aussi en jouant le kick à la main. `HACHE` = le son repart en rythme : à chaque blanche, noire, croche, double ou 1/32 (un choix par cran), il monte en 5 ms puis redescend jusqu'au silence avant le coup suivant ; `POMPE` aussi descend en 5 ms et remonte au rythme du tempo. `AUTOPAN` = le son va et vient de gauche à droite, une fois par mesure. Sur la batterie, `POMPE` devient `PUNCH` : au milieu rien ne change ; vers la droite, le corps de chaque coup est baissé et les attaques claquent (tout à droite : très sec) ; vers la gauche, les attaques sont adoucies, comme jouées aux balais. Jamais plus fort.
- **SALE** : `LOFI` = jusqu'au milieu, une cassette (le son ondule, s'assourdit, un peu de souffle) ; au-delà, il se resserre jusqu'à une petite radio. `CRUNCH` = moins d'échantillons, moins de pas, un peu usé.

Batterie, aucun pad tenu : `> REVERB` et `> DELAI` règlent **tout le kit par-dessus** les envois de chaque son (affiché `+3`, `-5`) ; rien n'est effacé. Pad tenu : ce son seul.

### SYNTHESE

| Groupe | Batterie (un son) | Basse | Piano | Nappe | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|---|
| **A TIMBRE** | TIMBRE SON, DOSE BRUIT, VARIATION, FILTRE | BRILLANT, DETUNE, SUB, SYNC | BRILLANT, DETUNE, SUB, TON | BRILLANT, DETUNE, SUB, PARTIELS | ROBOT, VOIX ROBOT, DEBUT, FIN | NUAGE SON, HAUT NUAGE, DEBUT, FIN | ROBOT, DEBUT, FIN |
| **B MOUVEMENT** | FLANGER, TEMPS FLANG | VIBRATO, OCTAVE, WAH, BALAYE | VIBRATO, OCTAVE, TREMOLO, VIT TREMOLO | VIBRATO, OCTAVE, VAGUE, VIT VAGUE | BEGAIE | GRAIN SON, TAILLE GRAIN | BEGAIE, RALENTI, ENVEL BEGAIE |
| **C ENVELOPPE** | ATTAQUE CLIC, CHUTE HAUTEUR, ENVELOPPE | ATTAQUE, RELACHE, CLAQUE, GLISSE | ATTAQUE, RELACHE, DECLIN, DURETE | ATTAQUE, RELACHE, RETARD VIB, DURETE | ATTAQUE, RELACHE | ATTAQUE, RELACHE | ATTAQUE, RELACHE |
| **D ONDE** | DISTO SON, CRUNCH SON, ABIME | FORME, DISTO OSC, LARGEUR ONDE, RESONANCE | MARTEAU, CORPS, AMORTI, INHARMONIE | SOUFFLE, VOYELLE, EVOLUTION, RESONANCE | — | — | — |

Batterie : le son choisi (le dernier touché). `SUB` (A3) ajoute la même note une octave plus bas ; `OCTAVE` (B2) monte d'une octave avec du grain. `RETARD VIB` : le vibrato n'arrive que sur les notes tenues. Changer d'instrument (`F8`) remet ses réglages SYNTHESE comme il est fait.

Piano, groupe D : `MARTEAU` = la frappe, plus dure (sur la `GUITARE` : le doigt, puis un médiator, puis au-delà de 76 un **archet** qui fait tenir la corde tant que la note est tenue, comme un violon) ; `CORPS` = une caisse en bois qui résonne sous le son ; `AMORTI` = les aigus s'éteignent plus vite que les graves. Nappe, groupe D : `SOUFFLE` = de l'air dans le son ; `VOYELLE` = le son « parle » (a, o, ou) ; `EVOLUTION` = le son change lentement tout seul (couleur et voyelle).

### MIDI

| Groupe | Batterie (un son) | Basse | Piano | Nappe | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|---|
| **A NOTES** | HAUTEURS, DUREES, FORCES | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH | HAUTEURS, DUREES, FORCES, PITCH |
| **B ARPEGE** | — | — | ARPEGE, OCTAVE ARP, VIT ARP | ARPEGE, OCTAVE ARP, VIT ARP | HASARD | — | — |
| **C ECHO MIDI** | — | ECHO REPET, ECHO TEMPS, ECHO BAISSE | ECHO REPET, ECHO TEMPS, ECHO BAISSE | ECHO REPET, ECHO TEMPS, ECHO BAISSE | — | — | — |
| **D CANAUX** | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN | CANAL OUT, CANAL IN |

`HAUTEURS`, `DUREES`, `FORCES` agissent sur toutes les notes sans les effacer : chaque note garde les siennes (enregistrées avec elle). `HAUTEURS` transpose, `DUREES` multiplie les durées (0 = telles quelles, -8 = moitié, +8 = double), `FORCES` règle le niveau. Ces trois-là ne s'enregistrent pas en automation. Pour régler une seule note (sa hauteur, sa durée, sa force, son roulement), tiens son `STEP` : voir plus haut.

`PITCH` : comme la molette d'un clavier, les notes qui jouent montent ou descendent (jusqu'à 2 demi-tons), en douceur ; lâché, il revient à 0 tout seul. Avec `REC`, le geste s'enregistre. Le piano acoustique, le marimba, la kalimba et les cloches ne se plient pas (comme les vrais) ; les autres sons oui.

`CANAL OUT` (OFF, 1-16) : chaque note de la piste (séquence, pads, arpège, écho) part aussi en MIDI, par la prise MIDI et l'USB. `CANAL IN` (OFF, 1-16) : un clavier MIDI sur ce canal joue la piste comme ses pads, et s'enregistre avec `REC`. Batterie, SPLIT et LOOPER : notes 36 à 43 (DO 1 à SOL 1) = les 8 pads ; les autres pistes jouent la note exacte reçue.

ARPEGE : OFF, HAUT, BAS, HAUT-BAS, BAS-HAUT ou HASARD, sur toutes les notes allumées. `OCTAVE ARP` : 1 à 3 octaves. `VIT ARP` à 0 = l'accord d'un coup ; plus on monte, plus c'est rapide. `ECHO REPET` et `ECHO TEMPS` rejouent les notes elles-mêmes : combien de fois et tous les combien de pas ; `ECHO BAISSE` : chaque répétition plus douce. Les réglages à quelques choix avancent d'un choix à chaque cran.

### GLOBAL (`F7`) — Groupes master

Sur `GLOBAL`, les boutons A-D hors menu sont libres, comme sur les pistes : rien de caché (un coupe-bas doux sous 60 Hz reste actif en permanence).

| Groupe | Réglages |
|---|---|
| **A COULEUR** | GAMME, NOTE, PEIGNE (un filtre en peigne qui fait chanter le morceau sur une note ; à fond vers 80, au-delà les basses du morceau reviennent, toutes à 127), NOTE PEIGNE (la note du peigne : les 8 notes de la GAMME, un cran chacune) |
| **B ESPACE** | DUB (un écho de cassette sur tout le morceau, à part : plus on monte, plus il est long et répète ; les basses n'y entrent pas, pour ne pas gonfler le grave), TPS DELAI (le temps du DELAI des pistes, de 1 à 12 pas), REV TAILLE, REV TON (la réverbe des pistes) |
| **C NOTE** | HAUTEUR, DUREE, TEMPO, SWING |
| **D SALE** | FILTRE (un filtre de DJ sur tout le morceau : à gauche les aigus partent, à droite les graves), TRITURE, COMPRESS (le fort et le doux rapprochés, plus fort), SATURATION (poussé dans le limiteur, plus fort encore) |

---
## Carte détaillée des touches

Pour aller plus loin : chaque touche, en appui court, long et avec FUNC. Les boutons A-D écran par écran sont sur [la carte des encodeurs](docs/carte-encodeurs.html).

![Chaque touche : appui court, appui long, avec FUNC](docs/img/commandes-detail.png)
