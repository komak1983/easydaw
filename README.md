# EasyDAW

Une groovebox très simple pour enfants, sur le **Sonicware SmplTrek** avec le firmware
[Enaga](https://github.com/seawaffle/enaga) (version 0.6.0). Pas de menus : des pads, des pas, PLAY.

---

## Ce qui est fait (étape 1 : la batterie)

- **8 sons de batterie**, fabriqués par le programme (aucun fichier à mettre sur la carte) : BOUM (grosse caisse),
  TCHAK (caisse claire), CLAP, TSS (charleston fermé), TCHHH (charleston ouvert), DOUM (tom grave), TOM (tom aigu),
  DING (cloche).
- **Un séquenceur de 16 pas** : une ligne par son sur l'écran, la tête de lecture qui avance.
- **Un rythme de départ** déjà rempli, pour que PLAY fasse de la musique tout de suite.
- **L'enregistrement en direct** : avec REC, ce qu'on tape sur les pads pendant la lecture s'inscrit sur les pas.
- **Les lumières** : chaque pad a sa couleur et s'allume quand son son joue ; les touches STEP montrent les pas du son
  choisi (vert) et la tête de lecture (rouge).
- **Des tests automatiques** du son : chaque son joue puis s'éteint, les pas tombent pile en rythme.
- **La compilation automatique** sur GitHub à chaque modification (voir plus bas).

### Les commandes sur la machine

| Touche | Ce qu'elle fait |
|---|---|
| Pads **TRK 1** à **TRK 8** | jouent les 8 sons, et choisissent celui qu'on modifie |
| **STEP 1** à **16** | ajoutent ou enlèvent le son choisi sur ce pas |
| **PLAY** / **STOP** | lancent et arrêtent le rythme |
| **REC** | pendant la lecture, ce qu'on joue sur les pads s'enregistre |
| Gros bouton **VALUE** (ou bouton **A**) | le tempo, de 60 à 180 |
| **CLR** | efface tous les pas du son choisi |
| Flèches **HAUT** / **BAS** | choisissent le son sans le jouer |

---

## Essayer sans la machine (dans le navigateur)

Ouvrir la page **[EasyDAW, essai dans le navigateur](https://claude.ai/artifact/RAX5nya9hnfhyRMYGeGB7P)** (dans
Chrome, Edge ou Safari), cliquer **Démarrer**, puis **PLAY**. C'est le vrai programme de l'app qui tourne dans la
page, avec le son, l'écran et les lumières. Au clavier : A Z E R Q S D F pour les pads, Espace pour PLAY/STOP.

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

- `app/` : l'app. `groove.cpp` le moteur (pattern, séquenceur, mixage), `drums.cpp` les sons, `app.cpp` les touches,
  les lumières et l'écran.
- `app/tests/groove.cpp` : les tests du moteur.
- `.github/workflows/build.yml` : tests et compilation à chaque modification. `release.yml` : publication sur la
  page Apps d'Enaga quand on crée un tag `v…` (dépôt public seulement).
- `web/index.html` : la page d'essai dans le navigateur. Elle charge l'app compilée en WebAssembly par
  `tools/web.py` du dépôt d'Enaga (avec Emscripten), et `engine.mjs` / `worklet.mjs` de `website/static/try` d'Enaga.
- [STRATA](https://github.com/Devko/STRATA) (MIT) sert d'inspiration pour la suite.
