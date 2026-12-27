# Architecture

## Objectif

Unlimiter Editor Plus est une DLL Windows 32 bits qui ajoute des outils à l'éditeur de TrackMania United Forever lorsqu'elle est chargée avec TMUnlimiter.

Le projet ajoute :

- Le mode Terraform
- Le mode Oversize
- Les opérations Copier, Couper, Coller, Tourner, Monter/Descendre, Sélectionner tout et Supprimer
- Un fond derrière le panneau de blocs
- La journalisation de débogage et le traçage facultatif des fonctions

Il s'agit d'une modification native en processus. Elle lit les objets du jeu en mémoire, appelle certaines fonctions du jeu et remplace deux entrées de sa table de méthodes.

## Chargement et compatibilité

Le point d'entrée est `DllMain()` dans `src/editor_plus.cpp`.

Lors du chargement du processus, la DLL :

1. Crée ou tronque `UnlimiterEditorPlus.log` à côté de la DLL.
2. Détermine le déplacement ASLR relatif à l'adresse de chargement prévue.
3. Lit éventuellement `debug: 1` dans `description.yaml` et active le traçage des fonctions.
4. Recherche et valide le module TMUnlimiter chargé.
5. Vérifie les octets connus des fonctions du jeu et des emplacements de la table de méthodes.
6. Crée les points d'entrée de substitution de la table de méthodes de l'éditeur.
7. Enregistre un gestionnaire d'exceptions.

### Déplacement ASLR relatif

ASLR signifie *Address Space Layout Randomization* (randomisation de la disposition de l'espace d'adressage). À chaque lancement, Windows peut charger le jeu à une adresse différente de celle prévue dans les pointeurs compilés du module.

Le **déplacement ASLR relatif** est la différence entre l'adresse réelle de chargement du jeu et son adresse de chargement attendue. La DLL l'utilise pour convertir des adresses internes fixes en adresses réellement utilisées dans le processus. Elle ajoute notamment ce décalage aux adresses attendues au moyen d'une opération équivalente à :

```text
adresse réelle = adresse attendue + déplacement ASLR relatif
```

Ce déplacement est donc une **distance relative** entre deux emplacements de module, et non une adresse absolue. Si les adresses ou signatures du jeu ne correspondent pas à celles attendues, la DLL refuse de poursuivre afin d'éviter toute modification basée sur une estimation incorrecte.

Le projet prend en charge TMUnlimiter 2.0 et les versions ultérieures. `src/host.h` localise dynamiquement les fonctionnalités propres à l'hôte, tandis que les offsets fixes du jeu sont vérifiés avant toute utilisation. Si l'hôte ou la disposition du jeu ne correspond pas, la DLL se désactive plutôt que de continuer avec des adresses supposées.

La couche de compatibilité Windows de `src/compat.h` fournit la gestion des exceptions et les fonctions d'aide liées aux conventions d'appel, pour les compilations Microsoft C++ et MinGW-w64.

## Injection et boucle d'événements

TMLoader charge la DLL. L'export `EditorPlusExport` sert au mécanisme de chargement/importation et au test de chargement de base.

L'entrée de la table de méthodes liée à la souris est remplacée par `MouseStub`. Cette fonction conserve les registres CPU, appelle `OnMouse()`, restaure les registres, puis saute vers la fonction souris originale.

`OnMouse()` capture :

- Les coordonnées du curseur
- L'état de placement du bouton gauche
- L'état de rotation du bouton droit
- L'entrée de la molette
- Les changements de hauteur
- L'état du déplacement Alt/vue

Elle enregistre les événements afin qu'ils soient traités hors du code d'événements du jeu. La fonction de rappel `OnTimer()` s'exécute environ toutes les 15 ms et :

- Détecte si l'éditeur a été fermé.
- Crée ou actualise le panneau personnalisé.
- Met à jour l'état Oversize et le fondu des icônes de blocs.
- Traite les actions du mode Copier.
- Traite les clics sur les boutons Terraform et Oversize.

Un seul rappel du minuteur est traité à la fois. Cela limite la réentrée autour des objets du jeu et des opérations de chargement.

## Modules sources principaux

| Module | Responsabilité |
|---|---|
| `src/editor_plus.cpp` | Point d'entrée de la DLL, vérifications de compatibilité, hooks de la table de méthodes, stub souris, minuteur et gestion des exceptions |
| `src/game.h` | Offsets des champs en mémoire du jeu, déclarations de fonctions, fonctions d'aide mémoire, journalisation et vérification des signatures de code |
| `src/host.h` | Détection de TMUnlimiter, découverte de version, accès aux classes de l'hôte et découverte de la fonction de reconstruction |
| `src/panel.h` | Fond personnalisé du panneau et boutons de l'éditeur |
| `src/terrain.h` | Calcul du glisser-déposer Terraform, chaînes de terrain, vérifications de validité et application des zones |
| `src/oversize.h` | Gestion du curseur Vanilla/Oversize et fondu des icônes |
| `src/copy.h` | État du mode Copier, saisie souris, sélection, actions des outils et mise à jour des images |
| `src/copy_clip.h` | Capture de la piste et conversion des blocs placés en éléments copiés et tuiles |
| `src/copy_mark.h` | Aperçus bleus de la sélection et aperçus rouges des placements invalides |
| `src/copy_panel.h` | Panneau de contrôle du mode Copier et messages d'état |
| `src/copy_paste.h` | Planification du placement, collage, coupe, suppression, intégration de l'annulation et restauration du terrain |

## Interface utilisateur

Le cadre existant du panneau de blocs est localisé à partir des champs UI de l'objet éditeur. Le module complémentaire ajoute ses contrôles à ce cadre à des positions fixes correspondant aux captures d'écran.

Le panneau normal des blocs reçoit un contrôle de fond placé derrière les icônes. Ce fond capture les clics effectués à côté d'une icône qui autrement traverseraient jusqu'à la piste.

Trois boutons sont créés à côté du bulldozer :

- Terraform
- Oversize
- Copier

En mode Copier, le panneau de blocs est remplacé par un panneau d'outils contenant les commandes de sélection, copie, coupe, collage, rotation et suppression.

Les contrôles personnalisés utilisent les objets du jeu pour les icônes, la disposition, les bitmap et les commandes souris. Ils suivent ainsi le modèle existant de mise à l'échelle et de rendu de l'interface.

## Mode Terraform

Le mode Terraform remplace l'appel normal `PlaceArea` uniquement pour les placements de terrain.

L'implémentation :

1. Résout le bloc ou la bordure sélectionné vers une zone de terrain.
2. Lit les coordonnées de début et de fin du glisser-déposer dans l'éditeur.
3. Normalise toutes les colonnes de terrain dans une représentation commune en chaînes.
4. Convertit la colonne de départ à la hauteur et au type de terrain voulus.
5. Vérifie chaque tuile et toutes les tuiles voisines.
6. Ignore les tuiles invalides.
7. Applique les rectangles valides via la fonction de zone de terrain du jeu.

L'objet temporaire de l'outil de terrain contient la disposition mémoire attendue par le code de terrain du jeu. L'implémentation préserve aussi les tableaux de terrain et les objets d'historique du jeu, puis les restaure.

L'opération reste intégrée à l'aperçu, aux sons et au comportement d'annulation normaux.

## Mode Oversize

Le mode Oversize est disponible uniquement pour les pistes marquées comme Vanilla. Les pistes TMUnlimiter prennent déjà en charge des tailles étendues.

Lorsqu'il est désactivé pour une piste Vanilla, le curseur est limité aux dimensions de la piste en tenant compte de la largeur, de la hauteur et de la profondeur du bloc.

Lorsqu'il est activé :

1. Le curseur peut se déplacer dans la limite TMUnlimiter de 256 × 256 × 256.
2. Le module complémentaire détermine quels types de blocs peuvent exister hors de la zone normale de la piste.
3. Il charge et vérifie progressivement les articles de blocs par petits lots.
4. Il applique un fondu aux matériaux des icônes des dossiers ou des blocs qui ne peuvent pas être placés à l'extérieur.

Un bloc peut être autorisé à l'extérieur uniquement lorsqu'il utilise sa version au sol et ne possède pas de version aérienne distincte. La vérification se base sur l'objet chargé du bloc dans le jeu, et non sur une liste statique.

## Mode Copier

Le mode Copier n'utilise aucun format de fichier externe. Il crée un instantané de piste en mémoire à l'aide des mêmes objets de sauvegarde, de mémoire et de chargement que ceux utilisés par le jeu.

L'instantané est chargé dans un objet de piste temporaire. Le module complémentaire :

1. Énumère chaque bloc placé.
2. Calcule chaque tuile de la grille occupée par chaque bloc.
3. Ne conserve que les éléments touchés par la boîte englobante sélectionnée.
4. Stocke chaque élément par rapport au coin de la sélection.
5. Applique la rotation aux coordonnées des éléments.
6. Prépare les variantes de terrain et de blocs pour le collage.

### Sélection

La sélection est une zone 3D. Le glisser-déposer de la souris détermine son emprise horizontale ; la molette ou le contrôle de hauteur étend cette zone verticalement.

Le mode Copier prend en charge :

- La sélection par glisser-déposer manuel
- La sélection de toute la piste
- L'effacement de la sélection
- Copier
- Couper
- Coller
- La rotation avec le clic droit ou un bouton
- Le réglage de hauteur
- Supprimer

Un bloc appartient à la sélection si au moins une tuile occupée se trouve dans la boîte. Le terrain est inclus pour les colonnes concernées.

### Planification du collage

Avant le collage, `copy_paste.h` calcule les états du terrain et des blocs à la destination. Il marque :

- Bleu : un élément qui sera placé
- Rouge : un terrain ou des blocs qui ne peuvent pas être placés

Le terrain est planifié avant les blocs ordinaires. L'ordre du collage tient aussi compte du terrain surélevé et des blocs qui doivent être reconstruits après des opérations similaires à une annulation.

Pour chaque élément, le module complémentaire appelle la fonction de reconstruction de TMUnlimiter ou le contrôle de placement de l'éditeur. Une opération de collage, de coupe ou de suppression réussie se termine par l'intégration normale de `UndoStep` du jeu.

Le mode Copier est limité aux 64 étages les plus bas. Une copie reste également liée à l'environnement et à la collection de blocs dont elle provient.

## Modèle mémoire et d'annulation

Le projet utilise plusieurs objets temporaires du jeu :

- Outil de terrain et tableaux d'état
- Instantané de piste et résultat de chargement de l'instantané
- Marques de surbrillance et nœuds de scène
- Icônes et contrôles d'interface
- Références aux blocs copiés

Les références sont conservées pendant le mode Copier puis libérées lorsque l'éditeur se ferme ou lorsque l'instantané est remplacé.

Le module complémentaire peut modifier la piste via les méthodes existantes de reconstruction et de suppression des blocs. Il effectue les opérations de collage, de coupe et de suppression comme des opérations normales de l'éditeur afin que le résultat participe à la pile d'annulation du jeu.

## Journalisation et débogage

Le fichier journal est recréé lors du chargement de la DLL et conserve :

- Les versions du jeu et de TMUnlimiter
- Les vérifications de compatibilité
- Les changements de mode
- Les statistiques de copie et de collage
- Les décisions relatives au terrain
- Les analyses de blocs Oversize
- Les erreurs internes et exceptions

Le traçage facultatif peut être activé avec `debug: 1` au niveau supérieur de `description.yaml`, à côté de la DLL. Une sortie de trace détaillée peut être très volumineuse et ralentir le jeu.

La branche Linux utilise les macros de compatibilité `SAFE_TRY` et `SAFE_EXCEPT`, ainsi que les fonctions d'aide liées aux adresses de fonctions provenant de `src/compat.h`.

## Chemins de compilation

### Windows

Visual Studio 2022 ou les outils Visual Studio Build Tools avec C++ doivent être installés.

`build.bat` utilise `vswhere.exe` pour localiser la chaîne d'outils, initialise l'environnement x86, compile `src/editor_plus.cpp` et lie `build/UnlimiterEditorPlus.dll`.

### Linux

Installez une chaîne d'outils 32 bits MinGW-w64, puis lancez :

```sh
./build.sh
```

Par défaut, le script utilise `i686-w64-mingw32-g++` et `i686-w64-mingw32-windres`. Définissez `CXX` ou `WINDRES` pour remplacer ces noms d'outils.

La compilation Linux produit la DLL Windows 32 bits destinée à être utilisée dans Wine ou Windows.

## Extension et maintenance

Lors d'une modification du comportement de l'éditeur, conservez les vérifications de compatibilité de `src/game.h` alignées avec toutes les adresses fixes et les hypothèses liées à la table de méthodes.

Avant de modifier le mode Copier :

- Vérifiez les limites des éléments de blocs et des tuiles.
- Préservez le comptage des références pour les objets temporaires de blocs.
- Vérifiez le nettoyage de la sélection et du terrain.
- Testez coupe/copie/collage/annulation comme opérations complètes.

Avant de modifier l'interface :

- Vérifiez la mise à l'échelle du cadre et les décalages des contrôles.
- Conservez les contrôles masqués pendant les essais de conduite ou lorsque l'interface est masquée.
- Préservez les comportements existants des clics et du déplacement Alt/vue.
