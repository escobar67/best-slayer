# Calculs d'équilibrage multijoueur (2026-11-21)

Scripts Python qui reproduisent les formules du jeu (StatBlock, offres, transformations, vagues, boss) en lisant
`assets/data/` sans rien modifier. Ils servent aux chiffres de `design/gdd/multijoueur-pve.md` (`pve/`) et de
`design/gdd/multijoueur-pvp.md` (`pvp/`, qui réutilise `pve/sim.py`). Ce ne sont pas des tests du jeu : un
changement de formule dans `src/` doit être reporté ici à la main (repère : `tests/balance/boss_ttk_test.gd`).

```
python3 tools/balance/multijoueur/pve/run_curves.py   # courbes de DPS par héros et par minute
python3 tools/balance/multijoueur/pvp/ttk_pvp.py      # temps pour tuer un héros, héros contre héros
python3 tools/balance/multijoueur/pvp/recul.py        # distance de projection selon le recul
```
