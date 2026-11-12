extends RefCounted
## Textes de la méta-progression pour l'écran de fin et le hub (GDD Méta-progression, UI Requirements). Pur :
## transforme le bilan de `MetaModel.apply_match` ou le profil en lignes à afficher ; les libellés viennent de
## assets/i18n/fr.po (clés `meta.*`) et des données (`label`, `name` de meta.json).
## Exemple : `MetaUiModel.end_view(ProfileService.last_meta_report)["headline"]` → « Maîtrise : +80 PM ».

const MetaModel := preload("res://src/core/meta_model.gd")
## Nombre de déblocages récents affichés au hub (mise en page : une ligne).
const HUB_RECENT_SHOWN := 3


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


## Nom affiché d'un déblocage selon son genre : « héros Brèche », « titre « Recrue » ».
static func unlock_text(u: Dictionary) -> String:
	var key := "meta.kind_hero" if str(u.get("kind", "")) == "hero" else "meta.kind_title"
	return _t(key) % str(u.get("name", u.get("id", "")))


## Vue de l'écran de fin : {"visible", "headline", "lines": [String], "banner", "rank_text", "progress_text",
## "ratio"}. `visible` est faux sans bilan (partie multijoueur, profil en lecture seule).
static func end_view(report: Dictionary) -> Dictionary:
	if report.is_empty():
		return {"visible": false, "headline": "", "lines": [], "banner": "", "rank_text": "", "progress_text": "", "ratio": 0.0}
	var gained := int(report.get("pm_gained", 0))
	var headline := (_t("meta.pm_capped") if bool(report.get("capped", false)) else _t("meta.pm_gained")) % gained
	var lines: Array[String] = []
	for o: Variant in report.get("accomplished", []):
		lines.append(_t("meta.objective_done") % [str((o as Dictionary).get("label", "")), int((o as Dictionary).get("pm", 0))])
	if int(report.get("victory_bonus", 0)) > 0:
		lines.append(_t("meta.victory_bonus") % int(report["victory_bonus"]))
	if lines.is_empty():
		lines.append(_t("meta.no_objective"))
	var names: Array[String] = []
	for u: Variant in report.get("unlocked", []):
		names.append(unlock_text(u))
	var banner := _t("meta.unlocked") % ", ".join(names) if not names.is_empty() else ""
	var before := int(report.get("rank_before", 0))
	var after := int(report.get("rank_after", 0))
	var rank_text := _t("meta.rank_up") % [before, after] if after > before else _t("meta.rank") % after
	var progress: Dictionary = report.get("progress", {})
	var ratio := float(progress.get("ratio", 0.0))
	var progress_text := _t("meta.rank_max") if int(progress.get("next", 0)) <= int(progress.get("floor", 0)) \
		else _t("meta.rank_progress") % [int(report.get("pm_total", 0)), int(progress.get("next", 0))]
	return {"visible": true, "headline": headline, "lines": lines, "banner": banner, "rank_text": rank_text,
		"progress_text": progress_text, "ratio": ratio}


## Vue du hub (Tableau des records) : {"rank_text", "ratio", "objectives": [String], "recent", "title"}.
static func hub_view(profile: Dictionary, cfg: Dictionary) -> Dictionary:
	var meta := MetaModel.block(profile, cfg)
	var pm := int(meta.get("pm", 0))
	var progress := MetaModel.rank_progress(pm, cfg)
	var rank_text := _t("meta.hub_rank_max") % [int(progress["rank"]), pm] if int(progress["next"]) <= int(progress["floor"]) \
		else _t("meta.hub_rank") % [int(progress["rank"]), pm, int(progress["next"])]
	var objectives: Array[String] = []
	for id: Variant in meta.get("active", []):
		var o := MetaModel.objective(str(id), cfg)
		if not o.is_empty():
			objectives.append(_t("meta.hub_objective") % [str(o.get("label", "")), int(o.get("pm", 0))])
	var names: Array[String] = []
	for u: Variant in meta.get("recent", []):
		if typeof(u) == TYPE_DICTIONARY and names.size() < HUB_RECENT_SHOWN:
			names.append(unlock_text(u))
	var recent := _t("meta.hub_recent") % ", ".join(names) if not names.is_empty() else _t("meta.hub_no_recent")
	var title_name := MetaModel.unlock_name(str(meta.get("title", "")), cfg)
	return {"rank_text": rank_text, "ratio": float(progress["ratio"]), "objectives": objectives, "recent": recent,
		"title": _t("meta.hub_title_equipped") % (title_name if title_name != "" else _t("meta.hub_title_none"))}
