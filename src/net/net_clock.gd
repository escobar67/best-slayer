extends RefCounted
## Horloge de l'invité (ADR-0015 « Précisions » ; plan multijoueur E14) : estime le tick de l'hôte à partir des ticks
## inscrits dans les instantanés et de l'heure locale, par moyenne glissante, sans jamais toucher à
## `Engine.time_scale` (ADR-0011). Sert au tick d'affichage de l'interpolation (`render_tick`, en retard de
## `interp_delay_ms`) et donnera l'avance de l'invité pour la prédiction (J2 : `lead_ticks`, correction douce bornée par
## `time_dilation_max`). Pure (l'heure est passée en paramètre), testée seule.
##
## Méthode retenue (E14a, essai du 2026-11-22, `net_clock_test.gd`) : pour l'AFFICHAGE, aucune accélération ni
## ralenti. La moyenne glissante du décalage suit un hôte qui tourne 5 % plus vite ou plus lentement avec moins de
## 3 ticks d'écart, sans jamais reculer d'une image à l'autre. `dilation` ne servira qu'à l'avance des ENTRÉES de
## l'invité quand la prédiction arrivera (J2), appliquée au compte des ticks de l'invité, jamais à Engine.time_scale.
##
## Exemple : clock.on_snapshot(tick, Time.get_ticks_msec()); var t := clock.render_tick(Time.get_ticks_msec(), 6.0)

const TICK_MS := 1000.0 / 60.0
## Poids d'un nouvel échantillon dans la moyenne glissante.
const SMOOTH := 0.1
## Écart (ticks) au-delà duquel l'horloge saute au lieu de glisser (reprise après une coupure).
const SNAP_TICKS := 30.0

## Décalage : tick de l'hôte − heure locale en ticks (NAN : rien reçu).
var offset := NAN


func on_snapshot(server_tick: int, now_ms: int) -> void:
	var est := float(server_tick) - float(now_ms) / TICK_MS
	if is_nan(offset) or absf(est - offset) > SNAP_TICKS:
		offset = est
	else:
		offset = lerpf(offset, est, SMOOTH)


func is_synced() -> bool:
	return not is_nan(offset)


## Tick de l'hôte estimé maintenant (en retard de la demi-latence : ce que l'invité sait de l'hôte).
func server_tick(now_ms: int) -> float:
	return float(now_ms) / TICK_MS + (offset if not is_nan(offset) else 0.0)


## Tick d'affichage de l'interpolation : `delay_ticks` ticks avant `server_tick`.
func render_tick(now_ms: int, delay_ticks: float) -> float:
	return server_tick(now_ms) - delay_ticks


## Avance en ticks qu'un invité devra garder sur l'hôte pour que son entrée du tick N arrive avant le calcul du tick N
## (ADR-0015 : ceil((RTT/2 + gigue) / 16,7 ms) + 1). Pure ; utilisée par la prédiction (J2).
static func lead_ticks(rtt_ms: float, jitter_ms: float) -> int:
	return ceili((rtt_ms * 0.5 + jitter_ms) / TICK_MS) + 1


## Correction douce d'horloge : facteur de vitesse dans [1 − max, 1 + max] pour rattraper `error_ticks` (positif : en
## retard). Jamais Engine.time_scale : le facteur s'applique au compte des ticks de l'invité (J2). Pure.
static func dilation(error_ticks: float, max_dilation: float) -> float:
	return 1.0 + clampf(error_ticks * 0.01, -max_dilation, max_dilation)
