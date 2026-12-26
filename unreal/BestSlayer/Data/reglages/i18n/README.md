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
| Nombre, pourcentage | `BSLangue::Whole(12500)` (gardé d'une image à l'autre), `BSLangue::Percent(12)`, `BSLangue::Comma()`, `BSLangue::Thousands()` |

Un texte gardé en mémoire se relit quand `BSLangue::Revision()` change. Les noms de touches restent français dans le code (« Clic gauche ») : `BSKeyGlyph` les traduit au dessin.

## Écrire l'anglais

1. `python3 unreal/tools/check_textes.py --manque` donne les entrées à remplir.
2. Les coller dans le fichier du domaine (`en/partie.po`, `en/objets.po`…) ou dans un nouveau fichier : tous les `.po` du dossier sont lus, dans l'ordre des noms, après `assets/i18n/en.po`. Le dernier l'emporte.
3. Relancer le contrôle.

`fr/*.po` ne corrige que les clés à points (`pause.resume`). Une phrase française d'un JSON se corrige dans `Data/reglages/<fichier>.json`.
`assets/i18n/` appartient aux deux jeux : ne pas y toucher.

## Ce qui refuse un oubli

- `bs-test langue` lance `check_textes.py` : texte en dur, phrase sans anglais, trous différents, « vous », donnée dessinée sans traduction, texte passé par le moteur (`LOCTEXT`, `FText::AsNumber`), phrase écrite deux fois dans un fichier, mot français ajouté par `+=`, `Append`, `Join` ou `FString::Format` ou posé dans une variable ou un tableau, mot banni, annonce trop longue pour un paquet réseau (200 signes, morceaux compris). Chaque piège a son cas dans `--autotest`.
- Chaque module qui dessine rejoue ses écrans en anglais (100 et 150 %), puis dans une langue d'essai : un texte coupé, hors de l'écran, resté français, un « 12 % » ou un « 0,85 » en anglais font échouer le module (lignes `LANGUE`).
- Un texte inventé pour un test s'écrit `BS_SAMPLE("Lame d'essai", "Test Blade")` : il n'est pas jugé.
- Les phrases des HUD dessinés par le moteur (hôte, invité, noms des alliés, Entraînement) sont dans `Match/BSHudWords.h` : `bs-test tutoriel` les mesure dans les deux langues.
- Une nouvelle surface d'essai appelle `BSLangueProbe::Judge(Lines, Largeur)` dans son destructeur.

## La voix

- On dit « tu » au joueur. Court, concret, sans jargon ni tiret long.
- Anglais de jeu d'action, pas mot à mot. Un mot du jeu a une seule traduction (glossaire ci-dessous).
- Les noms des héros et de Vulcain ne se traduisent pas.

## Glossaire

| Domaine | Français = anglais |
|---|---|
| Partie | partie = run · vague = wave · Élite = Elite · palier = tier · accueil = main menu · relance = reroll · Tranche rapide = Quick run · recharge = cooldown · recharge rendue = refunds, cuts off |
| Combat | coup critique = crit · éliminer, élimination = kill · une élimination sur N = every Nth kill · K.O. = down · onde de choc = shockwave (jamais « wave » seul) · repousse = knocks back · éclate = explodes · coup encaissé en garde = blocked hit · déséquilibre = Stagger · fenêtre OUVERTE = EXPOSED · vaincu = defeated · Percée = Dash strike · Piqué = Dive · Plongée = Plunge |
| Kits | Coup de rappel = Recall Strike · Tranche de rappel = Recall Slice · Emprise = Grasp (on l'« applies », puis on la « rips out ») · Aller-retour = Round Trip · Contretemps = Offbeat |
| Chiffres | PV = HP · PM (maîtrise) = MP · dégâts par seconde = DPS · un dégât est un nombre seul, jamais « 6 HP » |
| Hub | Foyer = Hearth · braise = ember · Banc d'épreuve = Proving Bench · épreuve = trial · poinçon = stamp · bougie = candle |
| Forge | Forgeron = Blacksmith · Trempe = Quench · solde de dette = paid off · bon de reprise = trade-in slip · Dette de la Faille = Rift Debt · Dette de l’ombre = Shadow Debt · en échange (prix d’une mutation) = in exchange |
| Événements | Faille = Rift · Brèche (événement) = Breach · Marchand Louche = Shady Merchant · étal = stall |
| Débordement | Débordement = Overflow · Fanal = Beacon · Rancune = Grudge · Cadence = Tempo (réglage vidéo : Frame rate) |
| Ennemis | Arpenteur = Surveyor · Bourdon = Tollbell · Glaneur = Gleaner · Volant = Flyer · Tireur = Shooter · Faucheur = Reaper · Pétard = Firecracker · Fissureur = Fissurer · Soigneur = Healer |
| Boss | Le Contremaître = The Foreman · La Mère-Crachat = The Spitmother · Le Grand Recycleur = The Great Recycler · L'Astrarique = The Astrarique |
| Arènes | Cour des Étoiles = Court of Stars · Radôme 12 = Radome 12 · La Fonderie = The Foundry |
| En ligne | salon = lobby · place = slot · retirer du salon = kick · box = router · opérateur = ISP · liaison lente = high ping · J1 à J4 = P1 à P4 · manette = controller · abîmé (fichier) = corrupted |

Mots bannis, restes de `assets/i18n/en.po` compris (`BANNED` dans `check_textes.py`) : gamepad (→ controller), slay, slain (→ kill, defeat), dives (→ plunges ; « Dive » reste le Piqué). Une partie quittée est « abandoned », jamais « defeat ».
