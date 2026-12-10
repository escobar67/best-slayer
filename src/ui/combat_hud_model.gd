extends RefCounted
## Logique pure du HUD de combat (GDD HUD de combat) : couleurs de vie (F1), état des icônes de recharge (F2),
## libellés de touches, textes de vague / chrono / vies / relances, alertes, visibilité des barres ennemies,
## bilan de fin de partie, échelle du HUD. Aucun nœud : tout est testable sans scène.
## Les seuils et durées viennent de `assets/data/hud.json` (passés en paramètres).

## Couleurs (art bible §4) : la vie basse reprend le rouge « danger corps à corps ».
## Vie haute : vert jade mat, tiré de la palette (audit visuel du 2026-12-03 : « barre de vie vert pur ») ; plus le
## vert franc #5ccf4f, trop proche du vert acide réservé aux tirs (#6CFF4F, art bible § 4). Teinte ~155°, entre ce
## vert acide et le turquoise du Fantassin (#40F2D9), saturation moyenne pour rester une grande surface calme du HUD.
const HP_HIGH_COLOR := Color("#4cb88a")
## Mi-vie : ivoire chaud et non plus jaune doré (#f2c230), trop proche de l'or réservé aux récompenses (code couleur
## de l'art bible, audit du 2026-11-21, chantier 2 du 2026-11-23).
const HP_MID_COLOR := Color("#e8dfc6")
const HP_LOW_COLOR := Color("#e0331f")
const UiTheme := preload("res://src/ui/ui_theme.gd")


## Texte localisable (ADR-0014) : msgid français, traduit si une traduction est chargée, sinon tel quel.
static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


# --- Vie (F1) ------------------------------------------------------------------------

## Bande de vie : "high" si r > mid, "mid" si low < r ≤ mid, "low" si r ≤ low.
static func hp_band(ratio: float, low: float = 0.3, mid: float = 0.6) -> String:
	if ratio > mid:
		return "high"
	if ratio > low:
		return "mid"
	return "low"


## Couleur de la barre de vie. Vie basse : rouge « danger corps à corps », adapté au mode daltonien `colorblind_mode`
## ("" = celui des options, `DangerPalette`, audit point 37).
static func hp_color(ratio: float, low: float = 0.3, mid: float = 0.6, colorblind_mode: String = "") -> Color:
	match hp_band(ratio, low, mid):
		"high": return HP_HIGH_COLOR
		"mid": return HP_MID_COLOR
	return preload("res://src/core/danger_palette.gd").adapt(HP_LOW_COLOR, colorblind_mode)


## Alerte de vie basse (bord rouge qui pulse) : vivant et ratio ≤ seuil.
static func low_health_alert(ratio: float, low: float = 0.3) -> bool:
	return ratio > 0.0 and ratio <= low


## Texte de la valeur de vie (toujours affiché : jamais l'information par la couleur seule).
static func hp_text(current: float, maximum: float) -> String:
	return "%d / %d" % [ceili(maxf(current, 0.0)), ceili(maximum)]


# --- Icônes de recharge (F2) -----------------------------------------------------------

## État d'une icône. `remaining_ratio` = restant / total (0 = prête). Compétence « en vol » (lame lancée) :
## icône pleine et barrée tant qu'elle n'est pas revenue.
## Renvoie {fill: 0..1, barred: bool, ready: bool}.
static func ability_state(remaining_ratio: float, in_flight: bool = false) -> Dictionary:
	if in_flight:
		return {"fill": 1.0, "barred": true, "ready": false}
	var fill := clampf(1.0 - remaining_ratio, 0.0, 1.0)
	return {"fill": fill, "barred": false, "ready": fill >= 1.0}


## Jauge d'ultime : {fill, ready}.
static func ult_state(value: float, maximum: float) -> Dictionary:
	if maximum <= 0.0:
		return {"fill": 0.0, "ready": false}
	var fill := clampf(value / maximum, 0.0, 1.0)
	return {"fill": fill, "ready": fill >= 1.0}


## Secondes restantes d'une recharge (audit du 2026-12-04, point 39) : entier arrondi au-dessus (3,2 s → « 4 ») tant
## qu'il reste plus de `min_s` secondes (`hud.json > ability_icon > seconds_min_s`), rien en dessous ni quand c'est prêt.
static func cooldown_text(seconds_left: float, min_s: float) -> String:
	if seconds_left <= min_s:
		return ""
	return str(ceili(seconds_left - 0.0001))


## Charge de l'ultime en pourcentage (point 39) : arrondi en dessous (99,6 % reste « 99 % » tant qu'il n'est pas prêt) ;
## rien quand il est plein (le halo prend le relais). `translate` : `tr` (clé `hud.ult_percent`, « %d %% »).
static func ult_percent_text(fill: float, translate: Callable) -> String:
	if fill >= 1.0:
		return ""
	return str(translate.call("hud.ult_percent")) % clampi(floori(fill * 100.0), 0, 99)


## Vrai au moment précis où une recharge devient prête (front montant) : un seul flash par recharge.
static func just_ready(was_ready: bool, is_ready: bool) -> bool:
	return is_ready and not was_ready


## Libellé court d'une touche (sous les icônes). Les libellés viennent des liaisons (suivent le remappage).
static func short_key(label: String) -> String:
	if label == _t("input.mouse.left"):
		return _t("Clic G")
	if label == _t("input.mouse.right"):
		return _t("Clic D")
	if label == _t("input.mouse.middle"):
		return _t("Molette")
	if label == "" or label == "—":
		return "—"
	return label


# --- Textes du haut et des coins --------------------------------------------------------

static func format_clock(seconds: float) -> String:
	var s := maxi(int(seconds), 0)
	return "%d:%02d" % [s / 60, s % 60]


## Ligne de vague : « Vague 3 / 20 » (+ type de vague spéciale s'il y en a une).
static func wave_text(wave: int, total: int, special_label: String = "") -> String:
	if wave <= 0:
		return _t("Prépare-toi…")
	var base := _t("Vague %d / %d") % [wave, total]
	return base if special_label == "" else "%s  ·  %s" % [base, special_label]


## Temps restant de la vague (« ⏱ 0:42 ») ; vide hors vague.
static func wave_time_text(seconds_left: float) -> String:
	if seconds_left < 0.0:
		return ""
	return _t("reste %s") % format_clock(ceilf(seconds_left))


static func kills_text(kills: int) -> String:
	return _t("Éliminations : %d") % kills


## Style d'interface nouveau (2026-11-23) : le nombre seul sur trois chiffres (« 037 »), sous la légende
## « Éliminations » posée à part par le HUD.
static func kills_value(kills: int) -> String:
	return "%03d" % maxi(kills, 0)


static func lives_text(lives: int) -> String:
	return "♥ ×%d" % maxi(lives, 0)


## Coop (plan multijoueur E04) : compte à rebours du héros local à terre. `seconds_left` < 0 = pas de réapparition
## automatique (Cauchemar, GDD Multijoueur PVE M7) ; `revive` = part de la réanimation en cours (0 à 1).
static func coop_respawn_text(seconds_left: float, revive: float) -> String:
	var line := _t("hud.coop_wait_revive") if seconds_left < 0.0 else _t("hud.coop_respawn_in") % seconds_left
	if revive > 0.0:
		line += "\n" + _t("hud.coop_being_revived") % roundi(revive * 100.0)
	return line


## Coop : ligne discrète pour un allié à terre (emplacement `slot`, J1 à J4) ; `seconds_left` < 0 = à relever seulement.
static func ally_down_text(slot: int, seconds_left: float) -> String:
	if seconds_left < 0.0:
		return _t("hud.ally_down_revive_only") % slot
	return _t("hud.ally_down") % [slot, ceili(seconds_left)]


static func rerolls_text(rerolls: int) -> String:
	return _t("Relances : %d") % maxi(rerolls, 0)


# --- Lecture des changements -----------------------------------------------------------

## Traînée blanche de la vie perdue : reste `hold` s puis rejoint la valeur actuelle en `fade` s.
## `gap` = écart au moment du coup ; `held` = temps écoulé depuis le coup. Renvoie la nouvelle valeur de traînée.
static func trail_step(trail: float, current: float, gap: float, held: float, delta: float,
		hold: float = 0.15, fade: float = 0.4) -> float:
	if trail <= current:
		return current
	if held < hold:
		return trail
	var speed := maxf(gap, 0.0001) / maxf(fade, 0.0001)
	return maxf(current, trail - speed * delta)


## Opacité de la pulsation du bord rouge (0..max_alpha), sinusoïde de période `period`.
static func pulse_alpha(t: float, period: float = 0.9, min_alpha: float = 0.25, max_alpha: float = 0.6) -> float:
	var phase := 0.5 - 0.5 * cos(TAU * t / maxf(period, 0.01))
	return lerpf(min_alpha, max_alpha, phase)


## Éclat d'un flash qui décroît linéairement sur `duration` s (1 → 0).
static func flash_alpha(age: float, duration: float) -> float:
	if age < 0.0 or duration <= 0.0:
		return 0.0
	return clampf(1.0 - age / duration, 0.0, 1.0)


# --- Barres ennemies (R3) ----------------------------------------------------------------

## Barre au-dessus d'un ennemi : jamais touché → cachée (mode "after_hit") ; touchée ou Élite → visible ; morte → cachée.
static func enemy_bar_visible(ratio: float, touched: bool, elite: bool, mode: String = "after_hit") -> bool:
	if ratio <= 0.0:
		return false
	if mode == "always" or elite:
		return true
	return touched


# --- Écrans de fin (R7) -------------------------------------------------------------------

## Texte du HUD pendant la pause entre les vagues (retour du test du 2026-11-22) : compte à rebours `left` (s), ou, quand
## il est fini et que la pause attend encore des joueurs (coop : forge, étal ou offre ouvert, `WaveManager.break_waiting_slots`),
## leurs emplacements. `final` : la suite est le boss final. `translate` : `tr`. Pure (hors `translate`).
## Exemple : break_text(7.2, [], false, tr) → « Vague suivante dans 8 s » ; break_text(0.0, [2, 3], false, tr)
##   → « Vague suivante : on attend J2, J3 (forge, marchand ou offre) »
static func break_text(left: float, waiting: Array, final: bool, translate: Callable) -> String:
	if left > 0.0 or waiting.is_empty():
		var key := "hud.break.final_in" if final else "hud.break.next_in"
		return str(translate.call(key)).format({"s": ceili(maxf(left, 0.0))})
	var names: Array[String] = []
	for slot: Variant in waiting:
		names.append("J%d" % int(slot))
	var waiting_key := "hud.break.final_waiting" if final else "hud.break.waiting"
	return str(translate.call(waiting_key)).format({"players": ", ".join(names)})


## Bilan de fin : {title, cause, lines: [String]}.
## reason : "time" (temps écoulé), "lives" / "no_lives" / "" (plus de réapparitions), "abandon" / "abandoned",
## "team_wiped" (coop : toute l'équipe à terre au même tick, GDD Multijoueur PVE M2).
## `damage` < 0 : ligne des dégâts omise.
## `mine` (coop, plan multijoueur E07) : bilan du joueur local {"kills", "damage"} ; les lignes de kills et de dégâts
## deviennent celles de l'équipe, suivies de celles du joueur. Vide (solo) : bilan inchangé.
static func end_summary(won: bool, reason: String, time_s: float, kills: int, level: int, wave: int,
		damage: int = -1, mine: Dictionary = {}) -> Dictionary:
	var title := _t("VICTOIRE") if won else _t("DÉFAITE")
	var cause := ""
	if not won:
		match reason:
			"time": cause = _t("Temps écoulé")
			"team_wiped": cause = _t("hud.end_team_wiped")
			"abandon", "abandoned": cause = _t("Partie abandonnée")
			"boss_missing": cause = _t("Le boss n'a pas pu apparaître")
			_: cause = _t("Plus de réapparition")
	var team := not mine.is_empty()
	var lines: Array[String] = [
		_t("Temps : %s") % format_clock(time_s),
		(_t("hud.end_team_kills") if team else _t("Éliminations : %d")) % kills,
		_t("Niveau : %d") % level,
		_t("Vague atteinte : %d") % wave,
	]
	if damage >= 0:
		lines.append((_t("hud.end_team_damage") if team else _t("Dégâts infligés : %d")) % damage)
	if team:
		lines.append(_t("hud.end_my_kills") % int(mine.get("kills", 0)))
		lines.append(_t("hud.end_my_damage") % int(mine.get("damage", 0)))
	return {"title": title, "cause": cause, "lines": lines}


## Verrou des écrans de fin (même principe que l'écran d'amélioration) : boutons fermés au moins `lock` secondes après
## l'affichage, PUIS tant que le joueur appuie encore (il faut `quiet` secondes sans appui), jamais plus de `max_lock`
## secondes au total. `since_press` : secondes depuis le dernier appui (INF si aucun).
static func end_buttons_unlocked(age: float, since_press: float, lock: float, quiet: float, max_lock: float) -> bool:
	if age < maxf(lock, 0.0):
		return false
	if age >= max_lock:
		return true
	return since_press >= quiet


## Avancement du fondu d'apparition de l'écran de fin (0 → 1) pendant `lock` ; 1 tout de suite si `lock` est nul.
static func end_reveal(age: float, lock: float) -> float:
	return 1.0 if lock <= 0.0 else clampf(age / lock, 0.0, 1.0)


# --- Taille et opacité (R8) ---------------------------------------------------------------

## Réglage borné (taille 0,75 – 1,25 ; opacité 0,5 – 1,0).
static func clamp_setting(value: float, lo: float, hi: float) -> float:
	return clampf(value, lo, hi)


## Racine du HUD mise à l'échelle autour des coins : taille = viewport / échelle, scale = échelle.
## Les ancrages restent ainsi collés aux bords de l'écran à toutes les tailles.
static func scaled_root(viewport: Vector2, scale: float) -> Dictionary:
	var s := maxf(scale, 0.01)
	return {"size": viewport / s, "scale": Vector2(s, s)}


# --- Accent des icônes compétence et ultime (audit du 2026-12-04, point 18) ------------------

## Codes couleur réservés de la bible (§ 4), lus dans `feedback.json` : couleurs des dégâts (`numbers.colors`,
## `sparks.colors`), flashs (`flash.hero_hurt`, `save`, `catch`) et télégraphes (`telegraph.colors`). Les couleurs peu saturées (blanc
## « physique », gris « réduit ») sont filtrées plus tard par `ability_accent`.
static func reserved_colors(feedback: Dictionary) -> Array[Color]:
	var out: Array[Color] = []
	var flash: Dictionary = feedback.get("flash", {})
	var sources: Array = []
	for group: String in ["numbers", "sparks", "telegraph"]:
		sources.append((feedback.get(group, {}) as Dictionary).get("colors", {}))
	var extra := {}
	for key: String in ["hero_hurt", "save", "catch"]:
		if flash.has(key):
			extra[key] = flash[key]
	sources.append(extra)
	for table: Dictionary in sources:
		for v: Variant in table.values():
			if v is String and Color.html_is_valid(v):
				out.append(Color(v))
	return out


## Écart de teinte en degrés (0 – 180).
static func _hue_gap_deg(a: Color, b: Color) -> float:
	var d := absf(a.h - b.h) * 360.0
	return minf(d, 360.0 - d)


## Accent d'une icône : `hero_color` s'il ne tombe dans aucun code réservé, sinon `neutral`.
## Une couleur tombe dans un code réservé quand elle et le code sont saturés (≥ `min_saturation`) et que leurs teintes
## sont à moins de `hue_margin_deg` degrés. Une couleur peu saturée (blanc argenté) est toujours gardée.
static func ability_accent(hero_color: Color, reserved: Array[Color], neutral: Color, hue_margin_deg: float,
		min_saturation: float) -> Color:
	if hero_color.s < min_saturation:
		return hero_color
	for code: Color in reserved:
		if code.s >= min_saturation and _hue_gap_deg(hero_color, code) < hue_margin_deg:
			return neutral
	return hero_color


## Accent des icônes compétence et ultime du héros : sa couleur (`hero_roster.gd > COLORS`), ou l'ivoire neutre de
## l'interface (`UiTheme.IVORY`) si elle tombe dans un code réservé. Marges : `hud.json > ability_accent`.
static func hero_ability_accent(hero_color: Color, feedback: Dictionary, hud_cfg: Dictionary) -> Color:
	var c: Dictionary = hud_cfg.get("ability_accent", {})
	return ability_accent(hero_color, reserved_colors(feedback), UiTheme.IVORY,
		float(c.get("hue_margin_deg", 20.0)), float(c.get("min_saturation", 0.25)))
