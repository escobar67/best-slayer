# Contrôle du code moteur sans Unreal

Le PC et l'éditeur ne sont pas toujours là. Ce dossier contient de faux en-têtes Unreal (déclarations seulement, écrites de
mémoire, aucune ligne d'Epic) qui permettent à clang et g++ de relire tout `Source/BestSlayer`.

```bash
bash unreal/tools/cloud-tests/check-engine.sh                      # ce clone, environ 15 s
bash unreal/tools/cloud-tests/check-engine.sh <…/Source/BestSlayer>  # un autre clone
bash unreal/tools/cloud-tests/check-engine.sh --selftest           # le filet attrape-t-il toujours les fautes connues ?
```

Code de retour : 0 sans erreur, 1 s'il reste une ERREUR, 2 si l'outil lui-même a échoué (compilateur absent ou tué, aucun .cpp).

## Ce qu'il attrape

| Contrôle | Sur le PC |
|---|---|
| Syntaxe, types, membres inexistants, arguments, `const` | erreurs C2xxx |
| Type incomplet, en-tête oublié | C2027, C2065 |
| Masquage d'un membre (même hérité ou privé du moteur : `Owner`, `Instigator`…), d'une variable locale ou globale | C4456 à C4459 |
| Masquage d'un membre dans une fonction statique | C4458 |
| Paramètre d'UFUNCTION ou d'événement Blueprint du nom d'un membre | C4458 dans le .gen.cpp |
| Format de `Printf` et `UE_LOG` (`%s` sans `*`, `%d` avec un réel) | erreur de compilation |
| Règles d'UHT : spécificateur inconnu, types refusés, conteneurs imbriqués, membre privé exposé, RPC sans Reliable, .generated.h mal placé, noms en double | échec d'UHT |
| Classe exportée qui garde des `TUniquePtr` dans un conteneur sans interdire sa copie | C2280 de MSVC |
| Rétrécissement dans `{}`, adresse d'un temporaire, tableau de taille variable | C2397, C2102, C2131 |
| Classe UCLASS restée abstraite | C2259 dans le .gen.cpp |
| Fonction ou catégorie de log déclarée, citée, mais sans corps nulle part | LNK2019 |
| En-tête d'un module absent de `BestSlayer.Build.cs` (modules courants, liste dans `mini_uht.py`) | C1083 ou LNK2019 |
| `AddDynamic` vers une fonction qui n'est pas une UFUNCTION | échec à l'exécution |
| Retour `[[nodiscard]]` ignoré (`AddDefaulted_GetRef`) | C4834 |
| Type du jeu du nom d'un type global d'Unreal (`FFrame`…), les plus courants | C2872 |
| Noms en double entre .cpp | compilation unity |

**ERREUR** : à corriger avant le PC. **ALERTE** : à regarder.

- `[include]` : le fichier ne tient que grâce au PCH partagé du moteur ; ajouter l'en-tête quand on passe dans le fichier.
- `[unity]` : nom en double entre deux .cpp. Le PC a pourtant compilé `65860962`, qui en contenait déjà (`Flat`, `StepSeconds`,
  `Frame`…) : ses .cpp n'ont donc pas été regroupés ainsi ce jour-là. Un autre réglage ou un autre regroupement peut les faire
  éclater, d'où l'alerte. Préfixer les noms neufs.

## Ce qu'il ne prouve pas

- Les vraies signatures d'Unreal 5.9. Voir [API-SUPPOSEES.md](API-SUPPOSEES.md) : la première section liste les noms qu'aucune
  compilation MSVC n'a confirmés. Une API absente des faux en-têtes sort en erreur : vérifier d'abord si elle existe vraiment.
- Le masquage d'un membre du moteur absent des faux en-têtes : seuls les plus courants y sont.
- Une UFUNCTION qui redéclare celle d'une classe du moteur, une UPROPERTY sous un `#if` refusé, les macros propres à Linux.
- Les particularités de MSVC et d'UHT non listées plus haut, le reste de l'édition de liens, le cuisinage, et tout ce qui se
  passe à l'exécution.

## Étalonnage

Les commits `65860962` (192/192) et `0bd0f86f` (450/450, 22/12) sont passés sur le PC : le contrôle doit y trouver 0 erreur.
Toute erreur sur eux est un défaut des faux en-têtes. Sur `5243089b^`, il retrouve les deux fautes refusées par MSVC ce jour-là. Il retrouve aussi les deux fautes corrigées par `0e5d9afd` quand on lui donne le commit précédent.

## Ajouter une API

Déclarer la classe ou la fonction dans le fichier qui porte le même chemin que l'en-tête d'Unreal, sans corps. Ne pas recopier
les en-têtes d'Epic (licence). Après un passage vert sur le PC, régénérer la liste :

```bash
python3 unreal/tools/cloud-tests/list-engine-api.py <Source/BestSlayer> <Source/BestSlayer du dernier vert> \
  > unreal/tools/cloud-tests/engine-shim/API-SUPPOSEES.md
```
