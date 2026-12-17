# EasyDAW

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW : une petite groovebox dessinée, et le nom EASYDAW"></p>

Une groovebox très simple pour enfants, sur le **Sonicware SmplTrek** avec le firmware
[Enaga](https://github.com/seawaffle/enaga) (version 0.6.0). Pas de menus compliqués : des pads, des pas, PLAY.

**Ce qu'elle sait faire**

- **7 pistes** : une batterie (6 kits : BATTERIE, TECHNO, BIP, CUISINE, PERCUS, NATURE), une basse (6 sons), un piano (4 sons qui
  partent tout de suite : Rhodes, cloches, marimba, kalimba), une nappe (8 sons tenus : nappe, cordes, orgue, chœur,
  flûte, clarinette, hautbois, saxo), et
  **3 voix** à enregistrer soi-même au micro : SPLIT (coupée en 8 morceaux), KEY (jouée comme un clavier, en
  granulaire) et LOOPER (8 boucles : on tient un pad, on appuie sur REC, on parle ; les pas la relancent).
- **Un séquenceur à pas** : 1 à 4 mesures, des longueurs différentes par son, des triolets.
- **Tout s'enregistre pas à pas** : chaque bouton tourné pendant REC devient un mouvement qui rejoue.
- **Des effets pour tout le morceau** (filtre, son écrasé, bégaiement, dub) et des gammes (pentatonique, blues, japonaise…).
- **16 morceaux** gardés sur la carte SD, chacun avec ses propres sons enregistrés. Annuler / refaire.
- De **petites images** à l'écran pour s'y retrouver sans savoir lire.

| La batterie qui joue | Tout le morceau (maison) | Les réglages d'une piste (F8) | Les effets du morceau (F7) |
|---|---|---|---|
| ![La grille de la batterie, la tête de lecture et le nom du son joué](docs/img/ecran-batterie.png) | ![Les 7 pistes l'une sous l'autre, avec leurs images et leurs pas](docs/img/ecran-home.png) | ![Les 4 réglages de son et les 4 kits de la batterie](docs/img/ecran-piste.png) | ![Les quatre effets FILTRE, TRITURE, BEGAIE, DUB](docs/img/ecran-effets.png) |

![Qui fait quoi : la rangée du haut choisit la piste, celle du bas joue, et les touches principales](docs/img/commandes.svg)

**Essayer sans la machine** : la même app tourne dans le navigateur (voir plus bas).

---

## Les 7 pistes

Les pads de la **rangée du haut** choisissent la piste : **TRK 1** BATTERIE (rouge), **TRK 2** BASSE (bleu),
**TRK 3** PIANO (blanc), **TRK 4** NAPPE (vert), **TRK 5** SPLIT (violet), **TRK 6** KEY (cyan), **TRK 7** LOOPER (jaune) : les trois pistes de voix.
Sur l'écran de base, les flèches **◀ ▶** règlent le nombre de pas de la ligne choisie (voir plus bas) ; les deux boutons sous l'écran changent de mesure. Le nom de la piste est
en haut à droite de l'écran. Toutes les pistes jouent toujours ensemble.

Les **8 pads de la rangée du bas** sont les 8 sons (ou les 8 notes) de la piste choisie, de gauche à droite.

En haut, à côté du tempo, une petite image dit quelle piste est choisie : un tambour (batterie), un haut-parleur
(basse), un nuage (nappe), un clavier (piano), et une image par voix : des ciseaux (SPLIT), un micro sur un clavier (KEY), une flèche qui tourne (LOOPER). On les retrouve dans la vue d'ensemble (HOME),
avec le numéro du pad TRK, et les pages de réglages (F7) ont chacune la sienne.

**On / off et solo**, à un seul endroit : **garder F7 (FX) appuyé** montre les 7 pistes ; **toucher un pad TRK**
éteint sa piste (encore : on l'entend), **le tenir** la met en **solo** (le tenir encore : plus de solo). **En REC
pendant la lecture, les ON / OFF s'enregistrent** sur les pas du morceau (de ce pas jusqu'au prochain appui, ou
jusqu'au tour suivant) : on peut jouer les coupures en live. Hors REC, toucher le pad efface les ON / OFF
enregistrés de la piste. Le solo, lui, ne s'enregistre pas et n'est pas gardé : il sert à écouter une piste seule. Partout,
l'en-tête dit MUET ou SOLO pour la piste choisie, **un pointillé sous son nom** dit qu'une autre piste est éteinte
ou en solo, et le pad TRK d'une piste éteinte est presque noir. Le muet est gardé avec le morceau. Ailleurs, un pad
TRK ne fait que choisir la piste (tenu : ses réglages).

**Tenir une touche et tourner un bouton : le réglage ne vaut que pour elle.** C'est la même règle partout :
- **un pad de batterie tenu** + A B C D sur l'écran de base : le VOLUME, le PAN, le GRAVE et l'AIGU **de ce son
  seul** (en bas : VOL SEUL…), enregistrables par pas comme le reste ; appuyer sur le bouton les remet comme au début.
  Sur le crayon (EFFETS), le pad tenu règle de même les effets de ce son seul ;
- **un pad TRK tenu** + un bouton : le réglage de cette piste, sans quitter celle où on est (au lâcher, on revient
  sur sa piste). Tenu puis lâché sans tourner : ses réglages (crayon) ;
- **un pas tenu** (STEP) + un bouton : le réglage de ce pas seul.
Sur basse, piano, nappe et voix, une note tenue ne se règle pas encore seule (le moteur a un seul jeu de réglages
par piste) : le pas tenu sert à ça.

**La charge du processeur** se lit en bas de l'aide (F3) : CPU (maintenant), MAX (le plus haut depuis l'allumage), CLIC (les blocs de son qui ont manqué de temps, chacun s'entend comme un clic ; 0 : aucun). Au-dessus de 75 %, l'app joue moins de notes à la fois pour ne jamais s'arrêter.

**La touche du menu ouvert est allumée** (F3, maison, F7, F8 ; FUNC aussi quand on le tient).

**F8 (le crayon)**, ou **un pad TRK tenu**, ouvre **les réglages de la piste**, en deux pages (les boutons sous
l'écran) : **EFFETS** (les 8 effets) et **SON** (les 4 réglages de son, boutons **A B C D**, appuyer : comme au
début ; en bas, ses instruments : **les flèches en choisissent un**, et on l'entend tout de suite ; les 8 pads du bas
jouent toujours les notes, et les **STEP posent les notes** comme sur l'écran de base). Pour SPLIT et KEY : **OK** enregistre, et le son est dessiné (SPLIT : où il est coupé ;
KEY : un trait montre DEBUT). Pour LOOPER : les 8 boucles, pleines ou vides. Sur SON, **CLR** marche comme sur l'écran de base. Pour effacer un son enregistré : maison (F4), ou CLR + pad sur
LOOPER. **FORCE** (A des 4 du bas, sur EFFETS), c'est la force de chaque note, comme taper plus ou moins fort (les pads
sont sensibles : une caresse joue très doucement) ; **VOLUME** (A sur l'écran de base), c'est le bouton de toute la
piste, comme sur une table de mixage.

| Piste | Instruments (écran de la piste) |
|---|---|
| **BATTERIE** | BATTERIE (électro), TECHNO (boîte à rythmes de club, sèche et qui cogne : grosse caisse qui claque, sub qui gronde, cloche), BIP (un vieux jeu vidéo), CUISINE (casseroles, couvercles, verres), PERCUS (djembé, slap, shaker, claves, tambourin, conga, bongo, triangle), NATURE (tonnerre, goutte, oiseau, craquement, vague, crapaud, grillon, bois). Chaque kit donne son nom à ses 8 sons sur l'écran |
| **BASSE** | BASSE, ACIDE (qui couine), DOUCE (ronde), PINCEE (pincée), CONTREBAS (une contrebasse jouée au doigt : ronde, boisée, elle résonne puis s'éteint), TUBA (un gros cuivre, avec un petit coup de souffle au départ) |
| **PIANO** (TRK 3 : ce qu'on frappe, le son part tout de suite) | PIANO (un vrai piano, cordes et marteaux), RHODES (piano électrique doux), CLAVINET (piano électrique qui claque et grogne), CLOCHES (boîte à musique), MARIMBA (lames de bois), KALIMBA (piano à pouces) |
| **NAPPE** (TRK 4 : ce qu'on tient, le son monte doucement) | NAPPE (douce et aérienne), CORDES, ORGUE, CHOEUR, FLUTE, CLARINET (clarinette), HAUTBOIS, SAXO (ces 4 sont de vrais tuyaux soufflés, calculés : le souffle vit avec le son) |

| Piste | Le son | Les 8 pads |
|---|---|---|
| **BATTERIE** | 8 sons fabriqués par le programme : BOUM (grosse caisse), TCHAK (caisse claire), CLAP, TSS (charleston fermé), TCHHH (charleston ouvert), DOUM (tom grave), TOM (tom aigu), TOC (rimshot). Chaque pad peut aussi recevoir **son propre son enregistré au micro**. | un son chacun |
| **BASSE** | un synthé basse ; une note par pas ; **glide** quand une note touche la suivante (durée 5 ou plus) | 8 notes de do mineur pentatonique (DO, MIB, FA, SOL, SIB) sur deux octaves |
| **PIANO** (TRK 3) | un piano (réaliste, Rhodes ou Clavinet, ou cloches, marimba, kalimba), plus brillant quand on tape fort ; **accords** | les mêmes notes, deux octaves plus haut |
| **NAPPE** (TRK 4) | des sons tenus qui montent lentement (nappe, cordes, orgue, chœur, vents) ; **accords** (plusieurs notes sur un pas) | les mêmes notes, une octave plus haut |
| **SPLIT** (TRK 5) | une voix : son propre son enregistré au micro (6 secondes au plus), **coupé en 8 morceaux**, là où chaque bruit commence : une piste rythmique | un morceau chacun |
| **KEY** (TRK 6) | une voix : son son entier **joué comme un clavier**, à 8 notes, avec le granulaire (GRAIN, NUAGE) | une note chacun |
| **LOOPER** (TRK 7) | **8 boucles**, une par pad. **Pour enregistrer : tenir le pad et appuyer une fois sur REC**, ou, **REC allumé, toucher un pad vide** (l'écran dit PARLE !). On joue en écoutant la musique : **pendant la lecture, la boucle commence au temps 1 de la mesure qui suit** (ce qui vient avant est coupé), et elle garde exactement le calage joué. Ça s'arrête au silence, avec REC ou en retouchant le pad ; REC s'éteint alors (les boutons tournés ensuite règlent, ils n'enregistrent pas). La boucle dure des mesures entières et **un pas est posé tout seul sur ce temps 1** : elle y repart à chaque tour. À l'arrêt, elle part de l'appui sur REC, sur le pas 1. **Un pad joue sa boucle tant qu'on le tient.** On peut ajouter d'autres pas : **chaque pas relance la boucle depuis son début**, jusqu'au pas suivant. DEBUT la recale contre son pas. **STOP arrête tout.** **CLR + un pad** la vide. Les pads du bas : **rouge** il enregistre, **jaune** elle sonne, **blanc** elle est prête, **éteint** vide. Les effets (A HAUTEUR, B ECHO, C TAILLE, D FILTRE, et leurs FUNC) valent pour toute la piste et s'entendent tout de suite ; chaque boucle a en plus ses 4 réglages à elle (voir « Tenir un pad de voix ») | une boucle chacun |

Sur l'écran : une ligne par son ou par note (pour les notes, les aiguës en haut), une colonne par pas, la tête de
lecture qui avance. Les pads ont chacun leur couleur et s'allument quand ils jouent ; les touches STEP montrent les
pas du son choisi (vert) et la tête de lecture (rouge). Un rythme et une ligne de basse de départ sont déjà là, pour
que PLAY fasse de la musique tout de suite.

---

## La carte des touches

Toutes les touches d'un coup d'œil : en vert ce qui marche déjà, en orange ce qui est prévu, en pointillés les raccourcis encore libres (source : [docs/plan-touches.html](docs/plan-touches.html)).

![La carte des touches](docs/img/plan-touches.png)

## Les commandes

### Jouer et écrire

| Touche | Ce qu'elle fait |
|---|---|
| Les **8 pads du bas** | jouent les sons ou les notes, et choisissent celui qu'on modifie. Sur la nappe et le piano, un pad tenu fait durer la note |
| Flèches **▲** / **▼** | choisissent le son ou la note sans le jouer |
| **STEP 1** à **16** | ajoutent ou enlèvent le son (ou la note) choisi sur ce pas |
| **OK** (écran de base) | sur une mesure pas encore jouée (l'écran dit « MESURE 2 PAS JOUEE, OK: LA JOUER ») : **elle est jouée tout de suite**, en copie de ce qu'on entendait, pour toute la piste (tous les sons de batterie). On y pose des notes avec STEP, et REC enregistre dedans quand la lecture y passe. Sur la dernière mesure (2, 3 ou 4) : OK l'enlève |
| **STEP tenu** + un bouton | **règle ce pas seulement** (comme un mouvement enregistré, mais posé à la main) : à l'arrêt ou en lecture, avec ou sans note, sur l'écran de base (A-D : le MIX, FUNC + A-D : les effets) comme sur le crayon. Un petit trait sous le pas le montre. **CLR** pendant qu'on tient le pas efface ses réglages. Taper un pas sans tourner de bouton pose ou ôte la note, comme avant (au lâcher) |
| **PLAY** / **STOP** | lancent et arrêtent la musique. Pendant la lecture, PLAY reste allumé et clignote sur chaque temps, en jaune vif sur le premier de la mesure |
| **FUNC + CLR** / **FUNC + OK** | **annuler** / **refaire** (les 12 derniers changements ; un passage d'enregistrement compte pour un) |
| **REC tenu** | enregistre un son au micro (batterie : sur un pad ; SPLIT, KEY : la voix de la piste) |
| **REC** | allume l'enregistrement (à l'arrêt, il attend PLAY) : ce qu'on joue sur les pads s'inscrit sur les pas, avec **la force de frappe** (elle devient le réglage FORCE de ce pas, sur toutes les pistes) et la **durée** des notes tenues (basse, nappe, piano), et les boutons tournés s'enregistrent (voir plus bas) |
| **F4** (la maison) | **TOUT LE MORCEAU** : les 7 pistes l'une sous l'autre, avec leurs notes (éteintes barrées, solo encadré) ; ▲ ▼ choisit la piste, ◀ ▶ son instrument. **C'est l'écran qui s'ouvre quand on allume ou qu'on charge un morceau** : on touche un TRK (ou OK) pour entrer dans la piste et l'éditer |
| **F4 tenu** | les **SONS** enregistrés du morceau |
| **F7 tenu** + pad **TRK** | **on / off** de la piste ; pad TRK **tenu** : **solo** |
| **F3** (le petit menu) | l'**AIDE** de l'écran affiché ; **FUNC tapé seul** montre ce que FUNC change |
| **F3 tenu** | les **MORCEAUX** (voir plus bas) |
| **F7** (FX) / **F8** (crayon) | les réglages du **morceau** / de la **piste** (voir plus bas) |
| **Revenir à l'écran de base** | rappuyer sur la touche qui a ouvert le menu (OK marche aussi sur TOUT LE MORCEAU) |
| **CLR** une fois | efface **la ligne choisie à l'écran** (un son de batterie, ou une note), sur la mesure affichée si la piste en a plusieurs ; pareil avec REC allumé ; un pad tenu + CLR : les notes de ce son |
| **CLR** deux fois vite | efface **toutes les automations** de la piste (les notes restent) |
| **CLR tenu** (presque une seconde) | **remet toute la piste à zéro** : notes, automations et tous les réglages (effets, SON comme HASARD, volume, pan, octave). L'instrument et les sons enregistrés restent. En appuyant, l'écran rappelle les trois : « 1:LIGNE 2:AUTO T:TOUT ». FUNC + CLR annule |
| Gros bouton **VALUE** tourné | le **volume** de la piste choisie (le tempo est dans F7 MORCEAU et sur la maison, groupe C) |
| **VALUE appuyé** | **assigner** un raccourci (voir « Les raccourcis A B C D ») |
| **FUNC** (F1 maintenu) + **VALUE** | le swing, de 50 (droit) à 75 |

### Les raccourcis A B C D

Sur l'écran de base, les boutons **A B C D** sont **4 raccourcis** : au début **A FORCE, B HAUTEUR, C FILTRE, D DUREE**.
Ils s'enregistrent par pas avec REC, comme tout le reste. **STEP tenu + bouton** règle ce pas seul.

**Appuyer sur A, B, C ou D montre un groupe de 4 réglages** pendant un instant (environ une seconde) : les boutons
tournent alors ces 4-là, puis redeviennent les raccourcis. Sur une piste : **A** les 4 effets du haut, **B** les 4 du bas,
**C** les 4 du SON, **D** les 4 du SON du bas (COMPRESSE, DISTO...) ; **D encore** : VOLUME, PAN, GRAVE, AIGU (sur les voix,
D donne tout de suite VOLUME, PAN, GRAVE, AIGU). Pendant qu'un groupe est affiché, **CLR** efface ses automations, **CLR tenu**
le remet comme au début.

Sur la maison (TOUT LE MORCEAU), les groupes sont ceux du morceau : **A** FILTRE, TRITURE, BEGAIE, DUB ; **B** COMPRESS,
LIMITEUR, GRAVE, AIGU ; **C** TEMPO, SWING, VOLUME, ECHO ; **D** GAMME, NOTE (et 2 places libres). Raccourcis du morceau au
début : TEMPO, FILTRE, TRITURE, VOLUME.

**Changer un raccourci** : appuyer sur **VALUE** (« APPUIE A B C D »), appuyer sur le bouton à changer, puis sur A B C ou D
pour voir un groupe, tourner un bouton pour choisir le réglage, et **OK** : « VALEUR ASSIGNEE ». Chaque piste et le morceau
gardent leurs 4 raccourcis dans le morceau.

### Tenir un pad de voix (SPLIT, KEY, LOOPER)

Sur les trois pistes de voix, **tenir un pad un instant montre son son dessiné** (la partie jouée allumée, entre DEBUT et FIN)
et ses **4 réglages à lui**, sur les boutons : **A VOLUME, B DEBUT, C FIN, D HAUTEUR** (en demi-tons, en plus de celle de la piste).
**Boutons appuyés : A met le son à l'ENVERS (ou le remet à l'endroit), B remet DEBUT au début, C remet FIN à la fin, D remet HAUTEUR à 0.** Avec REC pendant la lecture, ils s'enregistrent sur les pas. **Pendant qu'on tient le pad, un appui sur REC
enregistre un nouveau son.** Ce qui change selon la piste : sur **SPLIT**, chaque pad est un morceau du son (DEBUT et FIN
coupent dans ce morceau) ; sur **KEY**, chaque pad est une note du même son (DEBUT et FIN coupent le son pour cette note) ;
sur **LOOPER**, chaque pad a sa propre boucle.

### Les 8 réglages de chaque piste (F8, le crayon)

**F8** (ou un pad TRK tenu) ouvre les réglages de la piste, en deux pages : **EFFETS** et **SON** (les deux boutons
sous l'écran passent de l'une à l'autre). La batterie et les pistes **TRK 2, 3 et 4** ont une 3e page, **INSTRU** :
- **TRK 2-4** : la liste de **tous les instruments** (les 6 basses, les 4 pianos, les 8 nappes et vents). ▲ ▼ passent
  de l'un à l'autre, ◀ ▶ sautent à la famille suivante, **OK** le choisit (on l'entend). On peut donc avoir deux ou trois
  basses, pianos ou nappes. Les notes restent ; en changeant de famille, les réglages reviennent comme au début. Les
  voix (TRK 5-7) ne changent pas.
- **Batterie** : son propre kit. On touche un pad de batterie, puis ◀ ▶ changent son kit et ▲ ▼ son son (il joue pour
  l'écouter) : par exemple la grosse caisse de 808 avec la caisse claire de CUISINE. Sans pad choisi (TRK 1), ◀ ▶ changent
  tout le kit d'un coup (les 8 pads reviennent à ce kit).

Sur EFFETS, ils s'appliquent à **toute la piste** : sur la batterie, à
tous ses sons ensemble (en bas : TOUTE LA BATTERIE). Pour régler **un seul son de batterie**, on **touche son pad**
(pas besoin de le tenir) : son nom s'affiche en haut et les boutons ne règlent plus que lui ; **TRK 1** revient à
toute la batterie (un 2e TRK 1 : GLOBAL). Les valeurs affichées suivent la musique : pendant la lecture, on
voit la valeur jouée à ce pas (mouvements enregistrés compris), en REC aussi. Une **petite courbe** devant la valeur
dit que ce réglage a des mouvements enregistrés (une automation). Les 8 effets vont **par blocs de 4**, un par bouton :
**▲** les 4 du haut, **▼** les 4 du bas (le bloc choisi est éclairé). **CLR** une fois efface les mouvements du bloc,
deux fois ceux des 8, **tenu** remet les 8 comme au début. **◀ ▶** changent de page.

| Bouton (page EFFETS) | ▲ les 4 du haut | ▼ les 4 du bas |
|---|---|---|
| **A** | HAUTEUR : jusqu'à deux octaves plus grave ou plus aiguë | FORCE : de 0 (muet) à 32 (fort) |
| **B** | ECHO : calé sur le tempo, il rebondit de gauche à droite | REVERB ; sur les voix, **FLOU** : le son se brouille en un voile, comme derrière une vitre dépolie |
| **C** | DUREE : combien de temps le son résonne, ou la note est tenue : la basse jusqu'à une mesure entière, enregistrée comme on la joue (sur le LOOPER : TAILLE, la part de la boucle qui tourne) | effet 1 de la piste |
| **D** | FILTRE : 100 ouvert et brillant, 0 sourd | effet 2 de la piste |
| **C appuyé** (sur une voix) | **ENVERS** : oui ou non, le son joué à l'envers. Pareil sur SPLIT, KEY et LOOPER ; avec REC pendant la lecture, il s'enregistre sur les pas | |

FORCE, ECHO, REVERB (FLOU) et les effets vont de **0 (coupé) à 32**. Tourner vite fait de plus grands pas (sur la HAUTEUR, le FILTRE, le tempo aussi).

Les effets de chaque piste, de 0 (rien) à 32 :

| Piste | FUNC + C | FUNC + D |
|---|---|---|
| Batterie (chaque son) | CRUNCH : son sale, « 8 bits » (ABIME, sur l'écran de la piste, dit à quel point) | ROULE : le coup se répète très vite, de 2 à 6 fois (un roulement de tambour), sur les pas et sur les pads |
| Basse | GRAS : saturation | WAH : plus de résonance, le filtre « parle » |
| Nappe | VAGUE : vibrato lent et large | ARPEGE : au lieu de jouer les notes ensemble, il les joue l'une après l'autre en montant, lentement (1) ou vite (32). Une note seule devient un petit accord de 3 notes joué ainsi |
| Piano | TREMOLO : le son va de gauche à droite | ARPEGE : pareil |
| SPLIT | BEGAIE : le début du morceau répété très vite (de plus en plus court) | ROBOT : voix de robot ou de monstre |
| KEY | GRAIN : le son joué en petits grains doux qui restent autour de DEBUT : plus il est fort, moins ils avancent (32 : ils ne bougent plus, un nuage sur place, tant que le pad est tenu) | NUAGE : les grains éparpillés (un peu avant, un peu après, un peu faux) |
| LOOPER | ROBOT : voix de robot ou de monstre | BEGAIE : la boucle de plus en plus courte (1/2, 1/4… 1/32), elle bégaie |

### Enregistrer les mouvements des boutons

**Tous les réglages s'enregistrent par pas.** Avec **REC** allumé pendant la lecture, tourner un bouton pose sa
valeur sur les pas où passe la tête de lecture, comme si on gardait la main dessus, jusqu'à revenir au pas où on a
commencé (ou une mesure après le dernier mouvement). On peut donc poser plusieurs valeurs dans la même mesure. Ces
pas rejouent ensuite le mouvement. Un petit trait sous la grille montre les pas qui ont un mouvement ; **CLR** avec
REC allumé les efface. **Sans REC, tourner un bouton efface ses mouvements** (l'écran dit « AUTO EFFACEE ») : on
repart d'un réglage simple.

### Rythmes plus longs, plus courts, ternaires

| Touche | Ce qu'elle fait |
|---|---|
| **◀ / ▶** | la ligne choisie (un son de batterie, une note) fait **1 à 16 pas** dans la mesure affichée : un TSS de 5 pas contre un BOUM de 16, le rythme se décale. Chaque ligne et chaque mesure a le sien. CLR tenu remet tout à 16 |
| **FUNC + ◀ / ▶** | **étire** la ligne : ses pas s'étalent sur la mesure, de 16 à 1 pas par mesure (12 = ternaire, triolets). L'écran dit « ETIRE 12 » |
| **les 2 boutons sous l'écran** | changent de **mesure** (une page chacune, jusqu'à 4), **même pendant la lecture** : l'écran reste sur la mesure choisie, un point clignotant montre celle qui joue. Une mesure compte dès qu'elle a une note : poser une note sur une page vide allonge la piste jusque-là (les notes déjà là se répètent dans les nouvelles mesures, on les voit en gris avant) ; vider la dernière mesure la raccourcit |
| **les 2 boutons noirs à côté des TRK** | changent l'**octave des pads** (deux octaves plus grave ou plus aiguë) : les notes qu'on joue et qu'on pose ensuite. Les notes déjà posées gardent leur hauteur (l'octave reste sur leur pas, comme un mouvement de HAUTEUR), donc on peut mélanger graves et aiguës dans une même piste |
| **OK** (écran de base) | sur une mesure pas encore jouée : **une mesure vide** en plus ; **FUNC + OK** : une **copie** de la mesure d'avant. Sur la dernière mesure : l'enlève |

### Enregistrer des sons au micro

| Touche | Ce qu'elle fait |
|---|---|
| **REC tenu** (batterie), puis un pad | l'enregistrement démarre dès qu'on touche le pad : faire le son tout de suite, ça s'arrête tout seul quand c'est fini (2,5 secondes au plus). Le silence est coupé, le volume remis à niveau, et le nouveau son se joue. **REC tenu, CLR, puis un pad** lui rend son son d'origine |
| **REC tenu** (sur SPLIT ou KEY : TRK 5 ou 6) | **enregistrer le son de cette voix, en un geste** : l'écran dit PARLE !, on parle, chante ou tape sur quelque chose (6 secondes au plus), ça s'arrête tout seul après 1,5 seconde de silence (ou REC), puis on l'entend. Chaque voix a son propre son : enregistrer sur KEY ne touche pas SPLIT. Aussi : **OK** sur la page SON de la voix (F8) |
| **Un pad tenu + REC** (sur SPLIT, KEY ou LOOPER) | enregistre au micro : SPLIT et KEY, le son de la piste ; LOOPER, la boucle de ce pad |

Sans casque, l'écran d'enregistrement affiche CASQUE ? au lieu de PARLE !. Le micro de la machine ne marche qu'avec un casque branché : c'est le système Enaga qui le coupe sans casque (comme
la SmplTrek d'origine, contre le larsen), l'app ne peut pas le changer. Sans casque, l'app écoute un micro branché
sur **INPUT R**.

### La musique est gardée

Tout (pas, réglages, mouvements, longueurs, swing, tempo) est gardé sur la carte SD à chaque STOP, en quittant
l'app et toutes les 5 secondes si ça a changé ; on le retrouve en rallumant. Les sons enregistrés aussi. Une
musique gardée par une version plus ancienne d'EasyDAW est relue.

### Les 16 morceaux

| Touche | Ce qu'elle fait |
|---|---|
| **F3 tenu** (le petit menu) | ouvre l'écran **MORCEAUX** : 16 cases, une par morceau. Une case pleine a un morceau gardé, la case encadrée est le morceau en cours. Les touches STEP s'allument pareil |
| **STEP 1** à **16** (sur cet écran) | va au morceau choisi. Le morceau qu'on quitte est gardé avant. Une case vide donne un morceau vide, prêt à remplir |
| **Flèches**, puis **OK** | le trait clignotant sous une case se déplace ; OK ouvre ce morceau |
| **FUNC + OK** | **copie** le morceau en cours (sa musique et tous ses sons) dans la case sous le trait. Si elle a déjà un morceau, l'écran demande ENCORE : refaire FUNC + OK pour l'écraser. Pratique pour garder une version avant de la changer |
| **CLR** deux fois vite | efface le morceau sous le trait (sa musique et ses sons). Si c'est celui en cours, il repart vide |
| **REC** (sur cet écran) | **exporte le morceau en WAV** : la musique repart du début et tout ce qu'on entend s'enregistre sur la carte, jusqu'à **STOP** (10 minutes au plus). L'écran montre où le fichier est rangé : **ENAGA/DATA/EASYDAW/EXPORT/M01_01.WAV** (M01 : le morceau 1, puis 01, 02… à chaque export). Stéréo, 48 kHz, 16 bits, à ouvrir sur l'ordinateur |
| **F3 tenu** encore | revient à l'écran de base |

Chaque morceau a sa musique **et ses propres sons enregistrés** (batterie et voix). Tant qu'un morceau est complètement vide, PLAY fait entendre un **tic très léger** à chaque temps, pour jouer en rythme ; il s'arrête dès la première note. Le morceau 1 est celui des
versions d'avant : rien n'est perdu. En rallumant, on retrouve le dernier morceau choisi.

### Les réglages (F7)

**F7** (FX), **appui court**, ouvre les réglages de tout le morceau : l'en-tête dit **GLOBAL**. Trois pages, EFFETS d'abord ; **les deux boutons sous l'écran** (ou **◀ ▶**) passent de l'une à l'autre, F7 revient à l'écran de base. **Toucher un pad TRK** passe aux réglages de cette piste (son nom en haut) ; **retoucher le même pad TRK** revient à GLOBAL. On va ainsi du morceau à une piste et retour sans repasser par F7 ou F8 ; la touche allumée dit où on est. **F7 tenu** montre ON / OFF, seulement tant qu'on le tient (le lâcher revient où on était). Le son ne sature jamais : un limiteur garde la sortie juste sous le maximum, même avec BEGAIE, TRITURE, DUB à fond et toutes les pistes, et BEGAIE entre, sort et change de taille en fondu, sans clic. Les boutons **A B C D** règlent
les 4 lignes de la page (sur EFFETS : **▲** les 4 créatifs, **▼** les 4 de mastering) ; **appuyer** sur un bouton
remet sa ligne comme au début ; **CLR** une fois : les mouvements du bloc, deux fois : des 8, tenu : les 8 à zéro.

| Page | A | B | C | D |
|---|---|---|---|---|
| **MORCEAU** | TEMPO | SWING | VOLUME (0 : muet) | ECHO : son temps, en doubles croches (3 au début) |
| **EFFETS ▲** (créatifs, sur toute la musique) | FILTRE : à gauche tout sourd, à droite tout fin | TRITURE : son écrasé, sale | BEGAIE : un petit bout répété (plus c'est fort, plus c'est court) | DUB : toute la musique dans l'écho, qui se répète longtemps |
| **EFFETS ▼** (mastering) | COMPRESS : rapproche les forts et les doux, tout plus dense et plus fort | LIMITEUR : pousse le tout plus fort (jusqu'à +12 dB) sans jamais saturer | GRAVE (−12 à +12 dB) | AIGU (−12 à +12 dB) |
| **GAMME** | GAMME : PENTA MI (au début), PENTA MA, MAJEUR, MINEUR, BLUES, DORIEN, JAPON | NOTE : la tonalité, de DO à SI | | |

La **GAMME** vaut pour la basse, la nappe, le piano et KEY (pas LOOPER : chaque pad y a sa propre boucle) : les 8 pads jouent les 8 notes de la
gamme choisie, à partir de la NOTE choisie. Les notes déjà écrites suivent : elles gardent leur place dans la gamme.
L'écran montre le nom de chaque note.

Les **EFFETS et la GAMME s'enregistrent par pas** comme le reste (changer de NOTE en cours de mesure, c'est changer
d'accord) : REC pendant la lecture, puis tourner. Un petit carré à droite
d'une ligne montre qu'elle a des mouvements ; tourner sans REC les efface.

Les réglages du son de chaque piste, sur la page **SON** de F8 (le crayon ; ▲ les 4 du haut, ▼ les 4 du bas ; de 0 à 32, 16 : comme au début). Les 4 du bas,
sur la batterie et TRK 2-4, sont les mêmes partout et à 0 au début : **COMPRESSE** (plus de punch), **DISTO** (saturé),
**ECRASE** (un vieux jouet), **RADIO** (les graves coupés). Ils s'enregistrent sur les pas comme le volume : REC pendant la lecture,
ou un STEP tenu + le bouton ; une petite courbe le montre, CLR (sur ce bloc) efface leurs automations. L'instrument se choisit sur la page INSTRU. Ceux qui ne
font que façonner un effet de la piste sont en gris tant que cet effet est à 0 :

| Piste | A | B | C | D |
|---|---|---|---|---|
| Batterie | TON (tout le kit) | LONGUEUR | ABIME (avec CRUNCH : un peu de grain à 0, un vieux jouet cassé à 10) | MONTEE (avec ROULE : les coups s'éteignent à 0, restent pareils à 5, montent à 10) |
| Basse | TON | GLISSE (le glissé entre notes) | CLAQUE (combien le filtre s'ouvre à chaque note : 0 rond, 10 « wouap ») | BALAYE (la longueur de ce coup de filtre) |
| Nappe | ATTAQUE | RELACHE | VITESSE (de la VAGUE) | SENS (de l'ARPEGE : sous 5, vers le bas) |
| Piano | BRILLANT | RELACHE | VITESSE (du TREMOLO) | SENS (de l'ARPEGE) |
| SPLIT | ATTAQUE | DOUCEUR | VOIX (le ton du ROBOT) | HASARD (de temps en temps un autre morceau, au hasard) |
| KEY | DEBUT (où la note commence dans le son) | BOUCLE (0 : non ; sinon, tant que la note tient, elle balaie la fin du son, en douceur) | TAILLE (des grains) | HAUTEUR (combien le NUAGE fausse) |
| LOOPER | la page SON montre **la boucle choisie** (le dernier pad touché) : A VOLUME, B DEBUT, C FIN, D ENVERS, et son dessin | | | |

### Les sons du morceau (F4 tenu, la maison)

**F4 tenu** montre les 8 sons de batterie et les 3 voix du morceau : ORIGINE ou MON SON, ENREGISTRE ou VIDE. Les flèches
choisissent, **OK** fait écouter, **CLR deux fois** efface : la batterie retrouve son son d'origine, la voix est vide
(LOOPER : ses 8 boucles).

---

## Si la machine plante

Si l'écran dit que l'application s'est arrêtée (trop de sons en même temps), appuyer sur **OK** : le menu d'Enaga
s'ouvre, et on relance EASYDAW. Le morceau est gardé : il est enregistré à chaque STOP, et toutes les 5 secondes
quand il change. Pour éviter ça, EasyDAW s'allège tout seul quand le processeur est très chargé (moins de notes en
même temps sur la nappe et le piano, moins de voix) et il est compilé pour aller plus vite (-O3).

## Essayer sans la machine (dans le navigateur)

Ouvrir la page **[EasyDAW, essai dans le navigateur](https://claude.ai/artifact/RAX5nya9hnfhyRMYGeGB7P)** (dans
Chrome, Edge ou Safari), cliquer **Démarrer**, puis **PLAY**. C'est le vrai programme de l'app qui tourne dans la
page, avec le son, l'écran et les lumières. Des boutons remplacent les touches FUNC (swing, force, réverb, effets,
mesures, doubler, longueur, pas par mesure). Au clavier : A Z E R Q S D F pour les 8 pads du bas, 1 à 7 pour
choisir la piste, Espace pour PLAY/STOP, Entrée pour REC.

Le micro ne marche pas dans la page (seulement sur la machine). La musique est gardée dans le navigateur : on la
retrouve en revenant (bouton « Repartir de zéro » pour l'oublier).

L'émulateur officiel d'Enaga (la page [Apps](https://seawaffle.github.io/enaga/apps/), bouton « Try it out in the
browser ») ne montre que les apps publiées : il faudrait rendre ce dépôt public et faire une « release ». Ce n'est
pas fait pour l'instant.

---

## Mettre l'app sur la SmplTrek (depuis un Mac)

**Il n'y a rien à compiler soi-même** : à chaque modification du code, GitHub compile tout seul le fichier
`APP.ENA` (le programme de l'app) et le range dans un zip prêt à copier sur la carte. Il suffit de le télécharger.

### 1. Télécharger le zip

1. Aller sur la page du dépôt : <https://github.com/komak1983/easydaw> (être connecté à son compte GitHub).
2. Cliquer sur l'onglet **Actions**, en haut de la page.
3. Dans la liste, cliquer sur la ligne du haut qui a une **coche verte** ✅ (la compilation la plus récente qui a
   réussi).
4. Descendre en bas de la page, jusqu'à **Artifacts**, et cliquer sur **carte-sd**. Le Mac télécharge
   `carte-sd.zip`.

(La page d'accueil du dépôt ne montre que le README tant que le code n'est pas fusionné sur la branche principale :
c'est normal. Une fois fusionné, le même zip est aussi dans **Releases**, à droite de la page du dépôt, sous
« Dernière version » : `easydaw-carte-sd.zip`.)

### 2. Le copier sur la carte SD

1. Double-cliquer sur le zip dans le dossier Téléchargements : il s'ouvre en un dossier qui contient `ENAGA`.
2. Mettre la carte SD de la SmplTrek dans le Mac.
3. Glisser le dossier `ENAGA` à la racine de la carte. Si le Mac demande quoi faire avec le dossier `ENAGA` déjà
   présent, choisir **Fusionner** (surtout pas « Remplacer », qui effacerait Enaga).
   À la fin, la carte doit contenir `ENAGA/APPS/EASYDAW/APP.ENA`.
4. Éjecter la carte, la remettre dans la SmplTrek.

### 3. Lancer l'app

Allumer la SmplTrek. Maintenir **F1** et appuyer sur **POWER** : le menu d'Enaga s'ouvre. Choisir **EASYDAW** avec
les flèches, puis **OK**. La prochaine fois, Enaga relance directement la dernière app utilisée.

Le zip de GitHub contient aussi `exemple-groove.wav` : le rythme de départ, pour l'écouter sur le Mac.

### Plusieurs apps sur la carte

Le fichier doit toujours s'appeler **APP.ENA** : le renommer ne marche pas. Chaque app a **son propre dossier**
dans `ENAGA/APPS` (lettres, chiffres, `_` ou `-`), par exemple `ENAGA/APPS/EASYDAW/APP.ENA` et
`ENAGA/APPS/STRATA/APP.ENA`. Le menu d'Enaga (F1 + POWER) les montre toutes.

Le nom du dossier sert aussi pour les données de l'app (`ENAGA/DATA/EASYDAW` : la musique, les sons enregistrés) :
pour mettre à jour EasyDAW, garder le même dossier `EASYDAW`. Une copie dans un autre dossier (`EASYDAW2`) marche,
mais elle a sa propre musique, et le menu l'affiche avec le même nom.

---

## Compiler soi-même (facultatif, pour développeurs)

Ce n'est pas nécessaire (GitHub le fait). Il faut un PC Linux x86-64 (ou WSL sous Windows) ; sur Mac, passer par
Docker ou une machine virtuelle Linux.

```sh
# Le SDK et le compilateur d'Enaga 0.6.0
curl -LO https://github.com/seawaffle/enaga/releases/download/v0.6.0/enaga-sdk-v0.6.0.zip
curl -LO https://github.com/seawaffle/enaga/releases/download/v0.6.0/enaga-toolchain-v0.6.0-linux-x86_64.tar.xz
unzip enaga-sdk-v0.6.0.zip
tar -xf enaga-toolchain-v0.6.0-linux-x86_64.tar.xz -C enaga-sdk-v0.6.0/tools

# Dans ce dépôt
python3 -B enaga-sdk-v0.6.0/tools/host_test.py app     # les tests du son, sur le PC
python3 -B enaga-sdk-v0.6.0/tools/build_app.py app     # écrit app/build/APP.ENA
```

- `app/` : l'app.
  - `groove.cpp` : le moteur (pistes, séquenceur, longueurs et pas par mesure, réglages et mouvements, effets,
    mixage, écho, réverb, la musique gardée et la relecture des anciennes versions).
  - `drums.cpp` la batterie, `bass.cpp` la basse, `keys.cpp` la nappe et le piano, `voice.cpp` la voix (découpe,
    grains), `recorder.cpp` l'enregistrement au micro, `storage.cpp` la carte SD.
  - `app.cpp` : les touches, les lumières et l'écran.
- `app/tests/` : les tests automatiques du son (chaque son joue et s'éteint, les pas tombent pile en rythme, les
  réglages, les mouvements, les longueurs, le ternaire, les effets, la musique gardée et relue…).
- `.github/workflows/build.yml` : tests et compilation à chaque modification. `release.yml` : publication sur la
  page Apps d'Enaga quand on crée un tag `v…` (dépôt public seulement).
- `web/index.html` : la page d'essai dans le navigateur. Elle charge l'app compilée en WebAssembly par
  `tools/web.py` du dépôt d'Enaga (avec Emscripten), et `engine.mjs` de `website/static/try` d'Enaga.
  `web/worklet.mjs` est celui d'Enaga, avec en plus l'envoi de la musique à la page pour la garder.
- [STRATA](https://github.com/Devko/STRATA) (MIT) sert d'inspiration.
