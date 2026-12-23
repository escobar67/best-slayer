# Écran de réaffectation des touches (PR 519, `ccb31dba`) : 7/10

Relu par le fil de contrôle : code, quatre aperçus, `run.sh menus` 15/15, fusion sans conflit avec `32a9c4a0`. Rien vu dans le moteur (plafond 7).

- **C13 : tenu.** Clavier et manette changent, le conflit dit d'avance ce que chaque action recevra, la touche d'origine se rétablit case par
  case ou en bloc. L'écriture passe par `FBSSettingsStore::Rebind`, qui prévient `UBSInputBinder` : la partie en cours suit aussitôt.
- Déjà bon : la touche qui ouvre la capture ne la remplit pas, la répétition est ignorée, l'échange s'allume des deux côtés.
- [P3][certain] **C45. Un sens de stick mis sur un bouton retire l'analogique aux trois autres** : le héros ne marche plus lentement dans ces
  directions. Signalé par l'auteur, dans `Core/`. Correction attendue : garder l'axe pour les sens non changés. Critère de réussite : « Avancer »
  sur la croix, les trois autres sens restent progressifs.
- « View » et « Menu » restent en anglais dans cette page : U29, déjà ouvert.
