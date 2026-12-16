# EasyDAW

Une groovebox très simple pour enfants, sur le **Sonicware SmplTrek** avec le firmware
[Enaga](https://github.com/seawaffle/enaga) (version 0.6.0). Pas de menus : des pads, des pas, PLAY.

## Étape 1 : la piste batterie

Huit sons de batterie fabriqués par le programme (aucun fichier à mettre sur la carte), un séquenceur de 16 pas.

| Touche | Ce qu'elle fait |
|---|---|
| Pads **TRK 1** à **TRK 8** | jouent les 8 sons et choisissent celui qu'on édite : BOUM (grosse caisse), TCHAK (caisse claire), CLAP, TSS (charleston fermé), TCHHH (charleston ouvert), DOUM (tom grave), TOM (tom aigu), DING (cloche) |
| **STEP 1-16** | ajoutent ou enlèvent le son choisi sur ce pas |
| **PLAY** / **STOP** | lancent et arrêtent le rythme (un rythme de départ est déjà là) |
| **REC** | pendant la lecture, ce qu'on joue sur les pads s'enregistre sur les pas |
| Gros bouton **VALUE** (ou bouton **A**) | le tempo, de 60 à 180 |
| **CLR** | efface tous les pas du son choisi |
| **HAUT** / **BAS** | choisissent le son sans le jouer |

L'écran montre le tempo, une ligne par son (le son choisi est en clair) et la tête de lecture. Les pads s'allument
de la couleur de leur son quand il joue.

## Installer sur la carte SD (depuis un Mac)

Pas besoin de compiler : GitHub le fait.

1. Ouvrir l'onglet **Actions** du dépôt, cliquer sur le dernier « Build » réussi (coche verte), et télécharger
   **carte-sd** en bas de la page. (Une fois le code sur `main`, le même fichier est aussi dans la release
   « Dernière version ».)
2. Dézipper : on obtient un dossier `ENAGA/APPS/EASYDAW/APP.ENA`.
3. Copier le dossier `ENAGA` à la racine de la carte SD (le Finder fusionne avec le dossier `ENAGA` déjà présent).
4. Remettre la carte, allumer. **F1 + POWER** ouvre le menu Enaga : choisir EASYDAW, OK.

Le fichier `exemple-groove.wav` dans le même zip est le rythme de départ rendu sur PC, pour écouter sans la machine.

## Pour les développeurs

- `app/` : l'app. `groove.cpp` le moteur (pattern, séquenceur, mixage), `drums.cpp` les sons, `app.cpp` les touches,
  les LEDs et l'écran.
- `app/tests/groove.cpp` : tests du moteur sur PC (`python3 -B <sdk>/tools/host_test.py app`).
- `.github/workflows/build.yml` : tests + compilation à chaque push. `release.yml` : publication sur la page Apps
  d'Enaga lors d'un tag `v*`.
- Les sons sont écrits ici ; [STRATA](https://github.com/Devko/STRATA) (MIT) sert d'inspiration pour la suite.
