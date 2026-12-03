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


## Part de la barre remplie pendant l'entrée du boss (GDD Boss scriptés R2, barre épique 2026-12-03) : la barre monte
## de 0 à 1 en `fill_time` secondes, avec une arrivée amortie (sortie cubique). `fill_time` ≤ 0 : pleine tout de suite.
##   BossBarModel.fill_ratio(0.5, 1.0)   # 0,875
static func fill_ratio(elapsed: float, fill_time: float) -> float:
	if fill_time <= 0.0:
		return 1.0
	var t := clampf(elapsed / fill_time, 0.0, 1.0)
	return 1.0 - pow(1.0 - t, 3.0)


## Traîne de dégâts (la part claire qui reste derrière la vie après un coup) : elle attend `hold_left` secondes, puis
## rejoint la vie à `speed` (part de barre par seconde). Elle ne passe jamais sous la vie ; si la vie remonte, elle suit.
## Renvoie {"trail": float, "hold": float}.
static func trail_step(trail: float, health_ratio: float, hold_left: float, delta: float, speed: float) -> Dictionary:
	if trail <= health_ratio:
		return {"trail": health_ratio, "hold": 0.0}
	if hold_left > 0.0:
		return {"trail": trail, "hold": maxf(hold_left - delta, 0.0)}
	return {"trail": maxf(trail - speed * delta, health_ratio), "hold": 0.0}


## Nombre de seuils de phase franchis par la vie affichée (0 = phase 1). Sert à éteindre les marques dépassées, y
## compris chez un invité qui ne reçoit que la vie du boss.
static func markers_passed(health_ratio: float, thresholds: Array) -> int:
	var n := 0
	for a in phase_marker_anchors(thresholds):
		if health_ratio <= a + 0.0005:
			n += 1
	return n


## Chiffres romains des phases (I à X), pour « PHASE II ». Au-delà, le nombre tel quel.
static func roman(n: int) -> String:
	if n < 1 or n > 10:
		return str(n)
	if n == 10:
		return "X"
	if n == 9 or n == 4:
		return "I" + ("X" if n == 9 else "V")
	return ("V" if n >= 5 else "") + "I".repeat(n % 5)


## Texte de l'annonce d'une phase : titre de `bosses.json > <boss> > phase_titles > "<n>"`, sinon le repli d'origine
## (« Il s'énerve. » en phase 2, « Dernière ligne droite. » ensuite).
static func phase_line(boss: Dictionary, phase: int) -> String:
	var titles: Dictionary = boss.get("phase_titles", {})
	var t := str(titles.get(str(phase), ""))
	if t != "":
		return t
	return _t("Il s'énerve.") if phase == 2 else _t("Dernière ligne droite.")


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)
