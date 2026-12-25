# Textes du jeu Unreal, en français et en anglais

Le français est écrit dans le code ou les JSON. L'anglais est ici. `python3 unreal/tools/check_textes.py` refuse un texte oublié.

## Ajouter un texte dans le code

Inclure `Core/BSLangue.h`, puis :

| Besoin | Écrire |
|---|---|
| Phrase fixe | `BS_TR("Reprendre")` |
| Phrase à trous | `BS_SAY("Vague %d sur %d", A, B)` (trous `%d` et `%s`, jamais `FString::Printf`) |
| Pareil, dessinée à chaque image du HUD | `BS_LIVE("Série %d", N)` : la phrase n'est refaite que si le nombre change |
| Accord en nombre | `BS_COUNT(N, "%d carte", "%d cartes")` |
| Tableau `const TCHAR*`, texte traduit plus tard | `BS_N("Coffre")`, puis `BSLangue::Tr(...)` au dessin |
| Annonce ou message réseau | `BS_PACK("Vague %d", N)`, puis `BSLangue::Show(...)` (ou `ShowKept` à chaque image) chez celui qui lit |
| Texte venu d'un JSON | `BSLangue::Tr(Item.Name)` ; description d'objet : `BSLangue::ShowLines(Item.Description)` |
| Pareil, redessiné à chaque image | `BSLangue::ShowKept(Item.Name)`, `BSLangue::ShowLinesKept(Item.Description)` |
| Nom propre, licence | `BSLangue::TrName(...)` : traduit s'il est connu, sinon laissé tel quel sans alerte |
| Même mot, deux sens | `BS_TR("touche|Retour")` : le mot avant la barre ne s'affiche jamais |
| Nombre, pourcentage | `BSLangue::Percent(12)`, `BSLangue::Comma()`, `BSLangue::Thousands()` |

Un texte gardé en mémoire se relit quand `BSLangue::Revision()` change. Les noms de touches restent français dans le code (« Clic gauche ») : `BSKeyGlyph` les traduit au dessin.

## Écrire l'anglais

1. `python3 unreal/tools/check_textes.py --manque` donne les entrées à remplir.
2. Les coller dans le fichier du domaine (`en/partie.po`, `en/objets.po`…) ou dans un nouveau fichier : tous les `.po` du dossier sont lus, dans l'ordre des noms, après `assets/i18n/en.po`. Le dernier l'emporte.
3. Relancer le contrôle.

`fr/*.po` ne corrige que les clés à points (`pause.resume`). Une phrase française d'un JSON se corrige dans `Data/reglages/<fichier>.json`.
`assets/i18n/` appartient aux deux jeux : ne pas y toucher.

## Ce qui refuse un oubli

- `bs-test langue` lance `check_textes.py` : texte en dur, phrase sans anglais, trous différents, « vous », donnée dessinée sans traduction.
- Chaque module qui dessine rejoue ses écrans en anglais (100 et 150 %), puis dans une langue d'essai : un texte coupé, hors de l'écran, resté français, un « 12 % » ou un « 0,85 » en anglais font échouer le module (lignes `LANGUE`).
- Un texte inventé pour un test s'écrit `BS_SAMPLE("Lame d'essai", "Test Blade")` : il n'est pas jugé.
- Une nouvelle surface d'essai appelle `BSLangueProbe::Judge(Lines, Largeur)` dans son destructeur.

## La voix

- On dit « tu » au joueur. Court, concret, sans jargon ni tiret long.
- Anglais de jeu d'action, pas mot à mot. Mots constants : Fanal = Beacon, Débordement = Overflow, Faille = Rift, Foyer = Hearth, braise = ember, poinçon = stamp, épreuve = trial, Emprise = Grasp, onde de choc = shockwave, déséquilibre = stagger, manette = controller, coup critique = crit, éliminer = kill, partie = run, accueil = main menu.
- Les noms des héros ne se traduisent pas.
