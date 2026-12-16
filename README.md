# EasyDAW

Une groovebox très simple pour enfants, sur le **Sonicware SmplTrek** avec le firmware
[Enaga](https://github.com/seawaffle/enaga) (version 0.6.0). Pas de menus : des pads, des pas, PLAY.

---

## Ce qui est fait

**Étape 1 : la batterie**
- **8 sons de batterie**, fabriqués par le programme (aucun fichier à mettre sur la carte) : BOUM (grosse caisse),
  TCHAK (caisse claire), CLAP, TSS (charleston fermé), TCHHH (charleston ouvert), DOUM (tom grave), TOM (tom aigu),
  TOC (rimshot).
- **Un séquenceur de 16 pas** : une ligne par son sur l'écran, la tête de lecture qui avance.
- **Un rythme de départ** déjà rempli, pour que PLAY fasse de la musique tout de suite.
- **L'enregistrement en direct** : avec REC, ce qu'on tape sur les pads pendant la lecture s'inscrit sur les pas.
- **Les lumières** : chaque pad a sa couleur et s'allume quand son son joue ; les touches STEP montrent les pas du son
  choisi (vert) et la tête de lecture (rouge).

**Étape 2 : plusieurs pistes et des réglages**
- **Deux pistes** : BATTERIE et BASSE. Les deux boutons sous l'écran passent de l'une à l'autre ; le nom de la piste
  est en haut à droite de l'écran. Les deux pistes jouent toujours ensemble.
- **La basse** : un son de synthé basse (soustractif). Les 8 pads jouent 8 notes d'une gamme où tout sonne juste
  (do mineur pentatonique : DO, MIB, FA, SOL, SIB, sur deux octaves). Une note par pas au plus ; sur l'écran, les
  notes aiguës sont en haut. Une ligne de basse de départ est déjà là.
- **L'écho** de chaque son ou note (bouton B), calé sur le tempo, qui rebondit de gauche à droite.

**Étape 3 : hauteur, durée, filtre, et leurs mouvements enregistrés**
- **Les mêmes boutons sur toutes les pistes**, pour le son de batterie choisi ou pour la basse : A la **hauteur**
  (une octave plus grave ou plus aiguë), C la **durée** (combien de temps le son résonne, ou combien de temps la note
  de basse est tenue), D le **filtre** (100 = ouvert et brillant, 0 = sourd).
- **Les mouvements s'enregistrent** : avec **REC** allumé pendant la lecture, tourner A, C ou D enregistre la valeur
  sur chaque pas où passe la tête de lecture, et pendant toute la mesure (16 pas) qui suit le dernier mouvement,
  comme si on gardait la main sur le bouton. Ces pas rejouent ensuite ce mouvement. Un petit trait sous la grille
  montre les pas qui ont un mouvement. **CLR** avec REC allumé efface les mouvements du son choisi (ou de la basse).
- **Le glide de la basse** : quand une note est assez longue pour toucher la suivante (durée 5 ou plus), la basse
  glisse jusqu'à la nouvelle note au lieu de sauter. Pareil si on joue un pad en gardant le précédent appuyé.
- **La réverb** de chaque son ou note : **FUNC + bouton B** (maintenir F1 en tournant B).
- **Le swing** passe sur **FUNC + VALUE** (maintenir F1 en tournant le gros bouton), de 50 (droit) à 75.

- **Des tests automatiques** du son : chaque son joue puis s'éteint, les pas tombent pile en rythme, la basse joue la
  bonne note, l'écho et le swing tombent au bon moment, les mouvements et le glide marchent.
- **La compilation automatique** sur GitHub à chaque modification (voir plus bas).

**Étape 4 : ses propres sons, et la musique gardée**
- **Enregistrer un son au micro sur un pad de batterie** : à l'arrêt, sur la piste batterie, appuyer sur **REC**,
  puis sur le pad qui recevra le son, puis faire le son. L'enregistrement démarre tout seul quand le son commence et
  s'arrête tout seul quand il se termine (ou en tapant un pad), 2,5 secondes au plus. Le silence au début et à la fin
  est coupé, le volume est remis à niveau, et le son est gardé sur la carte SD. Le pad joue ensuite ce son, avec la
  hauteur, la durée, le filtre, l'écho et la réverb comme les autres. **REC, CLR, puis un pad** lui rend son son
  d'origine.
- **Le micro** : celui de la machine ne marche qu'avec un casque branché (c'est une règle de la SmplTrek, contre le
  larsen). Sans casque, l'app écoute un micro branché sur **INPUT R**.
- **La musique est gardée sur la carte** (pas, réglages, mouvements, écho, réverb, swing, tempo) à chaque STOP, en
  quittant l'app et toutes les 5 secondes si elle a changé ; on la retrouve en rallumant. Dans la page d'essai du
  navigateur, elle est gardée dans le navigateur (bouton « Repartir de zéro » pour l'oublier).
- **Effacer toute une piste** : **CLR deux fois vite** remet la piste à neuf (pas, hauteur, durée, filtre, écho,
  réverb, mouvements). Les autres pistes et les sons enregistrés ne bougent pas.

**Force (vélocité)** : **FUNC + A** règle la force de chaque son, ou de la basse ou de la voix.

**Tous les réglages s'enregistrent par pas** : hauteur, durée, filtre, force, écho et réverb. Avec REC pendant la
lecture, on tourne le bouton et la valeur se pose sur les pas qui passent.

**Patterns plus longs et longueur de piste**
- **FUNC + STEP n** : le son choisi fait n pas (1 à 16). Sur la batterie, chaque son a sa longueur (un TSS de 5
  pas contre un BOUM de 16, et le rythme se décale à chaque tour) ; la basse et la voix ont une longueur chacune.
- **FUNC + PLAY** : double la piste (sa longueur, ses pas et ses mouvements sont copiés à la suite), jusqu'à 4
  mesures. On modifie ensuite la copie pour faire une variation. Le mieux : on coupe d'abord, puis on double.
- L'écran et les touches STEP montrent une mesure à la fois (les petits traits en haut : la mesure montrée est
  claire). Pendant la lecture, c'est celle qui joue ; à l'arrêt, **FUNC + les boutons sous l'écran** changent de
  mesure.

**Pas par mesure (pour les rythmes ternaires et les polyrythmes)**
- **FUNC + ▲ / ▼** : le son choisi (ou la basse, la voix) joue en 12, 24, 5… pas par mesure au lieu de 16. En 12,
  c'est du ternaire ; en 24, deux fois plus vite. Ses pas s'étalent sur la mesure à l'écran ; **STEP 1 à n** les
  modifient (au-delà de 16 : REC pendant la lecture). L'écran affiche « EN 12 ».
- Ça se combine avec la longueur (FUNC + STEP) et le doublement (FUNC + PLAY).

**Les effets de chaque piste (FUNC + C et FUNC + D)**

| Piste | FUNC + C | FUNC + D |
|---|---|---|
| Batterie (chaque son) | CRUNCH : son sale, « 8 bits » | ROULE : le coup se répète 2 à 4 fois dans le pas |
| Basse | GRAS : saturation | WAH : plus de résonance, filtre qui « parle » |
| Nappe | VAGUE : vibrato lent et large | ARPÈGE : les notes de l'accord l'une après l'autre |
| Piano | TRÉMOLO : le son va de gauche à droite | ARPÈGE : pareil |
| Voix | GRAIN | NUAGE |

De 0 (rien) à 10, et ça s'enregistre par pas. Avec A, B, C, D et FUNC + A, B, C, D, chaque piste a 8 réglages.

**Granulaire sur la voix**
- **FUNC + C : GRAIN** (0 à 10). Le son est joué en petits grains qui se chevauchent et avance plus lentement :
  il s'étire en nappe. **FUNC + D : NUAGE** éparpille les grains (un peu avant, un peu après, un peu faux).
  Les deux s'enregistrent par pas comme le reste.

**Étape 6 : les pistes NAPPE et PIANO**
- **NAPPE** : un son de cordes doux, qui monte lentement. **PIANO** : un piano électrique (façon Rhodes), qui
  sonne plus fort et plus brillant quand on tape fort.
- Les 8 pads jouent 8 notes (la gamme de la basse, plus haut). On peut mettre **plusieurs notes sur le même pas**
  pour faire des accords. Un pad tenu fait durer la note tant qu'on appuie.
- Durée (C) : combien de pas la note tient. Hauteur, filtre, force, écho, réverb et mouvements comme partout.

**Étape 5 : la piste VOIX**
- Troisième piste (bouton sous l'écran). À l'arrêt, **REC** puis parler, chanter ou taper sur quelque chose :
  jusqu'à 6 secondes, l'enregistrement s'arrête tout seul après 1,5 seconde de silence (ou en tapant un pad).
  Le son est gardé sur la carte.
- **OK** change de mode :
  - **DÉCOUPE** : le son est coupé en 8 morceaux, là où chaque bruit commence ; chaque pad joue un morceau. Pour
    faire une piste rythmique.
  - **MÉLODIE** : chaque pad joue le son entier à une note différente (la gamme de la basse). Pour faire une
    mélodie.
- Hauteur, durée, filtre, écho, réverb et mouvements marchent comme sur les autres pistes.

### Les commandes sur la machine

| Touche | Ce qu'elle fait |
|---|---|
| Les deux boutons **sous l'écran** | changent de piste (batterie, basse, nappe, piano, voix) |
| Pads **TRK 1** à **TRK 8** | jouent les 8 sons (ou les 8 notes), et choisissent celui qu'on modifie |
| **STEP 1** à **16** | ajoutent ou enlèvent le son (ou la note) choisi sur ce pas |
| **PLAY** / **STOP** | lancent et arrêtent la musique |
| **REC** | pendant la lecture, ce qu'on joue sur les pads s'enregistre |
| Gros bouton **VALUE** | le tempo, de 60 à 180 |
| **F1 (FUNC)** maintenu + **VALUE** | le swing |
| Bouton **A** | la hauteur (du son de batterie choisi, ou de la basse) |
| Bouton **B** | l'écho du son ou de la note choisi |
| Bouton **C** | la durée |
| Bouton **D** | le filtre |
| **REC** + boutons A, B, C, D, FUNC + A, FUNC + B | pendant la lecture : enregistre les mouvements sur les pas (chaque valeur tournée reste sur ses pas, jusqu'à revenir au pas où on a commencé) |
| **CLR** | efface tous les pas du son ou de la note choisi ; avec REC allumé, efface ses mouvements |
| **FUNC + STEP n** | le son choisi (batterie) ou la piste (basse, voix) fait n pas (1 à 16) |
| **FUNC + PLAY** | double la piste (jusqu'à 4 mesures) |
| **FUNC + C / FUNC + D** | les 2 effets de la piste (voir le tableau) |
| **FUNC + ▲ / ▼** | le son choisi joue en 12, 24, 5… pas par mesure (16 d'habitude) |
| **FUNC** + boutons sous l'écran | à l'arrêt : change la mesure montrée |
| **CLR** deux fois vite | efface toute la piste (pas, réglages, mouvements) |
| **F1 (FUNC)** maintenu + bouton **B** | la réverb du son ou de la note choisi |
| **F1 (FUNC)** maintenu + bouton **A** | la force (vélocité), de 1 doux à 10 fort ; s'enregistre comme les autres |
| **REC** à l'arrêt (batterie), puis un pad | enregistre un son au micro sur ce pad |
| **REC** à l'arrêt (voix) | enregistre la voix (6 secondes au plus) |
| **OK** (voix) | passe de DÉCOUPE à MÉLODIE et inversement |
| Flèches **HAUT** / **BAS** | choisissent le son sans le jouer |

Quand on tourne un bouton, sa valeur s'affiche en bas de l'écran (par exemple « ECHO 4 »).

---

## Essayer sans la machine (dans le navigateur)

Ouvrir la page **[EasyDAW, essai dans le navigateur](https://claude.ai/artifact/RAX5nya9hnfhyRMYGeGB7P)** (dans
Chrome, Edge ou Safari), cliquer **Démarrer**, puis **PLAY**. C'est le vrai programme de l'app qui tourne dans la
page, avec le son, l'écran et les lumières. Au clavier : A Z E R Q S D F pour les pads, Espace pour PLAY/STOP, Tab pour changer de piste, Entrée pour REC.
Le micro ne marche pas dans la page (seulement sur la machine). La musique est gardée dans le navigateur : on la
retrouve en revenant.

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

(Quand le code est sur la branche principale, le même zip est aussi dans **Releases**, à droite de la page du dépôt,
sous « Dernière version » : `easydaw-carte-sd.zip`.)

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

Le zip contient aussi `exemple-groove.wav` : le rythme de départ, pour l'écouter sur le Mac.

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

- `app/` : l'app. `groove.cpp` le moteur (pistes, séquenceur, mixage, écho), `drums.cpp` la batterie, `bass.cpp` la
  basse, `recorder.cpp` l'enregistrement au micro, `storage.cpp` la carte SD, `app.cpp` les touches,
  les lumières et l'écran.
- `app/tests/groove.cpp` : les tests du moteur.
- `.github/workflows/build.yml` : tests et compilation à chaque modification. `release.yml` : publication sur la
  page Apps d'Enaga quand on crée un tag `v…` (dépôt public seulement).
- `web/index.html` : la page d'essai dans le navigateur. Elle charge l'app compilée en WebAssembly par
  `tools/web.py` du dépôt d'Enaga (avec Emscripten), et `engine.mjs` de `website/static/try` d'Enaga.
  `web/worklet.mjs` est celui d'Enaga, avec en plus l'envoi de la musique à la page pour la garder.
- [STRATA](https://github.com/Devko/STRATA) (MIT) sert d'inspiration pour la suite.
