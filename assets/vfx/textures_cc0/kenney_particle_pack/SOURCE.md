# Kenney — Particle Pack (sous-ensemble)

- Auteur : Kenney Vleugels (www.kenney.nl)
- Licence : **CC0 1.0** (domaine public) — voir `LICENSE.txt`, copié tel quel de l'archive.
- Source : https://opengameart.org/content/particle-pack-80-sprites
  (fichier `kenney_particlePack.zip`, sha256 `163b839ba7f62f8a420da93a62beaa80013588d5d6b1eb30841e1a553635ad70`),
  téléchargé le 2026-12-10.
- Fichiers gardés (512 × 512, niveaux de gris sur fond noir) : flammes `flame_01`–`06`, arcs électriques `spark_01`–`06`,
  fumées `smoke_02/04/05/07`, brûlure `scorch_02`, débris `dirt_03`, nuage `fire_02`, anneau `circle_05`, tourbillon
  `twirl_02`.

Ces images sont des SOURCES : Godot ne les importe pas (`.gdignore`). `python3 tools/vfx/build_zone_textures.py` en
tire les atlas lus par le jeu (`assets/vfx/zones/`) et deux planches animées (`assets/vfx/flipbooks/arc_web.png`,
`flame_tongue.png`). Utilisées pour les zones au sol et les coups d'élément (audit AAA 2026-12-09, retour du 2026-12-10).
