#!/usr/bin/env bash
# Module audio : écrit $BS_OUT/BSAudioJsonFixture.h, qui remplit FBSAudioConfig depuis assets/data/audio.json (et
# heroes/fantassin.json > sfx, arena_maps.json) avec la MÊME règle que FBSAudioDataLoader (Unreal) : clés « _… »
# ignorées, réglages absents = défauts du code Godot. Les tests cloud tournent ainsi sur les vraies données du jeu.
set -euo pipefail
python3 - "$BS_REPO/assets/data" "$BS_OUT/BSAudioJsonFixture.h" <<'PY'
import json, sys, os
data, dst = sys.argv[1], sys.argv[2]
a = json.load(open(os.path.join(data, "audio.json"), encoding="utf-8"))
hero = json.load(open(os.path.join(data, "heroes", "fantassin.json"), encoding="utf-8"))
maps = json.load(open(os.path.join(data, "arena_maps.json"), encoding="utf-8"))
ctrl = json.load(open(os.path.join(data, "hero_controller.json"), encoding="utf-8"))
cues = json.load(open(os.path.join(os.environ["BS_REPO"], "unreal", "BestSlayer", "Data", "audio_cues.json"), encoding="utf-8"))
RULES = {"@telegraph": "Telegraph", "@telegraph_only": "TelegraphOnly", "@vocal": "Vocal", "@death": "Death", "@shot": "Shot", "@read_dodge": "ReadDodge", "@strike": "Strike"}
CU = []
for cue, val in cues["cues"].items():
    if cue.startswith("_") or not isinstance(val, str): continue
    CU.append(f"\tC.Cues.Add({json.dumps(cue, ensure_ascii=False)}); {{ TArray<FBSCueTerm>& L = C.Terms.AddDefaulted_GetRef();")
    for part in [p.strip() for p in val.split("+") if p.strip()]:
        if part.startswith("@sfx:"):
            key, _, fb = part[5:].partition("|")
            CU.append(f"\t\t{{ FBSCueTerm& T = L.AddDefaulted_GetRef(); T.Rule = EBSCueRule::HeroSfx; T.Arg = {json.dumps(key)}; T.Fallback = {json.dumps(fb)}; }}")
        elif part in RULES:
            CU.append(f"\t\t{{ FBSCueTerm& T = L.AddDefaulted_GetRef(); T.Rule = EBSCueRule::{RULES[part]}; }}")
        elif part.startswith(("@voice:", "@who:")):
            rule, _, arg = part[1:].partition(":")
            CU.append(f"\t\t{{ FBSCueTerm& T = L.AddDefaulted_GetRef(); T.Rule = EBSCueRule::{rule.capitalize()}; T.Arg = {json.dumps(arg)}; }}")
        elif part.startswith("@"):
            raise SystemExit(f"audio_cues.json : règle inconnue {part} ({cue})")
        else:
            CU.append(f"\t\t{{ FBSCueTerm& T = L.AddDefaulted_GetRef(); T.Arg = {json.dumps(part)}; }}")
    CU.append("\t}")
for key, name in [("boss_own_sounds","BossOwnSounds"),("boss_clips_played_elsewhere","BossClipsElsewhere"),("boss_clips_always_here","BossClipsAlwaysHere"),("shockwave_feels_with_sound","ShockwaveFeelsWithSound"),("presence_loops_played_elsewhere","PresenceLoopsElsewhere")]:
    for x in cues.get(key, []): CU.append(f"\tC.{name}.Add({json.dumps(x, ensure_ascii=False)});")
# Sons propres à Unreal (audio_cues.json > audio_overlay), fusionnés comme FBSAudioDataLoader::ApplyOverlay
ov = cues.get("audio_overlay", {})
for eid, ev in ov.get("events", {}).items():
    if not eid.startswith("_") and isinstance(ev, dict): a["events"][eid] = ev
for key in ("enemy_telegraphs", "enemy_vocals", "enemy_deaths", "enemy_impacts", "damage_types", "enemy_strikes"):
    if isinstance(ov.get(key), dict): a.setdefault(key, {}).update(ov[key])
L = []
def s(v): return json.dumps(str(v), ensure_ascii=False)
def f(v): return repr(float(v)) + "f"
def num(o, k, d): v = o.get(k, d) if isinstance(o, dict) else d; return v if isinstance(v, (int, float)) and not isinstance(v, bool) else d
def table(obj, name, kind="str"):
    for k, v in (obj or {}).items():
        if k.startswith("_"): continue
        if kind == "str" and isinstance(v, str): L.append(f"\tC.{name}.Set({s(k)}, {s(v)});")
        elif kind == "list" and isinstance(v, list): L.append(f"\tC.{name}.Set({s(k)}, {{{', '.join(s(x) for x in v)}}});")
        elif kind == "num" and isinstance(v, (int, float)) and not isinstance(v, bool): L.append(f"\tC.{name}.Set({s(k)}, {f(v)});")
def three(obj, k, name):
    v = obj.get(k) if isinstance(obj, dict) else None
    if isinstance(v, list) and len(v) >= 3:
        for i in range(3): L.append(f"\t{name}[{i}] = {f(v[i])};")
L.append(f"\tC.MaxVoices = {round(num(a,'max_voices',48))};")
L.append(f"\tC.MaxPerSound = {round(num(a,'max_per_sound',4))};")
L.append(f"\tC.PitchVariation = {f(num(a,'pitch_variation',0.05))};")
L.append(f"\tC.VolumeVariationDb = {f(num(a,'volume_variation_db',2.0))};")
table(a.get("buses"), "BusTrimDb", "num")
for eid, ev in a["events"].items():
    if eid.startswith("_") or not isinstance(ev, dict): continue
    files = ev["files"] if "files" in ev else ([ev["file"]] if ev.get("file") else [])
    duck = ev.get("duck")
    rule = "Always" if duck is True else ("BossOnly" if duck == "boss" else "None")
    L.append("\t{ FBSSoundEventDef& E = C.Events.AddDefaulted_GetRef();")
    L.append(f"\t\tE.Id = {s(eid)}; E.Bus = {s(ev.get('bus',''))}; E.VolumeDb = {f(num(ev,'volume_db',0))}; E.Priority = {round(num(ev,'priority',3))};")
    L.append(f"\t\tE.Pitch = {f(num(ev,'pitch',1))}; E.PitchVar = {f(num(ev,'pitch_var',-1))}; E.LengthS = {f(num(ev,'length_s',0))}; E.FadeS = {f(num(ev,'fade_s',0.05))}; E.MinIntervalS = {f(max(0.0, num(ev,'min_interval_s',0)))};")
    if isinstance(ev.get("floor_db"), (int, float)): L.append(f"\t\tE.bHasFloorDb = true; E.FloorDb = {f(ev['floor_db'])};")
    L.append(f"\t\tE.Duck = EBSDuckRule::{rule}; E.bUi = {str(bool(ev.get('ui', False))).lower()}; E.bLoop = {str(bool(ev.get('loop', True))).lower()}; E.bLocalOnly = {str(bool(ev.get('local_only', False))).lower()};")
    if ev.get("mouth"): L.append(f"\t\tE.Mouth = {s(ev['mouth'])};")
    for x in files: L.append(f"\t\tE.Files.Add({s(x)});")
    L.append("\t}")
for key, name, kind in [("combat_events","CombatEvents","str"),("damage_types","DamageTypes","str"),("enemy_telegraphs","EnemyTelegraphs","str"),
        ("enemy_impacts","EnemyImpacts","list"),("enemy_deaths","EnemyDeaths","str"),("enemy_shots","EnemyShots","str"),("enemy_vocals","EnemyVocals","str"),
        ("boss_telegraphs","BossTelegraphs","str"),("boss_vocals","BossVocals","str"),("boss_impacts","BossImpacts","list"),("voice_events","VoiceEvents","str"),("enemy_strikes","EnemyStrikes","str")]:
    table(a.get(key), name, kind)
for k, name, d in [("ambience_fade_s","AmbienceFadeS",2.5),("voice_min_gap_s","VoiceMinGapS",8.0),("voice_telegraph_guard_s","VoiceTelegraphGuardS",1.0),
        ("dedup_radius_m","DedupRadiusM",1.5),("duck_db","DuckDb",-4.0),("duck_hold_s","DuckHoldS",1.0)]:
    L.append(f"\tC.{name} = {f(num(a,k,d))};")
L.append(f"\tC.DedupMs = {round(num(a,'dedup_ms',40))};")
sp = a.get("spatial", {})
L.append(f"\tC.SpatialFullM = {f(num(sp,'full_m',5))}; C.SpatialSilentM = {f(num(sp,'silent_m',40))}; C.SpatialP1FloorDb = {f(num(sp,'p1_floor_db',-18))};")
m = a.get("music", {})
L.append("\tFBSMusicConfig& M = C.Music;")
three(m, "weights", "M.Weights")
L.append(f"\tM.WaveFull = {round(num(m,'wave_full',20))};")
t = m.get("thresholds")
if isinstance(t, list) and len(t) >= 2: L.append(f"\tM.Thresholds[0] = {f(t[0])}; M.Thresholds[1] = {f(t[1])};")
for k, name, d in [("smoothing_s","SmoothingS",2.0),("layer_fade_s","LayerFadeS",1.5),("theme_fade_s","ThemeFadeS",2.0),
        ("low_health_ratio","LowHealthRatio",0.2),("low_health_db","LowHealthDb",-27.0),("bpm","Bpm",120.0)]:
    L.append(f"\tM.{name} = {f(num(m,k,d))};")
three(m, "menu_layers", "M.MenuLayers"); three(m, "break_layers", "M.BreakLayers")
L.append(f"\tM.MatchTheme = {s(m.get('match_theme',''))};")
bl = m.get("boss_layers", {})
three(bl, "intro", "M.BossIntroLayers"); three(bl, "first", "M.BossFirstLayers"); three(bl, "last", "M.BossLastLayers")
L.append(f"\tM.BossLocalFallback = {s(str(m.get('boss_local_fallback','combat_contremaitre')).strip())};")
L.append(f"\tM.bBarSync = {str(bool(m.get('bar_sync', True))).lower()};")
L.append(f"\tM.BeatsPerBar = {round(num(m,'beats_per_bar',4))};")
for th, tv in (m.get("tempo") or {}).items():
    if th.startswith("_") or not isinstance(tv, dict): continue
    L.append(f"\t{{ FBSTempo& T = M.Tempo.AddDefaulted_GetRef(); T.Theme = {s(th)}; T.Bpm = {f(num(tv,'bpm',num(m,'bpm',120)))}; T.BeatsPerBar = {round(num(tv,'beats_per_bar',num(m,'beats_per_bar',4)))}; }}")
et = m.get("end_themes")
if isinstance(et, dict): L.append(f"\tM.EndVictory = {s(et.get('victory',''))}; M.EndDefeat = {s(et.get('defeat',''))}; M.EndDraw = {s(et.get('draw',''))};")
table(m.get("theme_gain_db"), "Music.ThemeGainDb", "num")
table(m.get("arena_themes"), "Music.ArenaThemes", "list")
L.append(f"\tM.ArenaRotateWaves = {round(num(m,'arena_rotate_waves',2))};")
pv = m.get("pvp", {})
for k, name, d in [("pressure","PvpPressure",0.6),("enemy_share","PvpEnemyShare",0.6),("breach","PvpBreach",0.25),("hurt","PvpHurt",0.15),("sudden","PvpSudden",0.75),("calm_volume","PvpCalmVolume",0.55)]:
    L.append(f"\tM.{name} = {f(num(pv,k,d))};")
three(pv, "boss_layers", "M.PvpBossLayers")
sc = ov.get("music_score")
if isinstance(sc, dict):
    L.append("\tM.Score.bOn = true;")
    for k, name in [("prep","Prep"),("break","Break"),("wave","Wave"),("boss_intro","BossIntro"),("boss_first","BossFirst")]: three(sc, k, "M.Score." + name)
    L.append(f"\tM.Score.FullAt[0] = {f(num(sc,'drums_full_at',0.5))}; M.Score.FullAt[1] = {f(num(sc,'bright_full_at',0.75))}; M.Score.CrowdFloor = {round(num(sc,'crowd_floor',8))};")
    three(sc, "menu", "M.Score.Menu")
    if "boss_melee" in sc: L.append(f"\tM.Score.BossMelee[0] = {f(sc['boss_melee'][0])}; M.Score.BossMelee[1] = {f(sc['boss_melee'][1])};")
    for k, name in [("base_full_at","BaseFullAt"),("enter_fade_s","EnterFadeS"),("cut_fade_s","CutFadeS"),("phase_break_s","PhaseBreakS")]:
        L.append(f"\tM.Score.{name} = {f(num(sc,k,0))};")
    if "theme_fade_s" in sc: L.append(f"\tM.ThemeFadeS = {f(sc['theme_fade_s'])};")
    table(sc.get("boss_hold_s"), "Music.Score.BossHoldS", "num"); table(sc.get("tonic"), "Music.Score.Tonic", "num"); table(sc.get("finale"), "Music.Score.Finale"); table(sc.get("theme_gain_db"), "Music.ThemeGainDb", "num")
    for th, tv in (sc.get("tempo") or {}).items():
        if not th.startswith("_"): L.append(f"\tfor (int32 I = M.Tempo.Num() - 1; I >= 0; --I) {{ if (M.Tempo[I].Theme == {s(th)}) {{ M.Tempo.RemoveAt(I); }} }}\n\t{{ FBSTempo& T = M.Tempo.AddDefaulted_GetRef(); T.Theme = {s(th)}; T.Bpm = {f(tv['bpm'])}; T.BeatsPerBar = {round(num(tv,'beats_per_bar',4))}; }}")
    et = sc.get("end_themes")
    if isinstance(et, dict): L.append(f"\tM.EndVictory = {s(et.get('victory',''))}; M.EndDefeat = {s(et.get('defeat',''))}; M.EndDraw = {s(et.get('draw',''))};")
for bid, bc in (a.get("boss_soundscape") or {}).items():
    if bid.startswith("_") or not isinstance(bc, dict): continue
    L.append(f"\t{{ FBSBossPresence& P = C.Presence.AddDefaulted_GetRef(); P.BossId = {s(bid)};")
    for lp in bc.get("loops", []):
        if not isinstance(lp, dict) or not lp.get("event"): continue
        L.append(f"\t\t{{ FBSPresenceLoop& Lp = P.Loops.AddDefaulted_GetRef(); Lp.Event = {s(lp['event'])}; Lp.Db = {f(num(lp,'db',-10))}; Lp.MovingDb = {f(num(lp,'moving_db',0))};"
                 f" Lp.bPitchFromRpm = {str(lp.get('pitch_from','') == 'rpm').lower()}; Lp.RpmRef = {f(num(lp,'rpm_ref',600))}; Lp.PitchMin = {f(num(lp,'pitch_min',0.8))}; Lp.PitchMax = {f(num(lp,'pitch_max',1.6))}; }}")
    iv = bc.get("idle_vocal_s")
    if isinstance(iv, list) and len(iv) >= 2: L.append(f"\t\tP.bIdleVocal = true; P.IdleVocalMinS = {f(iv[0])}; P.IdleVocalMaxS = {f(iv[1])};")
    L.append("\t}")
# Sections propres à Unreal, comme ParseWorldSound
if isinstance(ov.get("voices"), dict):
    v = ov["voices"]
    L.append(f"\tC.HeroVoices.bOn = {str(v.get('on') is True).lower()}; C.HeroVoices.ChainS = {f(num(v,'chain_s',1.3))}; C.HeroVoices.EffortMinS = {f(num(v,'effort_min_s',3.2))}; C.HeroVoices.EffortMaxS = {f(num(v,'effort_max_s',6.4))};")
if isinstance(ov.get("ready"), dict):
    v = ov["ready"]
    L.append(f"\tC.Ready.MinS = {f(num(v,'min_s',0))}; C.Ready.QuietS = {f(num(v,'quiet_s',0))}; C.Ready.GapS = {f(num(v,'gap_s',0))}; C.Ready.SoftDb = {f(num(v,'soft_db',-8))};")
if isinstance(ov.get("low_life_filter"), dict):
    v = ov["low_life_filter"]
    L.append(f"\tC.LowLife.Hz = {f(num(v,'hz',0))}; C.LowLife.RampS = {f(max(num(v,'ramp_s',0.5),0.05))}; C.LowLife.PushShare = {f(num(v,'push_share',1))}; C.LowLife.MusicDb = {f(num(v,'music_db',0))};")
if isinstance(ov.get("hurt_levels"), dict):
    v = ov["hurt_levels"]
    L.append(f"\tC.Hurt.bOn = true; C.Hurt.Light = {f(num(v,'light',0.07))}; C.Hurt.Heavy = {f(num(v,'heavy',0.2))};")
if isinstance(ov.get("near_miss"), dict):
    v = ov["near_miss"]
    L.append(f"\tC.NearMiss.bOn = true; C.NearMiss.StartM = {f(num(v,'start_m',11))}; C.NearMiss.WindowS = {f(num(v,'window_s',0.1))}; C.NearMiss.ShotM = {f(num(v,'shot_m',1.6))};")
    table(v.get("reach_m"), "NearMiss.Reach", "num")
if isinstance(ov.get("music_push"), dict):
    v = ov["music_push"]
    L.append("\tC.MusicPush.bOn = true;")
    for k, name, d in [("p1_db","P1Db",-6),("p2_db","P2Db",-4),("attack_ms","AttackMs",30),("hold_ms","HoldMs",120),("release_ms","ReleaseMs",240),("budget_db_s","BudgetDbS",0),("budget_s","BudgetS",4)]: L.append(f"\tC.MusicPush.{name} = {f(num(v,k,d))};")
    table(v.get("events"), "MusicPush.Events", "num")
if isinstance(ov.get("fx_push"), dict):
    v = ov["fx_push"]
    L.append("\tC.FxPush.bOn = true;")
    for k, name, d in [("near_m","NearM",10),("p1_db","P1Db",0),("p2_db","P2Db",0),("p3_db","P3Db",0),("p4_db","P4Db",0),("attack_ms","AttackMs",30),("hold_ms","HoldMs",300),("release_ms","ReleaseMs",150),("punch_ms","PunchMs",60),("budget_s","BudgetS",0),("budget_over_s","BudgetOverS",4),("mine_db","MineDb",-60),("crowd_db","CrowdDb",0),("crowd_from","CrowdFrom",0),("crowd_full","CrowdFull",1)]: L.append(f"\tC.FxPush.{name} = {f(num(v,k,d))};")
    L.append(f"\tC.FxPush.CrowdNear = {round(num(v,'crowd_near',0))};")
    table(v.get("events"), "FxPush.Events", "num")
if isinstance(ov.get("danger"), dict):
    v = ov["danger"]
    L.append(f"\tC.Danger.bOn = true; C.Danger.FullCount = {max(round(num(v,'full_count',3)),1)};")
    for k, name, d in [("other_db","OtherDb",0),("other_hz","OtherHz",0),("behind_hz","BehindHz",0),("unseen_share","UnseenShare",1),("mate_m","MateM",0),("window_s","WindowS",0.7)]: L.append(f"\tC.Danger.{name} = {f(num(v,k,d))};")
    table(v.get("reach_m"), "Danger.Reach", "num")
    for x in v.get("also", []): L.append(f"\tC.Danger.Also.Add({s(x)});")
if isinstance(ov.get("night"), dict):
    v = ov["night"]
    L.append(f"\tC.Night.CompThresholdDb = {f(num(v,'threshold_db',-18))}; C.Night.CompRatio = {f(num(v,'ratio',4))}; C.Night.CompGainDb = {f(num(v,'gain_db',4))};")
table(ov.get("hero_impacts"), "HeroImpacts", "list")
for x in ov.get("hero_swing_pitch", []): L.append(f"\tC.SwingPitch.Add({f(x)});")
if isinstance(ov.get("master"), dict):
    for k, name in [("threshold_db","CompThresholdDb"),("ratio","CompRatio"),("attack_ms","CompAttackMs"),("release_ms","CompReleaseMs")]:
        if k in ov["master"]: L.append(f"\tC.Master.{name} = {f(ov['master'][k])};")
if isinstance(ov.get("bodies"), dict):
    v = ov["bodies"]
    L.append(f"\tC.Bodies.bOn = true; C.Bodies.HardLandMs = {f(num(v,'hard_land_ms',11))}; C.Bodies.DashMs = {f(num(v,'dash_ms',13))}; C.Bodies.FoesMax = {round(num(v,'foes_max',0))}; C.Bodies.SeenDb = {f(num(v,'seen_db',0))};")
    table(v.get("floors"), "Bodies.Floors")
    for mid, m in (v.get("plates") or {}).items():
        if mid.startswith("_"): continue
        L.append(f"\t{{ FBSFloorPlates& P = C.Bodies.Plates.AddDefaulted_GetRef(); P.Map = {s(mid)}; P.Floor = {s(m.get('floor','metal'))}; P.AboveM = {f(num(m,'above_m',0))};")
        for key, name in [("mould","Mould"),("grates","Grates")]:
            for row in m.get(key, []): L.append(f"\t\tP.{name}.Add({{{', '.join(f(x) for x in row)}}});")
        L.append("\t}")
    for who, w in (v.get("walkers") or {}).items():
        L.append(f"\t{{ FBSWalkerDef& W = C.Bodies.Walkers.AddDefaulted_GetRef(); W.Id = {s(who)}; W.StrideM = {f(max(num(w,'stride_m',1.9),0.3))};")
        for k, name in [("weight","Weight"),("gear","Gear"),("rustle","Rustle"),("jump","Jump"),("land","Land"),("land_hard","LandHard")]: L.append(f"\t\tW.{name} = {s(w.get(k,''))};")
        L.append("\t}")
if isinstance(ov.get("places"), dict):
    v = ov["places"]
    L.append(f"\tC.Places.FloorDb = {f(num(v,'floor_db',-80))}; C.Places.CalmLiftDb = {f(num(v,'calm_lift_db',0))}; C.Places.CalmMusicDb = {f(num(v,'calm_music_db',0))}; C.Places.LiftS = {f(num(v,'lift_s',2.5))};")
    for mid, pts in (v.get("maps") or {}).items():
        L.append(f"\t{{ C.Places.Maps.Add({s(mid)}); TArray<FBSPlacePoint>& Ps = C.Places.Points.AddDefaulted_GetRef();")
        for p in pts:
            e = p.get("every_s") or [0, 0]
            L.append(f"\t\t{{ FBSPlacePoint& P = Ps.AddDefaulted_GetRef(); P.Event = {s(p['event'])}; P.At = FVector({p['at'][0]}, {p['at'][1]}, {p['at'][2]}); P.MinS = {f(e[0])}; P.MaxS = {f(e[1])}; }}")
        L.append("\t}")
H = []
for k, v in (hero.get("sfx") or {}).items():
    if not k.startswith("_") and isinstance(v, str): H.append(f"\tT.Set({s(k)}, {s(v)});")
amb = (maps.get("maps", {}).get("fonderie", {}) or {}).get("ambience", "")
rd = (ctrl.get("read_dodge", {}) or {}).get("sound", "esquive_lue")
with open(dst, "w", encoding="utf-8") as out:
    out.write("// Généré par modules/audio.fixture.sh depuis assets/data/ : ne pas modifier.\n#pragma once\n#include \"Audio/BSAudioRules.h\"\n")
    out.write("namespace BSAudioJsonFixture {\ninline void Fill(FBSAudioConfig& C) {\n\tC = FBSAudioConfig();\n" + "\n".join(L) + "\n}\n")
    out.write("inline void FantassinSfx(FBSStringTable& T) {\n" + "\n".join(H) + "\n}\n")
    out.write("inline void SkillCooldowns(FBSFloatTable& T) {\n")
    for who in ("fantassin", "severe", "demain_9", "breche"):
        out.write(f"\tT.Set({s(who)}, {f(json.load(open(os.path.join(data, 'heroes', who + '.json'), encoding='utf-8'))['skill']['cooldown'])});\n")
    out.write("}\n")
    out.write("inline void Cues(FBSCueTable& C) {\n\tC = FBSCueTable();\n" + "\n".join(CU) + "\n}\n")
    out.write(f"inline FString FonderieAmbience() {{ return {s(amb)}; }}\ninline FString ReadDodgeSound() {{ return {s(rd)}; }}\n}}\n")
PY
