extends RefCounted
## Logique pure de la barre de boss (GDD Boss scriptés, UI Requirements) : marqueurs de phase et état de la jauge.
##
## Exemple :
##   for a in BossBarModel.phase_marker_anchors(boss.phase_thresholds()): place_marker(a)


## Ancres horizontales (0 = gauche, 1 = droite de la barre de PV) des marqueurs de phase, triées par ordre
## décroissant. Les seuils hors ]0, 1[ sont ignorés.
static func phase_marker_anchors(thresholds: Array) -> Array[float]:
	var out: Array[float] = []
	for t in thresholds:
		var f := float(t)
		if f > 0.0 and f < 1.0:
			out.append(f)
	out.sort()
	out.reverse()
	return out


## Vrai quand la jauge affichée doit quitter l'état « Étourdi » : l'Étourdi était affiché et la jauge est revenue à 0.
static func stun_display_ends(showing_stun: bool, gauge_value: float) -> bool:
	return showing_stun and gauge_value <= 0.0
