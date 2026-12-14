extends RefCounted
## Logique d'affichage de l'écran du Forgeron (refonte 2026-11-13), sans nœud : testable seule.
## Ne décide rien des règles (le serveur reste seul juge des achats) ; elle traduit l'état lu en états d'écran.
## GDD : design/gdd/artisanat-d-objets.md, design/gdd/monnaies-et-materiaux.md (« Forge de l'arme »).

## État d'une carte de voie.
const TRACK_OPEN := "open"            # on peut tenter l'achat (le bouton peut rester désactivé faute d'argent)
const TRACK_MASTERED := "mastered"    # la voie est à son rang maximal : « Maîtrisée »
const TRACK_WEAPON_MAX := "weapon_max"  # l'arme a atteint son rang total maximal


## État d'une voie : `track` vient de `MatchServer.forge_offer()` (clés `rank`, `max`).
static func track_status(track: Dictionary, weapon_rank: int, weapon_max: int) -> String:
	if int(track.get("rank", 0)) >= int(track.get("max", 3)):
		return TRACK_MASTERED
	if weapon_rank >= weapon_max:
		return TRACK_WEAPON_MAX
	return TRACK_OPEN


## Pastilles de rang : `true` = rang acquis (ex. rang 1 sur 3 → [true, false, false]).
static func pips(rank: int, max_rank: int) -> Array[bool]:
	var out: Array[bool] = []
	for i in maxi(max_rank, 0):
		out.append(i < rank)
	return out


## Verrou des mutations, lu dans `forge.json` > `mutations` (`ranks`, `list`) et l'état de la forge
## (`rank`, `mutations`). Renvoie :
##   `required`   rang d'arme exigé pour la prochaine mutation ;
##   `locked`     vrai si la prochaine mutation n'est pas encore accessible (rang trop bas) ;
##   `collapsed`  vrai si la section se résume à une phrase (verrouillée et aucune mutation active) ;
##   `complete`   vrai si toutes les mutations sont actives.
static func mutation_gate(state: Dictionary, mutation_cfg: Dictionary) -> Dictionary:
	var ranks: Array = mutation_cfg.get("ranks", [2, 4])
	var active: Array = state.get("mutations", [])
	var listed: Dictionary = mutation_cfg.get("list", {})
	var required := int(ranks[mini(active.size(), ranks.size() - 1)]) if not ranks.is_empty() else 0
	var locked := int(state.get("rank", 0)) < required
	var complete := not listed.is_empty() and active.size() >= listed.size()
	return {"required": required, "locked": locked and not complete,
		"collapsed": locked and active.is_empty() and not complete, "complete": complete}


## Coût en morceaux lisibles et ordonnés : [[quantité, ressource], …] en ignorant les zéros
## (ressources connues : `gold`, `ferrite`, `bones`).
static func cost_parts(cost: Dictionary) -> Array:
	var out: Array = []
	for id: String in ["gold", "ferrite", "bones", "sap"]:
		var n := int(cost.get(id, 0))
		if n > 0:
			out.append([n, id])
	return out


## Sépare une valeur et son détail entre parenthèses pour garder « avant → après » sur une ligne :
## « 52 (−34 % dégâts physiques) » et « 62 (−38 % dégâts physiques) » donnent
## {"before": "52", "after": "62", "detail": "−34 % → −38 % dégâts physiques", "detail_before": "−34 % dégâts physiques"}.
## Les mots de fin communs (« dégâts physiques ») ne sont écrits qu'une fois. Sans parenthèses : détail vide.
static func split_detail(before: String, after: String) -> Dictionary:
	before = tidy_number(before)
	after = tidy_number(after)
	var re := RegEx.create_from_string("^(.*?)\\s*\\((.+)\\)$")
	var mb := re.search(before)
	var ma := re.search(after)
	if mb == null or ma == null:
		return {"before": before, "after": after, "detail": "", "detail_before": ""}
	var db := mb.get_string(2).split(" ")
	var da := ma.get_string(2).split(" ")
	var common := 0
	# Seuls les mots (avec des lettres) sont mis en commun : les unités (« % ») restent de chaque côté
	while common < mini(db.size(), da.size()) - 1 and db[db.size() - 1 - common] == da[da.size() - 1 - common] \
			and db[db.size() - 1 - common].to_lower() != db[db.size() - 1 - common].to_upper():
		common += 1
	var head_b := " ".join(db.slice(0, db.size() - common))
	var head_a := " ".join(da.slice(0, da.size() - common))
	var tail := " ".join(db.slice(db.size() - common))
	var detail := head_b + " → " + head_a + ((" " + tail) if common > 0 else "")
	return {"before": mb.get_string(1), "after": ma.get_string(1), "detail": detail,
		"detail_before": mb.get_string(2)}


## Retire les décimales inutiles des nombres d'un texte affiché (virgule décimale) :
## « 32,00 pts » → « 32 pts », « 7,80 PV » → « 7,8 PV », « ×1,25 » inchangé.
## Écart « +0,28 m » entre deux valeurs affichées de même unité (« 3,08 m » → « 3,36 m ») ; "" si elles ne se
## comparent pas (préfixe « × », unités différentes, texte).
static func delta_text(before: String, after: String) -> String:
	var re := RegEx.create_from_string("^(\\d+(?:,\\d+)?)\\s*(.*)$")
	var mb := re.search(before.strip_edges())
	var ma := re.search(after.strip_edges())
	if mb == null or ma == null or mb.get_string(2) != ma.get_string(2):
		return ""
	var d := ma.get_string(1).replace(",", ".").to_float() - mb.get_string(1).replace(",", ".").to_float()
	if is_zero_approx(d):
		return ""
	var digits := tidy_number(("%.2f" % absf(d)).replace(".", ","))
	var unit := ma.get_string(2)
	return ("+" if d > 0.0 else "−") + digits + (" " + unit if unit != "" else "")


static func tidy_number(text: String) -> String:
	var re := RegEx.create_from_string("(\\d+),(\\d+)")
	var out := ""
	var last := 0
	for m in re.search_all(text):
		var decimals := m.get_string(2)
		while decimals.ends_with("0"):
			decimals = decimals.left(decimals.length() - 1)
		out += text.substr(last, m.get_start() - last) + m.get_string(1) + ("," + decimals if decimals != "" else "")
		last = m.get_end()
	return out + text.substr(last)


# --- Enchantement d'objets (GDD Artisanat d'objets, R3) ------------------------------------------------------------

## Phrase d'en-tête de la section (clé de traduction) selon les objets détenus (`MatchServer.enchant_items`).
static func enchant_hint(items: Array) -> String:
	if items.is_empty():
		return "forge.enchant_none"
	for item: Dictionary in items:
		if str(item.get("enchant", "")) == "":
			return "forge.enchant_open"
	return "forge.enchant_done"


## Objet montré par le sélecteur : `index` borné ; −1 (aucun choix encore) = premier objet pas encore enchanté.
static func enchant_cursor(items: Array, index: int) -> int:
	if items.is_empty():
		return -1
	if index >= 0:
		return clampi(index, 0, items.size() - 1)
	for i in items.size():
		if str((items[i] as Dictionary).get("enchant", "")) == "":
			return i
	return 0



# --- Fiche v3 de l'onglet Arme (maquette forge v5, 2026-12-14) -----------------------------------------------------

## Lignes de la liste de gauche, dans l'ordre : une par voie, puis les mutations (une ligne verrouillée tant que
## `mutation_gate` les résume à une phrase). Chaque ligne : `action` (requête au serveur, "" si verrouillée),
## `kind` ("track", "mutation" ou "locked"), `id`, `label`, `desc`, `stats`, `rank`, `max`, `done` (voie maîtrisée
## ou mutation active).
static func sheet_rows(offer: Dictionary, state: Dictionary, mutation_cfg: Dictionary, track_prefix: String) -> Array:
	var out: Array = []
	for track: Dictionary in offer.get("tracks", []):
		var rank := int(track.get("rank", 0))
		var top := int(track.get("max", 3))
		out.append({"action": track_prefix + str(track["id"]), "kind": "track", "id": str(track["id"]),
			"label": str(track.get("label", track["id"])), "desc": str(track.get("desc", "")),
			"stats": track.get("stats", {}), "rank": rank, "max": top, "done": rank >= top})
	var gate := mutation_gate(state, mutation_cfg)
	if bool(gate["collapsed"]):
		out.append({"action": "", "kind": "locked", "id": "mutations", "label": "", "desc": "", "stats": {},
			"rank": 0, "max": 0, "done": false, "required": int(gate["required"])})
		return out
	var active: Array = state.get("mutations", [])
	var listed: Dictionary = mutation_cfg.get("list", {})
	for branch: String in listed:
		var entry: Dictionary = listed[branch]
		out.append({"action": branch, "kind": "mutation", "id": branch, "label": str(entry.get("label", branch)),
			"desc": str(entry.get("desc", "")), "stats": entry.get("stats", {}), "rank": 0, "max": 0,
			"done": active.has(branch)})
	return out


## Index de la ligne à montrer : celle de `action` si elle existe encore, sinon la première voie encore ouverte,
## sinon la première ligne ; −1 si la liste est vide.
static func sheet_pick(rows: Array, action: String) -> int:
	for i in rows.size():
		if action != "" and str((rows[i] as Dictionary)["action"]) == action:
			return i
	for i in rows.size():
		var row: Dictionary = rows[i]
		if row["kind"] != "locked" and not bool(row["done"]):
			return i
	return 0 if not rows.is_empty() else -1
