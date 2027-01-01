"""Filme une courte scène d'un héros dans le vrai jeu, caméra du jeu, sans joueur.

Lancement (PowerShell) : unreal/tools/heros/filmer_heros.ps1 -Projet <BestSlayer.uproject> -Nom pack
Ce fichier tourne dans le jeu (UnrealEditor -game -ForceEnablePython) : il joue la partition SCENE en appelant les mêmes
fonctions que les touches, prend une image toutes les 1/30 s de jeu, puis quitte. À côté des images, journal.json dit
pour chaque image le moment de la scène et le geste affiché (UBSModelPresenter::GetPlayingClip).
Le contrôleur du joueur est mis en sommeil : sinon il remet les commandes à zéro à chaque image.
"""
import json
import os

import unreal

FPS = 30
OUT = os.environ["BS_FILM_SORTIE"]
OS = ["Hips", "Spine2", "Head"] + [s + b for s in ("Left", "Right") for b in ("Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot", "ToeBase")]      # suivis par mesurer_gestes.py
HEROS = os.environ.get("BS_FILM_HEROS") or "fantassin"
PACK = "/Game/BestSlayer/AnimationsParagon/%s/" % HEROS
LIB, SYS = unreal.GameplayStatics, unreal.SystemLibrary

# moment, durée (s), [(instant, action)] ; actions : méthodes de Film
SCENE = [
    ("attente", 1.5, []),
    ("course", 1.6, [(0, "avance")]),
    ("arrêt", 1.0, [(0, "halte")]),
    ("dash", 1.2, [(0, "avance"), (0.05, "dash"), (0.4, "halte")]),
    ("combo", 2.3, [(0.1 + 0.1 * i, "attaque") for i in range(8)]),
    ("charge", 3.2, [(0.1, "attaque"), (0.1, "tient"), (1.7, "lâche")]),
    ("coup montant", 2.2, [(0.1, "attaque"), (0.42, "saute")]),
    ("vrille", 2.4, [(0.1, "attaque"), (0.25, "attaque"), (0.3, "guette")]),      # le moulinet : deux coups, une pause, un coup
    ("lancer", 2.0, [(0.1, "lance")]),
    ("attaque après dash", 1.8, [(0, "avance"), (0.05, "dash"), (0.15, "attaque"), (0.4, "halte")]),
    ("saut", 1.8, [(0.1, "saute")]),
    ("plongée", 2.2, [(0.1, "saute"), (0.42, "attaque")]),
    ("touché léger", 1.4, [(0, "halte"), (0.1, "touche")]),
    ("touché lourd", 1.8, [(0.1, "frappe_fort")]),
    ("combat", 12.0, [(0, "chasse")]),
    ("_jauge", 1.2, [(0, "halte"), (0, "charge_jauge")]),                             # hors film : la jauge se charge aux dégâts subis
    ("ultime", 2.4, [(0, "halte"), (0.1, "ultime")]),
    ("ultime dégagé", 2.4, [(0, "halte"), (0, "entoure"), (0.1, "ultime")]),        # trois ennemis seulement : le geste se lit
    ("mort", 3.0, [(0.1, "tue")]),
]
COURTE = [          # les autres héros : une prise de moins d'une minute, sans combat
    ("attente", 2.2, []),
    ("course", 2.0, [(0, "avance")]),
    ("arrêt", 1.0, [(0, "halte")]),
    ("combo", 2.6, [(0, "face")] + [(0.1 + 0.1 * i, "attaque") for i in range(12)]),
    ("charge", 3.4, [(0, "face"), (0.1, "attaque"), (0.1, "tient"), (1.9, "lâche")]),
    ("compétence", 1.8, [(0.1, "lance")]),
    ("dash", 1.2, [(0, "avance"), (0.05, "dash"), (0.4, "halte")]),
    ("attaque après dash", 1.8, [(0, "face"), (0, "avance"), (0.05, "dash"), (0.1, "attaque"), (0.4, "halte")]),
    ("saut", 1.8, [(0.1, "saute")]),
    ("plongée", 2.2, [(0.1, "saute"), (0.42, "attaque")]),
    ("touché léger", 1.2, [(0, "halte"), (0.1, "touche")]),
    ("touché lourd", 1.4, [(0.1, "frappe_fort")]),
    ("_jauge", 3.5, [(0, "halte"), (0, "charge_jauge")]),
    ("ultime dégagé", 3.2, [(0, "halte"), (0, "entoure"), (0.1, "ultime")]),
    ("mort", 3.6, [(0.1 + 0.2 * i, "tue") for i in range(8)])      # répété : un coup juste avant laisse un temps d'invulnérabilité,
]
SCENE = SCENE if HEROS == "fantassin" else COURTE
FACING = {} if HEROS == "fantassin" else {"combo": 190, "charge": 230, "attaque après dash": 620}      # un ennemi immobile à cette distance (cm) : le contact se lit
FEW, PAUSE = 3, int(os.environ.get("BS_FILM_PAUSE", "23"))
ONLY = [m.strip() for m in os.environ.get("BS_FILM_MOMENTS", "").split(",") if m.strip()]     # vide : toute la scène
SCENE = [row for row in SCENE if not ONLY or row[0] in ONLY or row[0] == "_jauge" and any(m.startswith("ultime") for m in ONLY)]


def alive(kind):
    """Objets du monde en cours (sans les modèles de classe)."""
    return [o for o in unreal.ObjectIterator(kind) if not o.get_name().startswith("Default__") and o.get_world()]


class Film:
    def __init__(self):
        self.combat = self.world = None
        self.wait, self.clock, self.index = 0, 0, 0
        self.done, self.log, self.move, self.hunt, self.press, self.notes = set(), [], False, False, 0, []
        self.watch, self.chosen = 0, []
        self.arrival, self.arrived, self.halted = 0, False, False
        self.handle = unreal.register_slate_pre_tick_callback(self.tick)

    def reset(self, safe):
        """PV pleins et rien en attente, avec « safe » secondes d'invulnérabilité ; chaque héros a sa fonction."""
        if hasattr(self.combat, "reset_combat"):
            self.combat.reset_combat(1.0, safe)
        elif hasattr(self.combat, "reset_breche"):
            self.combat.reset_breche(safe, 1.0)
        elif hasattr(self.combat, "respawn_kit"):
            if SCENE[self.index][0].startswith("_"):
                self.combat.respawn_kit(safe, 1.0)
        elif SCENE[self.index][0].startswith("_"):      # la réapparition joue l'arrivée : hors film seulement
            self.combat.respawn_hero(self.hero.get_actor_location(), safe, 1.0)

    # --- actions ---
    def avance(self): self.move = True
    def halte(self): self.move = self.hunt = False
    def dash(self): self.combat.press_dash()
    def attaque(self): self.combat.press_attack()
    def tient(self): self.combat.set_attack_held(True)
    def lâche(self): self.combat.set_attack_held(False)
    def saute(self): self.combat.press_jump()
    def lance(self): self.combat.press_skill()

    def chasse(self):
        self.reset(16.0)   # les ennemis ne coupent ni le combat ni l'ultime qui suit
        self.hunt = True

    def touche(self):
        self.reset(0.0)
        self.hurt(6)

    def frappe_fort(self):
        self.reset(0.0)
        self.hurt(20)
        # apply_damage ne porte pas de recul : le coup lourd est annoncé au corps, comme le fait le kit
        breche = HEROS == "breche"
        info = unreal.BSBrecheHurtInfo() if breche else unreal.BSHeroHurtInfo()
        way = self.hero.get_actor_location() + self.hero.get_actor_forward_vector() * 200
        info.import_text("(bLanded=True,KnockbackCm=1600.0,From=(X=%f,Y=%f,Z=%f))" % (way.x, way.y, way.z) if breche else "(bLanded=True,Knockback=16.0)")
        self.combat.on_hero_hurt_bp.broadcast(info)

    def charge_jauge(self):
        for _ in range(40):
            if self.rig.get_ultimate() >= 1.0:
                break
            self.hurt(20)
            self.reset(0.0)

    def tue(self): self.hurt(99999)

    def ultime(self):
        self.notes.append("jauge d'ultime au moment de l'appui : %.2f" % self.rig.get_ultimate())
        self.combat.press_ultimate()

    def clear_spot(self):
        """Le point du sol le plus loin de tout mur et de toute caisse, à la hauteur du sol d'où part le héros."""
        here, Draw = self.hero.get_actor_location(), unreal.DrawDebugTrace.NONE
        def first(a, b):
            found = SYS.line_trace_single(self.world, a, b, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [self.hero], Draw, True)
            return found.to_tuple() if found and found.to_tuple()[0] else None
        def floor(x, y):
            found = first(unreal.Vector(x, y, here.z + 60), unreal.Vector(x, y, here.z - 400))
            return found[4].z if found else None
        base, best = floor(here.x, here.y), (0.0, here)
        for i in range(-10, 11):
            for j in range(-10, 11):
                x, y = i * 250.0, j * 250.0
                ground = floor(x, y)
                if base is None or ground is None or abs(ground - base) > 12:
                    continue
                free = 1500.0
                for k in range(24):
                    way = unreal.Rotator(roll=0, pitch=0, yaw=k * 15).get_forward_vector()
                    for up in (-50.0, 40.0, 160.0):
                        at = unreal.Vector(x, y, here.z + up)
                        found = first(at, at + way * 1500.0)
                        if found:
                            free = min(free, (found[4] - at).length())
                    if free <= best[0]:
                        break
                if free > best[0]:
                    best = (free, unreal.Vector(x, y, here.z))
        self.notes.append("zone dégagée : %.0f cm libres autour de (%.0f, %.0f)" % (best[0], best[1].x, best[1].y))
        return best[1]

    def guette(self): self.watch = 1

    def entoure(self):
        """Les ennemis les plus proches, posés en éventail devant le héros ; les autres restent cachés."""
        self.reset(0.0)          # sans invulnérabilité : le corps clignoterait
        foes = sorted((e for e in LIB.get_all_actors_of_class(self.world, unreal.BSEnemyBase) if not e.is_dead()), key=lambda e: e.get_distance_to(self.hero))
        self.chosen = foes[:FEW]
        for foe, turn in zip(self.chosen, (-50, 10, 70)):
            way = unreal.Rotator(roll=0, pitch=0, yaw=self.yaw + turn).get_forward_vector()
            here, ground = self.hero.get_actor_location(), foe.get_actor_location()
            foe.set_actor_location(unreal.Vector(here.x + way.x * 330, here.y + way.y * 330, ground.z), False, True)

    def face(self):
        """Un seul ennemi, droit devant et immobile, pour voir le contact."""
        foe = self.nearest()
        self.chosen = [foe] if foe else []
        if foe:
            way, here = unreal.Rotator(roll=0, pitch=0, yaw=self.yaw).get_forward_vector() * FACING[SCENE[self.index][0]], self.hero.get_actor_location()
            foe.set_actor_location(unreal.Vector(here.x + way.x, here.y + way.y, foe.get_actor_location().z), False, True)
            foe.set_actor_hidden_in_game(False)
            foe.set_actor_enable_collision(True)
            foe.set_actor_tick_enabled(False)

    def bone(self, mesh, name):
        """Position (cm) et quaternion de l'os, dans le monde."""
        here, turn = mesh.get_socket_location("mixamorig_" + name), mesh.get_socket_quaternion("mixamorig_" + name)
        return [round(v, 2) for v in (here.x, here.y, here.z)] + [round(v, 4) for v in (turn.x, turn.y, turn.z, turn.w)]

    def hurt(self, amount):
        if amount < 99999 and self.index < len(SCENE) and not SCENE[self.index][0].startswith("_"):
            self.notes.append("%s : PV avant le coup %.0f" % (SCENE[self.index][0], self.rig.get_health()))
        foe = self.nearest()
        LIB.apply_damage(self.hero, float(amount), None, foe, unreal.DamageType)

    def hold_foes(self, hold, free=()):
        """Hors combat, les ennemis attendent cachés : ils arrivent au hasard et couperaient les gestes à juger."""
        wish = hold
        for foe in LIB.get_all_actors_of_class(self.world, unreal.BSEnemyBase):
            hold = wish and foe not in free
            if foe.get_editor_property("hidden") != hold:
                foe.set_actor_hidden_in_game(hold)
                foe.set_actor_enable_collision(not hold)
                foe.set_actor_tick_enabled(not hold)

    # --- boucle ---
    def nearest(self):
        foes = [e for e in LIB.get_all_actors_of_class(self.world, unreal.BSEnemyBase) if not e.is_dead()]
        return min(foes, key=lambda e: e.get_distance_to(self.hero)) if foes else None

    def begin(self):
        kind = {"severe": "BSSevereKitComponent", "breche": "BSBrecheComponent", "demain_9": "BSDemain9KitComponent"}.get(HEROS, "BSHeroCombatComponent")
        found = [c for c in alive(getattr(unreal, kind)) if c.get_owner() and LIB.get_player_pawn(c, 0) == c.get_owner()]
        if not found:
            return False
        self.combat, self.hero, self.world = found[0], found[0].get_owner(), found[0].get_world()
        self.rig = self.hero.get_component_by_class(unreal.BSMatchHeroRig)
        self.show = self.hero.get_component_by_class(unreal.BSModelPresenter)
        self.pc = LIB.get_player_controller(self.world, 0)
        return self.show is not None and self.show.has_model()

    def tick(self, _):
        try:
            self.step()
        except Exception as error:          # une scène cassée rend la main au lieu de laisser le jeu ouvert
            unreal.log_error("FILM : %s" % error)
            self.end("erreur : %s" % error)

    def step(self):
        if self.combat is None or not self.wait:
            if not self.begin():
                self.clock += 1
                if self.clock > 60 * 60:
                    raise RuntimeError("aucun héros en jeu")
                return
            self.wait = 1
            return
        self.wait += 1
        moment = SCENE[self.index][0] if self.index < len(SCENE) else ""
        self.hold_foes(moment not in ("combat", "ultime"), self.chosen if moment in ("ultime dégagé", *FACING) else ())
        if self.wait < 12 * FPS:              # voile de chargement et arrivée du héros (elle peut partir 8 s après le début)
            return
        stage = self.hero.get_component_by_class(unreal.BSHeroEntranceComponent)
        if self.wait == 12 * FPS and stage and self.arrival < 20 * FPS:      # l'arrivée part au lever du voile : on filme une fois finie, pas pendant
            self.arrival = self.arrival + 1 if stage.is_locked() or not self.arrived else 20 * FPS
            self.arrived |= stage.is_locked()
            self.wait -= 1
            return
        if self.wait == 12 * FPS:
            self.pc.set_actor_tick_enabled(False)
            self.combat.set_editor_property("blink_on_hurt", False)   # un corps qui clignote ne se juge pas
            self.yaw = self.pc.get_control_rotation().yaw
            self.spot = self.clear_spot()
            self.clock = 0
        if self.index >= len(SCENE):
            self.end("scène complète")
            return
        name, span, acts = SCENE[self.index]
        if self.clock == 0:                   # l'entrée du héros remet le clignotement : il est recoupé à chaque moment
            self.combat.set_editor_property("blink_on_hurt", False)
            if name != "arrêt":               # chaque moment repart du même point, loin des murs et des caisses
                self.hero.set_actor_location(self.spot, False, True)
        now = self.clock / FPS
        if self.hunt:
            foe = self.nearest()
            if foe:
                way = foe.get_actor_location() - self.hero.get_actor_location()
                want = way.rotator().yaw
                self.yaw += max(-7.0, min(7.0, (want - self.yaw + 180) % 360 - 180))
                near = way.length() < 230
                self.move = not near
                self.press += 1
                if near and self.press % 3 == 0:
                    self.combat.press_attack()
            else:
                self.move = False
        pitch = self.pc.get_control_rotation().pitch
        self.pc.set_control_rotation(unreal.Rotator(roll=0, pitch=pitch, yaw=self.yaw))
        if not name.startswith(("ultime", "mort")) and self.pc.get_view_target() != self.hero:
            self.pc.set_view_target_with_blend(self.hero)          # une arrivée du décor prend la caméra : elle revient derrière le héros
        self.combat.set_aim_yaw(self.yaw)
        self.combat.set_move_input(unreal.Rotator(roll=0, pitch=0, yaw=self.yaw).get_forward_vector() if self.move else unreal.Vector())
        for i, (at, act) in enumerate(acts):
            if now >= at and (self.index, i) not in self.done:
                self.done.add((self.index, i))
                getattr(self, act)()
        if self.watch > 1 or self.watch and "combo_2" in str(self.show.get_playing_clip()):
            self.watch += 1                   # le jeu veut 25 à 40 pas de 1/60 s entre la fin du deuxième coup et l'appui
            if self.watch > PAUSE:
                self.watch = 0
                self.attaque()
        halted = unreal.GameplayStatics.is_game_paused(self.world)
        if halted and not self.halted:        # cartes de niveau ou menu : l'image resterait figée jusqu'à la fin
            self.notes.append("%s %.2f s : partie en pause, %s" % (name, now, [w.get_class().get_name() for w in unreal.ObjectIterator(unreal.UserWidget) if w.is_in_viewport() and w.is_visible()]))
            for screen in alive(unreal.BSOfferScreenWidget):
                self.notes.append("cartes ouvertes : %s, PV %.0f" % (screen.is_offer_open(), self.rig.get_health()))
        self.halted = halted
        if not name.startswith("_"):
            mesh, height = self.hero.get_component_by_class(unreal.SkeletalMeshComponent), lambda v: round(v.z - self.hero.get_actor_location().z, 1)
            self.log.append({"moment": name, "t": round(now, 3), "geste": self.show.get_playing_clip(), "héros_z": round(self.hero.get_actor_location().z, 1),
                             "corps_z": round(mesh.get_editor_property("relative_location").z, 1),       # hauteurs (cm) comptées depuis le centre du héros
                             "os_z": [height(mesh.get_socket_location("mixamorig_" + b)) for b in ("Hips", "Head", "LeftFoot", "RightFoot", "LeftHand", "RightHand")],
                             "pieds_xy": [[round(p.x, 1), round(p.y, 1)] for p in (mesh.get_socket_location("mixamorig_" + b) for b in ("LeftToeBase", "RightToeBase"))],
                             "héros_xy": [round(self.hero.get_actor_location().x, 1), round(self.hero.get_actor_location().y, 1)],
                             "os": [self.bone(mesh, b) for b in OS]})
            SYS.execute_console_command(self.world, "shot")
        self.clock += 1
        if self.clock >= span * FPS:
            self.clock, self.index = 0, self.index + 1

    def end(self, outcome):
        unreal.unregister_slate_pre_tick_callback(self.handle)
        clips = sorted({row["geste"] for row in self.log if row["geste"]})
        source = {c: "pack" if unreal.find_object(None, PACK + c + "." + c) else "modèle" for c in clips}
        with open(os.path.join(OUT, "journal.json"), "w", encoding="utf-8") as handle:
            json.dump({"issue": outcome, "bs.Anim.Pack": SYS.get_console_variable_int_value("bs.Anim.Pack"), "gestes": source,
                       "notes": self.notes, "images": self.log}, handle, ensure_ascii=False, indent=0)
        unreal.log("FILM : %s, %d images, gestes %s" % (outcome, len(self.log), source))
        SYS.quit_game(self.world or self.pc, None, unreal.QuitPreference.QUIT, False) if self.world else SYS.execute_console_command(None, "quit")


FILM = Film()
