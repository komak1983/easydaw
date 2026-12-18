# EasyDAW

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW : une petite groovebox dessinée, et le nom EASYDAW"></p>

Une groovebox très simple pour enfants, sur le **Sonicware SmplTrek** avec le firmware
[Enaga](https://github.com/seawaffle/enaga) (version 1.0.0 ou plus récente : il faut le firmware Enaga 1.0 sur la machine). Pas de menus compliqués : des pads, des pas, PLAY.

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

| La batterie qui joue | GLOBAL (F7) | Les réglages d'une piste (F8) | Un groupe A-D ouvert |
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

**Piles faibles** : à 1 barre sur 4, l'écran clignote « PILES FAIBLES ! » et le morceau est sauvé aussitôt, pour avoir le temps de brancher ou de changer les piles. **Le processeur** : au plus 16 notes de nappe/piano à la fois sur les trois pistes libres ensemble, toujours (pas seulement quand il est déjà plein). **La charge du processeur** se lit en bas de l'aide (F3) : CPU (maintenant), MAX (le plus haut depuis l'allumage), CLIC (les blocs de son qui ont manqué de temps, chacun s'entend comme un clic ; 0 : aucun). Au-dessus de 75 %, l'app joue moins de notes à la fois pour ne jamais s'arrêter. Toutes les 2 secondes, la même ligne montre à tour de rôle ce que coûte chaque piste (T1 à T7), les envois (FX : écho, reverbs, FLOU) et le master (M), en % du processeur : on voit tout de suite qui le mange.

**La touche du menu ouvert est allumée** (F3, maison, F7, F8 ; FUNC aussi quand on le tient).

**F8 (le crayon)**, ou **un pad TRK tenu**, ouvre **les réglages de la piste**, en deux pages (les boutons sous
l'écran) : **EFFETS** (les 8 effets) et **SON** (les 4 réglages de son, boutons **A B C D**, appuyer : comme au
début ; en bas, ses instruments : **les flèches en choisissent un**, et on l'entend tout de suite ; les 8 pads du bas
jouent toujours les notes, et les **STEP posent les notes** comme sur l'écran de base). Pour SPLIT et KEY : **OK** enregistre, et le son est dessiné (SPLIT : où il est coupé ;
KEY : un trait montre DEBUT). Pour LOOPER : les 8 sons, pleines ou vides. Sur SON, **CLR** marche comme sur l'écran de base. Pour effacer un son enregistré : crayon tenu (F8), ou CLR + pad sur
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
| **KEY** (TRK 6) | une voix : son son **joué comme un clavier**, à 8 notes, **comme une nappe** : le son tient tant que la note dure (pad tenu, ou DUREE du pas), puis s'éteint avec RELACHE (ATTAQUE et RELACHE : groupe A). Avec le granulaire (GRAIN, NUAGE) | une note chacun |
| **LOOPER** (TRK 7) | **8 sons, comme la batterie**, un par pad. **Pour enregistrer : tenir le pad et appuyer une fois sur REC**, ou, **REC allumé, toucher un pad vide** (l'écran dit PARLE !). Pendant la lecture, le son commence au temps 1 de la mesure qui suit ; un pas y est posé, avec une DUREE de la longueur du son. **Aucune mesure n'est ajoutée** : on choisit le nombre de mesures comme partout. **Un pas lance le son ; tant que la note dure, il reboucle** (même sur plusieurs mesures, comme le piano), puis s'éteint (RELACHE). Un pad touché brièvement en enregistrant s'arrête au lâcher, tenu il continue. **STOP arrête tout.** **CLR + un pad** le vide. Les pads du bas : **rouge** il enregistre, **jaune** il sonne, **blanc** prêt, **éteint** vide | un son chacun |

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
| **STEP tenu** + un bouton | **règle ce pas seulement** (comme un mouvement enregistré, mais posé à la main) : à l'arrêt ou en lecture, avec ou sans note, sur l'écran de base comme sur le crayon : **tenir un STEP ouvre « CETTE NOTE »**, avec ses 4 réglages sur A-D : **A FORCE, B DUREE, C ROULE (1 à 8), D DUREE ROUL** (batterie, basse, piano, nappe) ou **A FORCE, B DUREE, C DEBUT, D FIN** (les voix). Un petit trait sous le pas le montre. **CLR** pendant qu'on tient le pas efface ses réglages. Taper un pas sans tourner de bouton pose ou ôte la note, comme avant (au lâcher) |
| **PLAY** / **STOP** | lancent et arrêtent la musique. Pendant la lecture, PLAY reste allumé et clignote sur chaque temps, en jaune vif sur le premier de la mesure |
| **FUNC + CLR** / **FUNC + OK** | **annuler** / **refaire** (les 12 derniers changements ; un passage d'enregistrement compte pour un) |
| **REC tenu** | enregistre un son au micro (batterie : sur un pad ; SPLIT, KEY : la voix de la piste) |
| **REC** | allume l'enregistrement (à l'arrêt, il attend PLAY) : ce qu'on joue sur les pads s'inscrit sur les pas, avec **la force de frappe** (elle devient le réglage FORCE de ce pas, sur toutes les pistes) et la **durée** des notes tenues (basse, nappe, piano), et les boutons tournés s'enregistrent (voir plus bas) |
| **F3** (le petit menu) | l'**AIDE** de l'écran affiché ; **FUNC tapé seul** montre ce que FUNC change |
| **F4** (la maison) | les **MORCEAUX** (voir plus bas) |
| **F7** (FX) | **GLOBAL** : les 7 pistes l'une sous l'autre, aucune piste choisie (aucun pad TRK n'est plus vif), et les boutons A-D règlent **le morceau entier** (voir plus bas). **C'est l'écran qui s'ouvre quand on allume ou qu'on charge un morceau** : sur GLOBAL, un pad **TRK** coupe ou remet la piste (**tenu : solo**) et on y reste ; on en sort avec **OK** ou **F7** |
| Sur GLOBAL, les 2 touches sous l'écran | choisissent un des **4 blocs** (la bande en bas de l'écran : plein = actif, creux = coupé, clair = celui qui joue, cadre = celui qu'on touche). **On édite toujours le bloc choisi** : à l'arrêt c'est celui des STEP ; en lecture il se joue à la mesure suivante. Un bloc neuf est **vide**. **OK** active / coupe le bloc, **VALUE appuyé** le copie puis le colle sur un autre. Comme pour les mesures une par une : seuls les blocs actifs se jouent, **à la suite, chacun sur sa vraie longueur** (un bloc d'une mesure ne dure qu'une mesure), puis on recommence au premier. Un seul actif : il tourne en boucle. Les réglages (sons, effets...) sont les mêmes partout : seules les notes et les mouvements changent d'un bloc à l'autre |
| Sur GLOBAL, ou **F7 tenu** + pad **TRK** | **on / off** de la piste ; pad TRK **tenu** : **solo** (F7 tenu montre la vue GLOBAL, avec les pistes éteintes barrées) |
| **F8** (crayon) | l'**INSTRUMENT** de la piste (voir plus bas) |
| **F8 tenu** | les **SONS** enregistrés du morceau |
| **Revenir à l'écran de base** | rappuyer sur la touche qui a ouvert le menu (OK marche aussi sur TOUT LE MORCEAU) |
| **CLR** une fois | efface **la ligne choisie à l'écran** (un son de batterie, ou une note), sur la mesure affichée si la piste en a plusieurs ; pareil avec REC allumé ; un pad tenu + CLR : les notes de ce son |
| **CLR** deux fois vite | efface **toutes les automations** de la piste (les notes restent) |
| **CLR tenu** (presque une seconde) | **remet toute la piste à zéro** : notes, automations et tous les réglages (effets, SON comme HASARD, volume, pan, octave). L'instrument et les sons enregistrés restent. En appuyant, l'écran rappelle les trois : « 1:LIGNE 2:AUTO T:TOUT ». FUNC + CLR annule |
| Gros bouton **VALUE** tourné | le **volume** de la piste choisie (sur GLOBAL : le volume général ; le tempo est sur GLOBAL, groupe C) |
| **FUNC** (F1 maintenu) + **VALUE** | le swing, de 50 (droit) à 75 |

### Les boutons A B C D et leurs groupes

Sur l'écran de base, les boutons **A B C D** règlent la piste en direct : **A ECHO**, **B PAN,
C GRAVE, D AIGU**. Le **volume** de toute la piste, c'est le gros bouton **VALUE**. Un pad de batterie tenu : A
l'ECHO de ce son, B-D son pan et son grave / aigu à lui. **STEP tenu + bouton** règle ce pas seul (A : la FORCE de sa note). **ROULE** répète la note (1 à 8 coups) et **DUREE ROUL** dit sur quelle durée : dans le pas (0) jusqu'à une mesure entière (127). Chaque instrument de batterie a son propre roulement, réglable en direct (STEP tenu : C ROULE, D DUREE ROUL).

**Appuyer sur A, B, C ou D ouvre un groupe de 4 réglages**, qui reste affiché jusqu'à ce qu'on touche une autre
touche (rappuyer sur le même bouton le ferme ; REC, PLAY, STOP, CLR et les STEP marchent avec le groupe ouvert). L'écran
montre alors 4 gros boutons qui tournent, avec la valeur et le nom dessous. **A, B, C ou D tenu** remet son groupe
comme au début (appuyé deux fois vite, l'écran le rappelle). TEMPO, GAMME et NOTE reviennent alors comme au chargement du morceau, pour ne pas perdre la tonalité. Sur
chaque piste, les groupes sont rangés **par thème, toujours au même endroit** : **A COULEUR** (filtre, radio, le timbre),
**B ESPACE** (écho, reverb, ce qui bouge ou se répète), **C NOTE** (hauteur, durée, rythme, force), **D SALE** (disto,
écrase, ce qui salit) :

| Groupe | Batterie | Basse | Piano, nappe | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|
| **A COULEUR** | FILTRE RADIO ENVELOPPE COMPRESSE | FILTRE RADIO TON COMPRESSE | FILTRE RADIO ATTAQUE (piano : BRILLANT) RELACHE | FILTRE RADIO ATTAQUE RELACHE | FILTRE RADIO ATTAQUE RELACHE | FILTRE RADIO ATTAQUE RELACHE |
| **B ESPACE** | **TPS ECHO** REVERB, REV TAILLE REV TON | **TPS ECHO** REVERB WAH BALAYE | **TPS ECHO** REVERB VAGUE (piano : TREMOLO) VITESSE | **TPS ECHO** FLOU BEGAIE HASARD | **TPS ECHO** FLOU GRAIN TAILLE | **TPS ECHO** FLOU BEGAIE **RALENTI** (le bégaiement démarre très vite, presque un ROBOT, et ralentit jusqu'à la fin de la note) |
| **C NOTE** | HAUTEUR DUREE FORCE **PENTE** (des roulements : 0 = tous les coups égaux, négatif = chaque coup plus doux que le précédent, positif = plus fort ; **un pad de batterie tenu** : la pente de ce son seul, sinon tout le kit) | HAUTEUR DUREE FORCE GLISSE | HAUTEUR DUREE ARPEGE SENS | HAUTEUR DUREE FORCE COMPRESSE | HAUTEUR DUREE FORCE COMPRESSE | HAUTEUR DUREE FORCE COMPRESSE |
| **D SALE** | DISTO ECRASE CRUNCH ABIME | DISTO ECRASE GRAS CLAQUE | DISTO ECRASE COMPRESSE FORCE | DISTO ECRASE ROBOT VOIX | DISTO ECRASE NUAGE HAUTEUR | DISTO ECRASE ROBOT **ENVELOPPE** (le creux à chaque répétition de la boucle : 64 comme avant ; plus haut, chaque répétition gonfle puis retombe, un trémolo qui devient un robot avec BEGAIE) |

**TPS ECHO** (groupe B de chaque piste) règle le temps de l'écho, façon dub : c'est le même que sur GLOBAL, partagé par tout le morceau ; la quantité d'écho de la piste reste sur le bouton **A** direct. FUNC + A-D n'existe plus à l'écran de base. **Tenir une note** : à la batterie, A-D poussés montrent seulement ce qui est à ce son (ce qui concerne tout le kit n'y est pas) ; sur un instrument (TRK 2-4), A-D poussés ouvrent les groupes du **son de l'instrument**, qui change selon le moteur (**A COULEUR**, subtil ; **B ESPACE**, le temps : attaque, relâche, mouvement ; **C NOTE**, comme sur la piste ; **D SALE**, ce qui change beaucoup le son) :
  - **basse** : A TON BRILLANCE SUB DETUNE ; B ATTAQUE RELACHE GLISSE BALAYE ; D CLAQUE FORME DISTO RESONANCE ;
  - **piano** : A BRILLANT DURETE DETUNE TON ; B RELACHE ATTAQUE DECLIN VITESSE ; D SENS INHARMONIE BRUIT OCTAVE ;
  - **nappe, cordes, orgue, chœur, vents** : A BRILLANT DETUNE SOUFFLE RESONANCE ; B ATTAQUE RELACHE VITESSE VIBRATO ; D SENS HARMONIQUES PARTIELS OCTAVE.

  À la batterie, un son tenu a aussi les siens : **A** FILTRE TIMBRE (le sinus vers le carré) ENVELOPPE BRUIT (bruit plus sombre ou plus clair), **B** ECHO REVERB VARIATION (chaque coup un peu différent), **D** DISTO. **Tous ces réglages s'enregistrent pas à pas** (comme VOLUME et PAN : STEP tenu + bouton, ou REC en lecture ; CLR efface leurs automations), et un petit repère **auto** s'affiche à côté d'un réglage qui a des pas enregistrés. **Sans tenir de note** : sur le **crayon (F8, INSTRU)** d'une basse, d'un piano ou d'une nappe, toucher un bouton A-D ouvre ces mêmes groupes (A-D poussés pour changer de groupe, les flèches ramènent la liste des instruments) : la séquence continue, aucune note ne sonne en lecture ; à l'arrêt, la note choisie joue un instant à chaque réglage. **Pendant la lecture (REC éteint), un pad d'instrument ne sonne pas** : il choisit seulement la note pour la régler, la séquence continue sans être coupée (la basse non plus). À l'arrêt ou avec REC, il sonne comme avant. À l'arrêt, sur un instrument, la note tenue **se tait après une demi-seconde** (le pad reste tenu pour régler) ; chaque fois qu'on tourne un bouton, elle rejoue un instant (au plus toutes les 0,7 s) pour entendre le changement. Aucun n'est plus fort qu'avant à 0 : chaque réglage à 0 laisse le son comme il était. **Tenir une piste** puis appuyer sur A-D n'ouvre plus le crayon au relâchement, et dans le crayon, rappuyer sur la piste revient d'où l'on vient. Chaque effet est suivi du réglage qui le règle (VITESSE pour VAGUE ou TREMOLO, SENS pour ARPEGE) : à l'écran, les 4 sont rangés comme les boutons (A en haut à gauche, B en haut à droite, C en bas à gauche, D en bas à droite) et **deux réglages qui vont ensemble sont entourés d'un même cadre**. Un réglage gris attend son effet (il ne fait rien tant que l'effet est à 0).

**ARPEGE** joue les notes l'une après l'autre, toujours à la même vitesse (une demi-case) ; plus on le monte, plus il va loin : 1-8 l'accord une fois, puis avec son octave, puis sur deux octaves, puis il monte et redescend, et tout en haut il le fait deux fois.

**FORCE** est la force des notes, comme le toucher des pads : 0 = silence, 16 = moitié, 32 = le plus fort, sur toutes les pistes.

**Copier une mesure** : sur l'écran de base, **appuyer sur le gros bouton VALUE** copie la mesure affichée (« MESURE 1 COPIEE ») ; on va sur une autre mesure (touches sous l'écran, même pleine, ou la page vide après la dernière) et on rappuie sur VALUE : elle est remplacée par la copie (« COLLEE »), avec tout : notes, FORCE, tous les réglages enregistrés sur les pas, pas par ligne. FUNC + CLR annule.

**Batterie** : sa reverb est à elle, plus courte que celle du morceau. REVERB règle combien chaque son y part (son par son, enregistrable sur les pas : on peut l'allumer juste sur un coup) ; REV TAILLE et REV TON règlent sa durée et sa couleur, pour tout le kit. **ENVELOPPE** ferme le filtre pendant que le son s'éteint (son par son). **Pad tenu** + un groupe : ce son seul ; ce qui ne peut régler que tout le kit (COMPRESSE, DISTO, ECRASE, RADIO, ABIME, la reverb) est marqué **KIT**.

**Étirer** (FUNC + ◀ ▶) va de 1 à 32 pas par mesure : au-delà de 16, ce sont des triples croches : **les pas de la mesure suivante prennent le relais** (32 pas sur la durée d'une mesure : les 16 de cette page, puis les 16 de la page d'après ; avec une seule mesure, la ligne recommence).

**Pas par ligne** : une ligne avec moins de pas que la mesure (◀ ▶) tourne toute seule : à 12 pas, elle repart du début tous les 12 pas et se décale du reste d'une mesure à l'autre.

**Octave d'une note** (touches octave) : le carré du pas le montre : une octave plus bas, son haut est coupé ; plus haut, son bas ; deux octaves, coupé davantage. Avec un
groupe ouvert, **CLR** efface ses automations, **CLR tenu** le remet comme au début. Tout s'enregistre par pas avec REC.

Sur **GLOBAL (F7)**, c'est pareil pour le morceau entier (l'écran dit GLOBAL en haut, aucune piste n'est choisie) :
en direct, les réglages du master, **A COMPRESS, B SATURATION, C GRAVE, D AIGU** (VALUE : le volume général).
Poussés, ils font du grain : COMPRESS au-delà de 16 fait « pomper » le mix, SATURATION pousse le son dans une
saturation de bande, avec son propre gain : on l'entend dès qu'on la tourne, et elle passe avant GRAVE et AIGU (pousser le grave ne la fait plus exploser). À 0, rien ne change. **La saturation ne monte jamais le volume** (casque d'enfant) et un coupe-bas
doux, toujours là, enlève l'infra-grave sous 60 Hz (le GRAVE ne fait plus saturer). Les groupes, par les mêmes thèmes :

| Groupe | GLOBAL |
|---|---|
| **A COULEUR** | FILTRE, **DUREE** (toutes les notes : 16 comme écrites, 0 très courtes, 32 deux fois plus longues), **HAUTEUR** (tout le morceau monte ou descend, en demi-tons), **ARPEGE** (toutes les notes de piano et de nappe jouées en arpège, une note seule devient un petit accord) |
| **B ESPACE** | DUB, puis TPS ECHO (le temps de cet écho, 1 à 12 : ils vont ensemble, un cadre les relie), **REV TAILLE** et **REV TON** (la durée et la couleur de la reverb du morceau, qui sert à toutes les pistes sauf la batterie) |
| **C NOTE** | les réglages de base du morceau : TEMPO, SWING, GAMME (son nom), NOTE (DO, RE…) |
| **D SALE** | TRITURE, BEGAIE, **ROBOT** (voix de robot), **TON ROBOT** (la hauteur du robot, à part de son dosage : -64 à 64, 0 comme avant) |

### Jouer une note puis toucher un pas

Quand on joue un pad puis qu'on touche un STEP pour y poser une note, la note garde **la force du toucher** (FORCE) et,
sur la basse, le piano et la nappe, **le temps où le pad a été tenu** (DUREE). Sans note jouée avant sur cette ligne,
le pas prend les réglages de la piste.

### Couper une piste sans la muter (jeu en direct)

**Tenir un TRK puis appuyer sur STOP** : cette piste ne joue plus ses notes enregistrées, mais la lecture continue (la barre avance, les autres pistes jouent, on peut jouer sur les pads et tourner les boutons : un solo). **TRK tenu + PLAY** la remet en route ; **PLAY seul** remet en route toutes les pistes coupées. **Même logique pour une note** : tenir un pad (une ligne de la batterie, une note) puis **STOP** met cette note seule en pause (pointillés sur sa ligne), **pad tenu + PLAY** la relance. Sur GLOBAL (F7), une piste coupée est barrée en pointillés.

### Un pad de voix dans le crayon (SPLIT, KEY, LOOPER)

Sur les trois pistes de voix, **dans le crayon (F8), toucher ou tenir un pad montre tout son son dessiné** (sur l'écran de base, tenir un pad ne l'affiche plus) : **un trait vertical là où il
commence**, et **la partie jouée allumée**. Ses **4 réglages à lui**, sur les boutons : **A VOLUME, B DEBUT, C FIN, D HAUTEUR**
(en demi-tons, en plus de celle de la piste). **DEBUT et FIN sont très fins (256 crans) et s'affichent en secondes.**
**Boutons appuyés : A met le son à l'ENVERS (ou le remet à l'endroit), B remet DEBUT au début, C remet FIN à la fin, D remet HAUTEUR à 0.** Avec REC pendant la lecture, ils s'enregistrent sur les pas. **Pendant qu'on tient le pad, un appui sur REC
enregistre un nouveau son.** Ce qui change selon la piste : sur **SPLIT**, chaque pad est un morceau (8 coupes trouvées
toutes seules aux attaques) ; DEBUT et FIN **déplacent ses bouts** (en secondes, + ou -), les morceaux peuvent se chevaucher ;
sur **KEY**, chaque pad est une note du même son (DEBUT et FIN choisissent la partie jouée) ; sur **LOOPER**, chaque pad a son propre son.
Il n'y a plus de DOUCEUR à régler : l'anti-clic est toujours là.

### Le crayon (F8) et le détail des effets

**F8** (ou un pad TRK tenu) montre **le son de la piste**, pareil partout : une liste où ▲ ▼ avancent un par un et ◀ ▶ sautent d'une famille à l'autre.
- **Batterie** : TRK 1 (tout le kit) = la liste des kits ; un pad touché = la liste de tous les sons de tous les kits pour ce pad (◀ ▶ : le même son dans le kit d'à côté). On entend chaque son en passant.
- **Voix (TRK 5-7)** : en ouvrant la page, **TOUS** est choisi : A-D (VOLUME DEBUT FIN HAUTEUR) règlent **les 8 pads ensemble**. Un pad touché (ou ▲ ▼) n'en choisit qu'un ; le TRK de la piste à nouveau = TOUS.
- **SPLIT** (TRK 5) : tout l'enregistrement, ses 8 coupes en petits traits, le morceau choisi : trait au début et partie allumée. **◀ ▶ déplacent sa coupe**. OK enregistre.
- **KEY** (TRK 6) : la note choisie, ses 4 réglages et son son. OK enregistre.
- **LOOPER** (TRK 7) : sur TOUS, les 8 sons, un par ligne, avec leur forme et leur durée ; un pad (ou ▲ ▼) montre ce son en détail. OK fait écouter.
- **F8 tenu** : tous les sons enregistrés du morceau.
- **TRK 2-4** : la liste de **tous les instruments** (les 6 basses, les 4 pianos, les 8 nappes et vents). ▲ ▼ passent
  de l'un à l'autre, ◀ ▶ sautent à la famille suivante, **OK** le choisit (on l'entend). Les notes restent ; en changeant
  de famille, les réglages reviennent comme au début.

Les effets d'une piste s'appliquent à toute la piste ; sur la batterie, **tenir un pad** en tournant les boutons d'un
groupe règle ce son seul.

| Effet | Ce qu'il fait |
|---|---|
| HAUTEUR | jusqu'à deux octaves plus grave ou plus aiguë |
| ECHO | calé sur le tempo, il rebondit de gauche à droite |
| REVERB ; sur les voix **FLOU** | le son se brouille en un voile |
| FILTRE | 100 ouvert et brillant, 0 sourd |
| DUREE | combien de temps le son résonne ou la note est tenue (LOOPER : TAILLE, la part de la boucle qui tourne) |
| FORCE | de 0 (muet) à 127 (fort) |

FORCE, ECHO, REVERB (FLOU) et les effets vont de **0 (coupé) à 127** (les réglages qui vont dans les deux sens, comme PAN, FILTRE et la HAUTEUR des voix, de **-64 à 64**, avec 0 au milieu ; la HAUTEUR des voix avance par quarts de ton). Tourner vite fait de plus grands pas : 3 crans d'affilée (moins de 0,12 s entre deux) = pas de 2, 7 crans = pas de 4, 15 crans = pas de 8 (sur les réglages jusqu'à 127). Le TEMPO va encore plus vite : 3 crans = 2, 7 crans = 5, 11 crans = 10 BPM par cran. Tourné doucement, tout reste cran par cran.

Les effets de chaque piste, de 0 (rien) à 127 :

| Piste | effet 1 (groupe B) | effet 2 (groupe B) |
|---|---|---|
| Batterie (chaque son) | CRUNCH : son sale, « 8 bits » (ABIME, sur l'écran de la piste, dit à quel point) | ENVELOPPE : le filtre se ferme pendant que le coup s'éteint |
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
| **FUNC + ◀ / ▶** | **étire** la ligne : ses pas s'étalent sur la mesure, de 16 à 1 pas par mesure (12 = ternaire, triolets). **À la batterie, jusqu'à 64 pas par mesure** (chaque mesure, chaque ligne a le sien) : au-delà de 16, la mesure a des **pages de 16 pas** qui se jouent toutes dans la même mesure ; les touches **OCTAVE** (inutiles à la batterie) passent d'une page de 16 pas à la suivante, et les touches sous l'écran changent de mesure. Les autres pistes vont jusqu'à 32 (les 16 pas tournent deux fois). Les pas au-delà de 16 sont gardés dans un fichier à part, `DRUMX.BIN`, à côté du morceau. L'écran dit « ETIRE 12 ». **Laisser appuyer ◀ ou ▶ fait défiler tout seul, de plus en plus vite** (de 1 à 64 sans s'user le doigt) |
| **les 2 boutons sous l'écran** | changent de **mesure** (une page chacune, jusqu'à 4), **même pendant la lecture** : l'écran reste sur la mesure choisie, un point clignotant montre celle qui joue. Une mesure compte dès qu'elle a une note : poser une note sur une page vide allonge la piste jusque-là (à la batterie, la nouvelle mesure est vide ; sur les autres pistes les notes déjà là se répètent dans les nouvelles mesures, et la copie d'une mesure se fait avec VALUE appuyé) ; vider la dernière mesure la raccourcit |
| **les 2 boutons noirs à côté des TRK** | changent l'**octave des pads** (deux octaves plus grave ou plus aiguë) : les notes qu'on joue et qu'on pose ensuite. Les notes déjà posées gardent leur hauteur (l'octave reste sur leur pas, comme un mouvement de HAUTEUR), donc on peut mélanger graves et aiguës dans une même piste |
| **OK** (écran de base) | sur une mesure pas encore jouée : **une mesure vide** en plus (VALUE appuyé y colle la mesure copiée). Sur la dernière mesure : l'enlève |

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
| **F4** (la maison) | ouvre l'écran **MORCEAUX** : 16 cases, une par morceau, **4 banques** (64 morceaux). Les 2 touches sous l'écran passent à la page 2 : les 4 banques en haut (◀ ▶ pour choisir) et la liste des **enregistrements live** (▲▼ pour choisir, **OK** pour l'écouter, **A** pour dire à partir d'où, un pad **TRK5, 6 ou 7** pour charger 6 secondes dans cette voix ; pour TRK7, on tape ensuite un des 8 pads ; **CLR** deux fois efface). Une case pleine a un morceau gardé, la case encadrée est le morceau en cours. Les touches STEP s'allument pareil |
| **STEP 1** à **16** (sur cet écran) | va au morceau choisi. Le morceau qu'on quitte est gardé avant. Une case vide donne un morceau vide, prêt à remplir |
| **Flèches**, puis **OK** | le trait clignotant sous une case se déplace ; OK ouvre ce morceau |
| **FUNC + OK** | **copie** le morceau en cours (sa musique et tous ses sons) dans la case sous le trait. Si elle a déjà un morceau, l'écran demande ENCORE : refaire FUNC + OK pour l'écraser. Pratique pour garder une version avant de la changer |
| **CLR** deux fois vite | efface le morceau sous le trait (sa musique et ses sons). Si c'est celui en cours, il repart vide |
| **REC** (sur cet écran) | **exporte le morceau en WAV** : la musique repart du début et tout ce qu'on entend s'enregistre sur la carte, jusqu'à **STOP** (10 minutes au plus). L'écran montre où le fichier est rangé : **ENAGA/DATA/EASYDAW/EXPORT/M01_01.WAV** (M01 : le morceau 1, puis 01, 02… à chaque export). Stéréo, 48 kHz, 16 bits, à ouvrir sur l'ordinateur |
| **F4** encore | revient à l'écran de base |

**Enregistrer ce qu'on entend (rééchantillonnage)** : **FUNC + REC** arme l'enregistrement (REC clignote), **PLAY** le lance, **STOP** le finit (3 minutes au plus). Le fichier (stéréo) est gardé dans `ENAGA/DATA/EASYDAW/LIVE/R001.WAV`, R002... ; on le retrouve sur la page 2 de F4. Le micro, lui, reste sur **REC tenu**.

Chaque morceau a sa musique **et ses propres sons enregistrés** (batterie et voix). Tant qu'un morceau est complètement vide, PLAY fait entendre un **tic très léger** à chaque temps, pour jouer en rythme ; il s'arrête dès la première note. Le morceau 1 est celui des
versions d'avant : rien n'est perdu. En rallumant, on retrouve le dernier morceau choisi.

### F7 (FX)

**F7 tapé** ouvre GLOBAL, où sont tous les réglages du morceau (voir « Les boutons A B C D
et leurs groupes ») ; un TRK y ouvre les effets de cette piste, F7 encore revient à la piste. **F7 tenu + pad TRK** : on / off de la piste (TRK tenu : solo). Le son
ne sature jamais : un limiteur garde la sortie juste sous le maximum.

### Les sons du morceau (F8 tenu, le crayon)

**F8 tenu** montre les 8 sons de batterie et les 3 voix du morceau : ORIGINE ou MON SON, ENREGISTRE ou VIDE. Les flèches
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
# Le SDK et le compilateur d'Enaga 1.0.0
curl -LO https://github.com/seawaffle/enaga/releases/download/v1.0.0/enaga-sdk-v1.0.0.zip
curl -LO https://github.com/seawaffle/enaga/releases/download/v1.0.0/enaga-toolchain-v1.0.0-linux-x86_64.tar.xz
unzip enaga-sdk-v1.0.0.zip
tar -xf enaga-toolchain-v1.0.0-linux-x86_64.tar.xz -C enaga-sdk-v1.0.0/tools

# Dans ce dépôt
python3 -B enaga-sdk-v1.0.0/tools/host_test.py app     # les tests du son, sur le PC
python3 -B enaga-sdk-v1.0.0/tools/build_app.py app --name EasyDAW   # écrit app/build/APP.ENA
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
