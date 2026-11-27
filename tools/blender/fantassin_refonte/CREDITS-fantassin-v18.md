# Crédits — Fantassin v18 (2026-11-26)

- **Anatomie de base** : Blender Studio, *Human Base Meshes* v1.4.1, `GEO-body_male_realistic` (multirésolution niveau 3), CC0
  (https://www.blender.org/download/demo-files/), bundle du PC (`.scratch\fantassin-v2\sources\blender_hbm\`). Remodelé par script
  (`v18_anatomie.py`, champ athlétique), tête v16 du projet.
- **Tables de microrelief CC0 (ambientCG, https://ambientcg.com, licence CC0 1.0)**, téléchargées en 2K-JPG dans
  `.scratch\fantassin-v18\cc0\` (non commitées), utilisées dans les matières des haut-polys puis CUITES dans les atlas v18 :
  - `Leather030` (Displacement) : grain du cuir du gilet (relief fin, projection en boîte) — https://ambientcg.com/view?id=Leather030
  - `Concrete034` (Displacement) : grain et piqûres de la pierre de l'épaulière — https://ambientcg.com/view?id=Concrete034
  - `Rock035` (Color, en niveaux de gris) : variation de teinte de la pierre — https://ambientcg.com/view?id=Rock035
  - Téléchargées pour essai, non utilisées : `Leather037`, `Leather026`, `Leather039`, `Rock062`, `Rock063`, `Concrete046`.
- Craquelures, biseaux, rivets, points de couture, perforations, éclats, grande fissure : géométrie générée par les scripts du projet
  (`v18_detail.py`, `v18_gilet.py`, `v18_epauliere.py`). Rig : squelette Mixamo du modèle v5 du projet (recalé).
