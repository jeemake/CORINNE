# Papier en mouvement

Moteur C++17 pour créer une boucle silencieuse en 1920 × 1080 à 30 images par seconde. Le titre reste visible pendant que des extraits manuscrits apparaissent ligne par ligne. Des pétales de papier plié sont projetés en perspective sur le fond, avec un ombrage calculé par facette. Le film sort en MP4 H.264 High 4.1, BT.709, 4:2:0.

## Essai local

Sous Linux, prévoir Bash, Make, un compilateur C++17 et FFmpeg avec libx264 et ffprobe. La démo et le test utilisent aussi ImageMagick 7 et DejaVu Serif Italic.

```sh
make test
make demo
```

Le test vérifie le raccord exact sur une période, la présence du mouvement, les dimensions, le format, la cadence, le nombre d’images et le décodage complet. Il vérifie également le rejet d’un fond tronqué et d’une durée trop courte. La démonstration produit un dossier neuf `demo` et un fichier `demo.mp4`. Déplacer les sorties existantes avant de relancer la démonstration.

## Production

Placer les ressources locales hors du dépôt. Les chemins passés au script sont absolus ou relatifs au dossier du moteur. Le script refuse d’écraser une sortie existante.

```sh
make film
bash render.sh ../assets 105 ../projection.mp4
ffprobe -v error -show_streams ../projection.mp4
```

Pour contrôler une image précise, ajouter son numéro en partant de zéro. Le programme émet des pixels RGB24 sur sa sortie standard.

```sh
./film ../assets 105 120 | magick -size 1920x1080 -depth 8 rgb:- frame.png
```

Par défaut, le moteur répartit la durée à parts égales entre les pages, avec un minimum de six secondes par page.

Pour donner plus de temps aux textes longs, ajouter un fichier facultatif `timing` à côté de `story`. Inscrire un nombre entier d’images par page, dans le même ordre. Chaque valeur doit atteindre au moins 180 images. La somme doit être égale à la durée demandée en secondes multipliée par 30. Par exemple, pour une boucle de 16 secondes sur deux pages, utiliser 210 puis 270 sur deux lignes. Ce mode ajuste aussi le tracé pour maintenir le texte complet au moins 2,7 secondes avant le fondu, signature comprise dans ce temps de lecture.

L’écriture ralentit là où les traits sont denses. La signature se trace ensuite. La dernière transition se termine à la première image de la période suivante. Pour la projection, activer la répétition du fichier dans le lecteur et désactiver l’affichage du nom du fichier.

## Ressources

Le dossier contient un fichier UTF-8 `story` sans en-tête et les rasters auxquels il fait référence. Les champs sont séparés par des espaces et les chemins locaux ne comportent aucun espace. Une ligne représente une page.

```text
leaf.rgb 1340 1340 24394B 9D3437 FBE3C1 0.2 sign.pgm line1.pgm
wind.rgb 530 530 223631 A3363C A6D2CB 0.4 - line2.pgm
```

| Champ | Description |
|---|---|
| 1 | Fond RGB24 brut 1920 × 1080, sans en-tête |
| 2, 3 | Abscisses du centre du texte et de la marque, en pixels |
| 4 à 6 | Couleurs RRGGBB de l’encre, de la signature et du papier |
| 7 | Intensité de la teinte de 0 à 1, appliquée surtout aux tons clairs |
| 8 | Masque de signature ou tiret pour une page non signée |
| 9 et suivants | Un masque par ligne, dans l’ordre de lecture |

Les masques PGM sont des fichiers P5 à 8 bits sans commentaire, avec un fond noir transparent et des traits blancs opaques. Le bloc de lignes dispose de 470 pixels en hauteur, en comptant huit pixels supplémentaires par ligne. Une signature mesure au plus 480 × 146 pixels. Le titre commun `title.pgm` mesure au plus 820 × 210 pixels et le trait `stroke.pgm` au plus 340 × 50 pixels. La marque `logo.rgb` est une image RGB24 de 188 × 53 pixels sur noir. Le blanc prend la couleur de l’encre et les accents verts conservent une teinte verte. Consulter `demo.sh` pour les commandes de préparation des fichiers.

Les sorties, les médias, les manifestes de production et les caches sont exclus du dépôt par défaut. Utiliser uniquement des fichiers locaux de confiance.
