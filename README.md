# EasyDAW

> **Développeurs d'apps SmplTrek / Enaga, lisez ceci d'abord :** [docs/DEVELOPERS.md](docs/DEVELOPERS.md). Sur cette machine, c'est le cache du processeur (256 Ko pour le code et les données) qui limite, pas le calcul. Ce qu'on a appris en supprimant les clics d'EasyDAW, avec la méthode de mesure dans l'émulateur.
>
> **SmplTrek / Enaga app developers, read this first:** [docs/DEVELOPERS.md](docs/DEVELOPERS.md). On this unit the processor's cache (256 KB for code and data) is the limit, not the arithmetic: what we learned removing EasyDAW's clicks, and how to measure it in the emulator.

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW : une groovebox dessinée, et le nom EASYDAW"></p>

Une groovebox **simple à démarrer, profonde à explorer**, pour **Sonicware SmplTrek** avec le firmware [Enaga](https://github.com/seawaffle/enaga) (v1.0.0 ou plus récente).

- **Simple à démarrer** : des pads, des pas, **PLAY**. Un rythme tourne en quelques secondes, sans menu à fouiller.
- **Profonde à explorer** : chaque son est de la synthèse en direct (batterie analogique, basses, pianos, nappes, voix enregistrées au micro), et chaque réglage se modèle à fond et s'enregistre pas à pas. De quoi composer de vrais morceaux.

- **7 pistes** : batterie (6 kits), trois pistes d'instruments interchangeables avec presets réglables (basses, pianos, nappes), plus 3 pistes micro (**SPLIT**, **KEY**, **LOOPER**).
- **Séquenceur** : 1 à 4 mesures, de 1 à 64 pas par mesure, automations pas à pas, 64 morceaux sur carte SD (4 banques de 16), annuler / refaire (12 coups). Export en temps réel en .wav (`FUNC + REC`, puis `PLAY` pour démarrer, `STOP` pour finir).
- **Sons** : batterie analogique façon années 80 avec résonateurs (toms, claves, triangle, bol...), basses, pianos (dont **GUITARE** en corde pincée, kalimba et marimba en résonateurs), nappes et vents, plus un groupe 8 BITS.
- **Master & effets** : filtre, triture, dub, **pompe** (effet dance sur chaque temps), **peigne** accordé sur la note du morceau, **répète** (rejoue un bout du son à la blanche, la noire… jusqu'au glitch), gammes.

| Séquenceur : batterie | Séquenceur : piano | GLOBAL (F7) |
|---|---|---|
| ![La grille de la batterie en train de jouer : la force en clair ou foncé, les roulements en dents](docs/img/ecran-batterie.png) | ![Le piano : chaque note longue tire un trait jusqu'à sa fin](docs/img/ecran-piano.png) | ![GLOBAL : les 7 pistes et leurs pas, la tête de lecture](docs/img/ecran-home.png) |
| **Effets d'une piste (groupe B)** | **GLOBAL, groupe D : la pompe** | **Choix des sons, par famille** |
| ![Menu PISTE : REVERB, DELAI, FLANGER, LARGEUR sur les boutons A-D](docs/img/ecran-piste.png) | ![GLOBAL D : REPETE, TRITURE, POMPE, VIT POMPE](docs/img/ecran-global-pompe.png) | ![Un pad de batterie tenu : les caisses claires de tous les kits](docs/img/ecran-sons.png) |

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
5. **Changer de son** : `F8` (crayon) ouvre la liste des sons de la piste ; `▲ / ▼` pour choisir, `OK` pour garder. Un nouvel instrument arrive avec ses propres réglages (menu `SYNTHESE`) ; les notes et les effets de la piste restent.
6. **Enregistrer ce qu'on joue** : `REC` puis `PLAY` ; les pads et les boutons tournés sont gardés dans le morceau.
7. **Tout le morceau** : `F7` ouvre `GLOBAL` (les 7 pistes, couper une piste, effets du morceau). `F3` montre l'aide de l'écran où l'on est.

---

## Les 7 pistes
**Les pistes 2, 3 et 4 sont interchangeables** : chacune peut jouer n'importe quel son de basse, de piano ou de nappe. Au départ elles sont chargées en basse, piano et nappe ; pour changer, choisir la piste puis `F8` : la liste contient tous les sons des trois instruments.

| Piste | Couleur | Rôle | Particularités |
|---|---|---|---|
| **TRK 1 — BATTERIE** | Rouge | 8 sons, 6 kits (`F8`) | chaque pad peut prendre un son du micro (`REC` tenu, puis toucher le pad) |
| **TRK 2 — BASSES** | Bleu | Synthé basse (au départ) | 6 sons (`BASSE`, `ACIDE`, `DOUCE`, `PINCEE`, `CONTREBAS`, `TUBA`) et 3 sons 8 bits en fin de liste (`8B CARRE`, `8B ONDE`, `8B ESCALIER`), glide possible |
| **TRK 3 — PIANOS** | Blanc | Percussif / accords (au départ) | 7 sons (`PIANO`, `RHODES`, `CLAVINET`, `CLOCHES`, `MARIMBA`, `KALIMBA`, `GUITARE`) |
| **TRK 4 — NAPPES** | Vert | Sons tenus / accords (au départ) | 8 sons (`NAPPE`, `CORDES`, `ORGUE`, `CHOEUR`, `FLUTE`, `CLARINET`, `HAUTBOIS`, `SAXO`) |
| **TRK 5 — VOICE SPLIT** | Violet | Voix découpée | Micro (pad tenu + `REC`, max 6 s), 8 coupes automatiques aux attaques |
| **TRK 6 — VOICE KEY** | Cyan | Voix au clavier | Micro (pad tenu + `REC`, max 6 s), 8 notes, granulaire (`GRAIN`, `NUAGE`) |
| **TRK 7 — VOICE LOOPER** | Jaune | 7 boucles micro (16 s) + pad 8 = **CHANSON** (jusqu'à 3 min, jouée en entier) | Micro (pad tenu + `REC`) ; un enregistrement de F4 se charge aussi sur un pad ; états couleur : rouge (REC), jaune (joue), blanc (prêt), éteint (vide) |

En haut de l'écran, à côté du tempo, une icône rappelle la piste active.

---

## Règles transversales

- **Portée d'un réglage** : un bouton seul agit sur la piste ou le contexte actif. **Tenir un `STEP`** + tourner un bouton = régler ce pas seulement. Sur la batterie, **tenir un pad** + tourner = régler ce son seulement.
- **Automations** : actives en `REC` pendant la lecture (repère `auto` sur les paramètres animés). Sans `REC`, tourner un bouton efface ses mouvements (`AUTO EFFACEE`).
- **Effacement (`CLR`)** : 1 appui = la ligne active (sur `GLOBAL` : automations des 4 boutons) ; 2 appuis = les automations de la piste (du morceau) ; appui long = toutes les notes de la mesure affichée (toutes les lignes), après une question (`OK` = oui, autre touche = non). Les réglages se remettent groupe par groupe : `A`-`D` tenu. Dans les listes (morceaux, sons, enregistrements), appui long = supprimer, avec la même question. `FUNC + CLR` annule, `FUNC + OK` refait.
- **Mute / Solo** : dans `GLOBAL` (`F7`), toucher `TRK` mute/unmute, tenir `TRK` = SOLO : on n'entend plus que celle-là, même si elle était muette (la tenir encore, ou toucher un `TRK`, arrête le solo et on retrouve les mutes d'avant). Mute et solo se jouent en direct : ils ne s'enregistrent pas. Cela coupe le séquenceur de la piste : les pads jouent toujours. Une piste muette est orange. Un pointillé sous le nom indique qu'une autre piste est coupée ou en solo.
- **Couper une seule note** : pad tenu + `STOP` la met en pause ; pad tenu + `PLAY` la relance ; `PLAY` seul relance tout.

---

## Commandes essentielles

| Touche / geste | Action |
|---|---|
| **8 pads du bas** | Jouent les sons/notes de la piste choisie (sur la gamme choisie, pas de fausses notes). Un pad s'allume fort au début de la note et reste allumé tant qu'elle sonne. « ARP » en bas de l'écran : l'arpège est allumé, une note tenue se répète |
| **▲ / ▼** | Choisissent la ligne (le son ou la note) sans jouer |
| **STEP 1–16** | Posent ou retirent le son/la note sur le pas |
| **STEP tenu + A–D** | Règle ce pas seul (`FORCE`, `DUREE`, `HAUTEUR`, `ROULE`, `DUREE ROUL` ; ou `DEBUT`/`FIN` sur voix). `CLR` efface ses réglages |
| **HAUTEUR / DUREE / FORCE de piste** | Agissent sur toutes les notes sans les effacer : chaque note garde sa hauteur, sa durée et sa force (enregistrées avec elle). `HAUTEUR` transpose, `DUREE` multiplie les durées (0 = telles quelles, -8 = moitié, +8 = double), `FORCE` règle le niveau. Ces trois boutons ne s'enregistrent pas en automation |
| **◀ / ▶** | Nombre de pas de la ligne dans la mesure (1 à 16 ; une ligne plus courte tourne en boucle : polyrythmie) |
| **FUNC + ◀ / ▶** | Étirement de la ligne calé à la mesure (jusqu'à 32 pas, 64 sur la batterie ; 12 = ternaire) |
| **FUNC + ▲ / FUNC + ▼** | Copier / coller : `FUNC + ▲` copie la mesure affichée, `FUNC + ▼` la colle sur une autre mesure de la piste. Sur `GLOBAL`, pareil avec les blocs |
| **2 touches sous l'écran** | Changent de mesure (1 à 4) ; sur `GLOBAL`, choisissent l'un des 4 blocs |
| **OK** | Sur la page vide après la dernière mesure : ajoute une mesure ; sur la dernière : l'enlève |
| **TRK** | Choisit la piste ; sur TRK 2-4, la toucher encore passe du menu `PISTE` au menu `SYNTHESE` |
| **2 touches noires (OCTAVE)** | Changent l'octave des pads ; batterie : les pas 17 à 64 d'une ligne étirée |
| **VALUE (rotation)** | Volume de la piste (le volume général = bouton VOLUME de la machine ; sur `GLOBAL`, VALUE ne fait rien) ; appuyé : réglages de base (DELAI, PAN, GRAVE, AIGU) |
| **F3 / F4 / F7 / F8** | `F3` : aide de l'écran ; `F4` : morceaux ; `F7` : `GLOBAL` ; `F8` : le son de la piste (`F8` tenu : sons enregistrés) |
| **FUNC (F1)** | Tenu : raccourcis cachés ; touché seul : leur aide à l'écran |
| **REC** | Enregistre les pads et boutons ; tenu : micro (batterie : puis toucher le pad ; voix : pad tenu + `REC`) |
| **FUNC + REC** | Prêt à enregistrer la sortie en WAV : `PLAY` lance, `STOP` finit |

---
## Groupes A, B, C, D

**Hors menu** (aucun groupe ouvert), les 4 boutons règlent la piste en direct : `A` DELAI, `B` pan, `C` grave, `D` aigu (sur `GLOBAL` : COMPRESS, SATURATION, GRAVE, AIGU).
Ces 4 boutons sont **assignables** : tourne n'importe quel réglage (dans un groupe, par exemple), referme le groupe, puis appuie sur **FUNC + A** (ou B, C, D). Ce bouton règle maintenant ce réglage-là, pour cette piste. Pratique pour garder sous la main le filtre ou l'effet qu'on joue le plus. Pour remettre le bouton comme avant : **FUNC + ce bouton tenu** (A, B, C ou D).

**Appuyer** sur A, B, C ou D ouvre son groupe de 4 réglages (le titre dit lequel, par exemple `PISTE A: COULEUR`) ; rappuyer le referme. Tenir le bouton remet le groupe comme au début. Sur TRK 2-4, toucher la piste une fois de plus passe de `PISTE` (le son de la piste) à `SYNTHESE` (l'instrument).

Même réglage = même place partout : A1 FILTRE, A2 RADIO (pistes 2-4 : ENVELOPPE du filtre), B1 REVERB (FLOU sur les voix), B2 DELAI, D1 DISTO, D2 ECRASE. `DELAI` envoie le son de la piste dans le délai du morceau (son temps : GLOBAL, `TPS DELAI`, de 1 à 12 PAS ; un pas = une double croche). `ECHO REPET` et `ECHO TEMPS` (pistes 2 à 4) rejouent les notes elles-mêmes : combien de fois (1 à 8 FOIS, OFF) et tous les combien (1 à 16 PAS). Ces réglages à quelques choix (ECHO REPET, ECHO TEMPS, TYPE, ARPEGE, OCTAVE ARP, REPETE, VIT POMPE) avancent d'un choix à chaque cran.

Pistes 2 à 4, groupe A = `FILTRE` : un vrai filtre analogique, rond et chaud, après l'instrument. `FREQUENCE` = où il coupe (il suit aussi un peu la note), `ENVELOPPE` = curseur au centre : à droite chaque note ouvre le filtre puis il se referme, à gauche l'inverse, `TYPE` = LP (coupe les aigus), BP (garde le milieu) ou HP (coupe les graves), chacun en 12 dB (doux) ou 24 dB (raide), `RESO` = le pic qui chante à la fréquence (de 0 à 100 ; au-dessus de 100 il sature et chante tout seul, sans devenir plus fort). Basse, groupe C : `WAH` = chaque note ouvre un filtre qui chante puis il descend (`BALAYE` = en combien de temps), sur toutes les basses, 8 bits compris.

| Groupe | Batterie | Basse (PISTE) | Piano / Nappe (PISTE) | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|
| **A COULEUR** | FILTRE, RADIO, COUPE BAS, RESO COUPE | (titre FILTRE) FREQUENCE, ENVELOPPE, TYPE, RESO | idem basse | FILTRE, RADIO, ROBOT, VOIX ROBOT | FILTRE, RADIO, NUAGE, HAUT NUAGE | FILTRE, RADIO, ROBOT, ENVEL BEGAIE |
| **B ESPACE** | REVERB, DELAI, REV TAILLE, REV TON | REVERB, DELAI, FLANGER, LARGEUR | idem basse | FLOU, DELAI, BEGAIE, HASARD | FLOU, DELAI, GRAIN, TAILLE GRAIN | FLOU, DELAI, BEGAIE, RALENTI |
| **C NOTE** (TRK 2-4 : MOUVEMENT) | HAUTEUR, DUREE, PENTE ROUL, ENVELOPPE | WAH, BALAYE, ECHO REPET, ECHO TEMPS (écho MIDI) | TREMOLO / VAGUE, VITESSE, ECHO REPET, ECHO TEMPS | HAUTEUR, DUREE, ATTAQUE, RELACHE | HAUTEUR, DUREE, ATTAQUE, RELACHE | HAUTEUR, DUREE, ATTAQUE, RELACHE |
| **D SALE** | DISTO, ECRASE, COMPRESSE, CRUNCH | DISTO, ECRASE, COMPRESSE, GRAS | DISTO, ECRASE, COMPRESSE, LOFI | DISTO, ECRASE, COMPRESSE, CRUNCH | DISTO, ECRASE, COMPRESSE, CRUNCH | DISTO, ECRASE, COMPRESSE, CRUNCH |

Pad de batterie tenu (ce son, comme une boîte à rythmes analogique) : A FILTRE, TIMBRE, CHUTE HAUTEUR, DOSE BRUIT ; B REVERB, DELAI, FLANGER, TEMPS FLANG ; C HAUTEUR, DUREE, PENTE ROUL, ENVELOPPE ; D DISTO, VARIATION, ATTAQUE CLIC, CRUNCH. PENTE ROUL : à gauche, le roulement baisse (decrescendo) ; à droite, il monte (crescendo).

Pistes 2 à 4 : **PISTE** = le son après l'instrument (filtres, effets, envois). **SYNTHESE** (`TRK` touché deux fois) = l'instrument et ses notes :

| Groupe | Basse | Piano | Nappe |
|---|---|---|---|
| **A TIMBRE** | BRILLANT, DETUNE, SUB, SYNC | BRILLANT, DETUNE, SUB, TON | BRILLANT, DETUNE, SUB, PARTIELS |
| **B MOUVEMENT** | VIBRATO, OCTAVE, CLAQUE, RESONANCE | VIBRATO, OCTAVE, DECLIN, INHARMONIE | VIBRATO, OCTAVE, RETARD VIB, RESONANCE |
| **C NOTE** | HAUTEUR, DUREE, ATTAQUE, RELACHE | idem | idem |
| **D JEU** (basse : ONDE) | FORME, DISTO OSC, GLISSE, LARGEUR ONDE | ARPEGE, OCTAVE ARP, VIT ARP, DURETE | ARPEGE, OCTAVE ARP, VIT ARP, DURETE |

ARPEGE : OFF (tout en bas = pas d'arpège), HAUT, BAS, HAUT-BAS, BAS-HAUT ou HASARD ; il tourne sur toutes les notes allumées (pads tenus et notes des pas encore en cours). OCTAVE ARP : 1 à 3 octaves. Ces deux boutons sautent d'un choix à l'autre à chaque cran. VIT ARP à 0 = pas d'arpège non plus, les notes sonnent ensemble (l'accord d'un coup) ; juste au-dessus = lent (2 temps entre les notes), plus on monte, plus c'est rapide. SUB (comme sur la basse, même place) : ajoute sous chaque note la même note une octave plus bas (son plus épais ; OCTAVE, lui, monte d'une octave avec du grain). RETARD VIB : le vibrato n'arrive que sur les notes tenues.

Le temps du DELAI (`TPS DELAI`) se règle seulement sur `GLOBAL` (groupe B). La FORCE se règle à la note (`STEP` tenu).

### GLOBAL (`F7`) — Groupes master

En direct sur `GLOBAL` : `A` COMPRESS, `B` SATURATION, `C` GRAVE, `D` AIGU (coupe-bas doux sous 60 Hz actif en permanence).

| Groupe | Réglages |
|---|---|
| **A COULEUR** | FILTRE, GAMME, NOTE, PEIGNE (filtre en peigne accordé sur NOTE ; à fond vers 80, au-delà les basses du morceau reviennent, toutes à 127) |
| **B ESPACE** | DUB (un écho de cassette sur tout le morceau, à part : plus on monte, plus il est long et répète), TPS DELAI (le temps du DELAI des pistes, de 1 à 12 pas), REV TAILLE, REV TON (la réverbe des pistes) |
| **C NOTE** | HAUTEUR, DUREE, TEMPO, SWING |
| **D SALE** | REPETE (à chaque temps, le début du son est rejoué en boucle : OFF, blanche, noire, croche, double, puis 1/32 et 1/64 pour un effet glitch), TRITURE, POMPE (tout baisse à chaque temps puis remonte), VIT POMPE (blanche, noire, croche, double) |

---
## Carte détaillée des touches

Pour aller plus loin : chaque touche, en appui court, long et avec FUNC. Les boutons A-D écran par écran sont sur [la carte des encodeurs](docs/carte-encodeurs.html).

![Chaque touche : appui court, appui long, avec FUNC](docs/img/commandes-detail.png)
