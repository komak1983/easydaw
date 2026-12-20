# EasyDAW

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="L'écran d'ouverture d'EasyDAW : une petite groovebox dessinée, et le nom EASYDAW"></p>

Une groovebox pensée pour les enfants (et le jeu sans prise de tête) sur **Sonicware SmplTrek** avec le firmware [Enaga](https://github.com/seawaffle/enaga) (v1.0.0 ou plus récente). Pas d'arborescence profonde : des pads, des pas, **PLAY**.

- **7 pistes** : batterie (6 kits), trois instrument au choix avec presets réglables (basses, pianos, nappes), plus 3 pistes micro (**SPLIT**, **KEY**, **LOOPER**).
- **Séquenceur** : 1 à 4 mesures, longueurs de pas de 1 a 64 par mesure étirables, automations pas à pas, 64 morceaux sur carte SD (4 banques de 16), annuler / refaire (12 coups). Expoptables en temps réel en .wav (FUNC + REC puis play pour demarrer, puis stop)
- **Sons** : batterie analogique façon années 80 avec résonateurs (toms, claves, triangle, bol...), basses, pianos (dont **GUITARE** en corde pincée, kalimba et marimba en résonateurs), nappes et vents, plus un groupe 8 BITS.
- **Master & effets** : filtre, triture, dub, **pompe** (effet dance sur chaque temps), **peigne** accordé sur la note du morceau, arpégiateur, gammes.

| Séquenceur : batterie | Séquenceur : piano | GLOBAL (F7) |
|---|---|---|
| ![La grille de la batterie en train de jouer : la force en clair ou foncé, les roulements en dents](docs/img/ecran-batterie.png) | ![Le piano : chaque note longue tire un trait jusqu'à sa fin](docs/img/ecran-piano.png) | ![GLOBAL : les 7 pistes et leurs pas, la tête de lecture](docs/img/ecran-home.png) |
| **Effets d'une piste (groupe B)** | **GLOBAL, groupe D : la pompe** | **Choix des sons, par famille** |
| ![Menu PISTE : REVERB, ECHO, FLANGER, LARGEUR sur les boutons A-D](docs/img/ecran-piste.png) | ![GLOBAL D : ARPEGE, TRITURE, POMPE, VIT POMPE](docs/img/ecran-global-pompe.png) | ![Un pad de batterie tenu : les caisses claires de tous les kits](docs/img/ecran-sons.png) |

![Qui fait quoi : la rangée du haut choisit la piste, celle du bas joue, et les touches principales](docs/img/commandes.svg)

---

## Démarrage rapide

1. **Choisir une piste** : rangée du haut (`TRK 1` à `TRK 7`).
2. **Jouer / poser des notes** : 8 pads du bas pour jouer, `STEP 1-16` pour activer ou couper un pas.
3. **Lancer / enregistrer** : `PLAY` pour démarrer, `STOP` pour arrêter, `REC` pour capturer pads et mouvements de boutons.
4. **Explorer le son** : `F8` (crayon) pour l'instrument ou le micro, `F7` (FX) pour la vue globale (`GLOBAL`).

---

## Les 7 pistes
les pistes 2 3 et 4 contiennent n'imorte lequel des trois instruments du logiciel
| Piste | Couleur | Rôle | Particularités |
|---|---|---|---|
| **TRK 1 — BATTERIE** | Rouge | 8 sons / kits | micro possible par pad (PAD + REC)|
| **TRK 2 — BASSES** | Bleu | Synthé basse | 6 sons (`BASSE`, `ACIDE`, `DOUCE`, `PINCEE`, `CONTREBAS`, `TUBA`) et 3 sons 8 bits en fin de liste (`8B CARRE`, `8B ONDE`, `8B ESCALIER`), glide possible |
| **TRK 3 — PIANOS** | Blanc | Percussif / accords | 7 sons (`PIANO`, `RHODES`, `CLAVINET`, `CLOCHES`, `MARIMBA`, `KALIMBA`, `GUITARE`) |
| **TRK 4 — NAPPES** | Vert | Sons tenus / accords | 8 sons (`NAPPE`, `CORDES`, `ORGUE`, `CHOEUR`, `FLUTE`, `CLARINET`, `HAUTBOIS`, `SAXO`) |
| **TRK 5 — VOICE SPLIT** | Violet | Voix découpée | Micro (REC + PAD)(max 6 s), 8 coupes automatiques aux attaques |
| **TRK 6 — VOICE KEY** | Cyan | Voix au clavier | Micro (REC + PAD)(max 6 s)8 notes, granulaire (`GRAIN`, `NUAGE`) |
| **TRK 7 — VOICE LOOPER** | Jaune | 7 boucles micro (16 s) + pad 8 = **CHANSON** (jusqu'à 3 min, jouée en entier) | Micro (REC + PAD) ; un enregistrement de F4 se charge aussi sur un pad ; états couleur : rouge (REC), jaune (joue), blanc (prêt), éteint (vide) |

En haut de l'écran, à côté du tempo, une icône rappelle la piste active (et les vues `HOME` / `F7` reprennent les icônes et numéros `TRK`).

---

## Règles transversales

- **Portée d'un réglage** : un bouton seul agit sur la piste ou le contexte actif. **Tenir une touche** (`pad`, `TRK` ou `STEP`) + tourner un bouton limite l'action à cet élément.
- **Automations** : actives en `REC` pendant la lecture (repère `auto` sur les paramètres animés). Sans `REC`, tourner un bouton efface ses mouvements (`AUTO EFFACEE`).
- **Effacement (`CLR`)** : 1 appui = la ligne active (sur `GLOBAL` : automations des 4 boutons) ; 2 appuis = les automations de la piste (du morceau) ; appui long = les réglages à zéro, les notes restent, après une question (`OK` = oui, autre touche = non). Dans les listes (morceaux, sons, enregistrements), appui long = supprimer, avec la même question. `FUNC + CLR` annule, `FUNC + OK` refait.
- **Mute / Solo** : dans `GLOBAL` (`F7`), toucher `TRK` mute/unmute, tenir `TRK` mute toutes les autres (on les remet une par une). Cela coupe le séquenceur de la piste : les pads jouent toujours. Une piste muette est orange. Un pointillé sous le nom indique qu'une autre piste est coupée ou en solo.
- **Couper une seule note** : pad tenu + `STOP` la met en pause ; pad tenu + `PLAY` la relance ; `PLAY` seul relance tout.

---

## Commandes essentielles

| Touche / geste | Action |
|---|---|
| **8 pads du bas** | Jouent les sons/notes de la track séléctionnée (sur la gamme choisie, pas de fausses notes) |
| **▲ / ▼** | Choisissent le son ou la note de la track sans jouer |
| **STEP 1–16** | Posent ou retirent le son/la note sur le pas |
| **STEP tenu + A–D** | Règle ce pas seul (`FORCE`, `DUREE`, `ROULE`, `DUREE ROUL` ; ou `DEBUT`/`FIN` sur voix). `CLR` efface ses réglages |
| **◀ / ▶** | Longueur de ligne (1 à 16 pas par mesure, bouclant hors mesure, pour polyrythmie) |
| **FUNC + ◀ / ▶** | Étirement de la ligne calé à la mesure (jusqu'à 32 pas, ou 64 sur batterie via `DRUMX.BIN` ; 12/24/48 = ternaire) |
| **2 touches sous l'écran** | Changent de mesure (1 à 4) ; sur `GLOBAL`, sélectionnent l'un des 4 blocs |
| **2 touches noires (OCTAVE)** | Changent l'octave des pads (ou pages de 16 pas sur batterie étendue) |
| **VALUE (rotation)** | Volume de la piste (le volume général = bouton VOLUME de la machine) ; appuyé : réglages de base (ECHO, PAN, GRAVE, AIGU) |
| **F3 / F4 / F7 / F8** | `F3` : aide ; `F4` : morceaux ; `F7` : `GLOBAL` ; `F8` : instrument/micro (`F8` tenu : sons enregistrés) |
| **REC tenu + pad** | Démarre l'enregistrement micro sur la cible choisie

---
## Groupes A, B, C, D

**Hors menu** (aucun groupe ouvert), les 4 boutons règlent la piste en direct : `A` écho, `B` pan, `C` grave, `D` aigu (sur `GLOBAL` : COMPRESS, SATURATION, GRAVE, AIGU).
Ces 4 boutons sont **assignables** : tourne n'importe quel réglage (dans un groupe, par exemple), referme le groupe, puis appuie sur **FUNC + A** (ou B, C, D). Ce bouton règle maintenant ce réglage-là, pour cette piste. Pratique pour garder sous la main le filtre ou l'effet qu'on joue le plus.

**Appuyer** sur A, B, C ou D ouvre son groupe de 4 réglages (le titre dit lequel, par exemple `PISTE A: COULEUR`) ; rappuyer le referme. Tenir le bouton remet le groupe comme au début. Sur TRK 2-4, toucher la piste une fois de plus passe de `PISTE` (le son de la piste) à `SYNTHESE` (l'instrument).

Même réglage = même place partout : A1 FILTRE, A2 RADIO, B1 REVERB (FLOU sur les voix), B2 ECHO, D1 DISTO, D2 ECRASE.

| Groupe | Batterie | Basse (PISTE) | Piano / Nappe (PISTE) | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|
| **A COULEUR** | FILTRE, RADIO, COUPE BAS, RESO COUPE | FILTRE, RADIO, COUPE BAS, RESO COUPE | idem basse | FILTRE, RADIO, ROBOT, VOIX ROBOT | FILTRE, RADIO, NUAGE, HAUT NUAGE | FILTRE, RADIO, ROBOT, ENVEL BEGAIE |
| **B ESPACE** | REVERB, ECHO, REV TAILLE, REV TON | REVERB, ECHO, FLANGER, LARGEUR | idem basse | FLOU, ECHO, BEGAIE, HASARD | FLOU, ECHO, GRAIN, TAILLE GRAIN | FLOU, ECHO, BEGAIE, RALENTI |
| **C NOTE** (TRK 2-4 : MOUVEMENT) | HAUTEUR, DUREE, PENTE ROUL, ENVELOPPE | WAH, BALAYE, ECHO REPET, ECHO TEMPS (écho MIDI) | TREMOLO / VAGUE, VITESSE, ECHO REPET, ECHO TEMPS | HAUTEUR, DUREE, ATTAQUE, RELACHE | HAUTEUR, DUREE, ATTAQUE, RELACHE | HAUTEUR, DUREE, ATTAQUE, RELACHE |
| **D SALE** | DISTO, ECRASE, COMPRESSE, CRUNCH | DISTO, ECRASE, COMPRESSE, GRAS | DISTO, ECRASE, COMPRESSE, LOFI | DISTO, ECRASE, COMPRESSE, CRUNCH | DISTO, ECRASE, COMPRESSE, CRUNCH | DISTO, ECRASE, COMPRESSE, CRUNCH |

Pad de batterie tenu (ce son, comme une boîte à rythmes analogique) : A FILTRE, TIMBRE, CHUTE HAUTEUR, DOSE BRUIT ; B REVERB, ECHO, FLANGER, TEMPS FLANG ; C HAUTEUR, DUREE, PENTE ROUL, ENVELOPPE ; D DISTO, VARIATION, ATTAQUE CLIC, CRUNCH. PENTE ROUL : à gauche, le roulement baisse (decrescendo) ; à droite, il monte (crescendo).

Pistes 2 à 4 : **PISTE** = le son après l'instrument (filtres, effets, envois). **SYNTHESE** (`TRK` touché deux fois) = l'instrument et ses notes :

| Groupe | Basse | Piano | Nappe |
|---|---|---|---|
| **A TIMBRE** | BRILLANT, DETUNE, SUB, SYNC | BRILLANT, DETUNE, DURETE, TON | BRILLANT, DETUNE, DURETE, PARTIELS |
| **B MOUVEMENT** | VIBRATO, OCTAVE, CLAQUE, RESONANCE | VIBRATO, OCTAVE, DECLIN, INHARMONIE | VIBRATO, OCTAVE, RETARD VIB, RESONANCE |
| **C NOTE** | HAUTEUR, DUREE, ATTAQUE, RELACHE | idem | idem |
| **D JEU** (basse : ONDE) | FORME, DISTO OSC, GLISSE, LARGEUR ONDE | ARPEGE, OCTAVE ARP, VIT ARP, BRUIT | ARPEGE, OCTAVE ARP, VIT ARP, BRUIT |

ARPEGE : HAUT, BAS, HAUT-BAS, BAS-HAUT ou HASARD ; il tourne sur les notes tenues ensemble. OCTAVE ARP : 1 à 3 octaves. VIT ARP à 0 = l'accord d'un coup, monté = notes plus espacées (jusqu'à 2 temps). BRUIT : du souffle jusqu'au milieu, puis de la FM. RETARD VIB : le vibrato n'arrive que sur les notes tenues.

Le temps de l'écho se règle seulement sur `GLOBAL` (groupe B). La FORCE se règle à la note (`STEP` tenu).

### GLOBAL (`F7`) — Groupes master

En direct sur `GLOBAL` : `A` COMPRESS, `B` SATURATION, `C` GRAVE, `D` AIGU (coupe-bas doux sous 60 Hz actif en permanence).

| Groupe | Réglages |
|---|---|
| **A COULEUR** | FILTRE, GAMME, NOTE, PEIGNE (filtre en peigne accordé sur NOTE) |
| **B ESPACE** | DUB, TPS ECHO, REV TAILLE, REV TON |
| **C NOTE** | HAUTEUR, DUREE, TEMPO, SWING |
| **D SALE** | ARPEGE, TRITURE, POMPE (tout baisse à chaque temps puis remonte), VIT POMPE (blanche, noire, croche, double) |

---
## Carte détaillée des touches

Pour aller plus loin : chaque touche, en appui court, long et avec FUNC. Les boutons A-D écran par écran sont sur [la carte des encodeurs](docs/carte-encodeurs.html).

![Chaque touche : appui court, appui long, avec FUNC](docs/img/commandes-detail.png)
