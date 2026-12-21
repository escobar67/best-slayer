# Modules des tests cloud

`run.sh` compile ensemble tous les modules listés ici. Pour ajouter un module, **créez un seul fichier à vous** (ne modifiez ni `run.sh` ni les fichiers des autres) :

- `modules/<nom>.txt` : un chemin par ligne, relatif à `unreal/BestSlayer/Source/BestSlayer` (sources `.cpp` et tests). `#` commence un commentaire.
- `modules/<nom>.fixture.sh` (facultatif) : lancé avant la compilation avec `BS_HERE`, `BS_SRC`, `BS_OUT`, `BS_REPO`. Écrivez vos en-têtes générés dans `$BS_OUT` (déjà dans le chemin des includes).

Un même `.cpp` listé par deux modules n'est compilé qu'une fois. `bash unreal/tools/cloud-tests/run.sh <nom>...` ne compile que les modules nommés.
