extends RefCounted
## Couleur de joueur J1 à J4 (GDD Multijoueur PVE L5 ; plan multijoueur E22, E23) : stèle de réanimation, ligne du
## salon, portrait et nom des alliés. Lue dans `arena_waves.json > revive.marker_colors` (blanc cassé, vert menthe,
## gris-bleu, corail clair : hors couleurs réservées au jeu). Pure.
##
## Exemple :
##   PlayerColors.of(2, GameData.get_domain("arena_waves"))   # Color("#9fd8bf")


## Couleur de l'emplacement `slot` (1 à 4, puis on reboucle) d'après `waves_cfg` (domaine arena_waves) ; blanc si la
## liste manque.
static func of(slot: int, waves_cfg: Dictionary) -> Color:
	var colors: Array = (waves_cfg.get("revive", {}) as Dictionary).get("marker_colors", [])
	if colors.is_empty() or slot < 1:
		return Color.WHITE
	return Color(str(colors[(slot - 1) % colors.size()]))
