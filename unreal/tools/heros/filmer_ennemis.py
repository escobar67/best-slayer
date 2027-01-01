"""Filme une courte scène d'un ennemi ou d'un boss dans le vrai jeu, caméra du jeu, sans joueur.

Lancement (PowerShell) : unreal/tools/heros/filmer_ennemis.ps1 -Projet <BestSlayer.uproject> -Ennemi faucheur -Nom k1-faucheur
L'arène d'entraînement est ouverte avec le Fantassin, à l'abri des coups. L'ennemi arrive, le héros le regarde sans bouger
(BS_FILM_REGARDE secondes), puis l'attaque avec ses vraies touches jusqu'à sa mort. Une image toutes les 1/30 s de jeu ;
journal.json dit pour chaque image le geste affiché, la phase et l'avancement de l'annonce.
"""
import json
import os

import unreal

FPS = 30
OUT, WHO = os.environ["BS_FILM_SORTIE"], os.environ["BS_FILM_ENNEMI"]
WATCH, SPAN, AFTER = (float(os.environ.get("BS_FILM_" + k) or d) for k, d in (("REGARDE", 8), ("DUREE", 24), ("APRES", 3)))
BOSS = WHO in ("contremaitre", "mere_crachat", "grand_recycleur", "astrarique")
SIDE = float(os.environ.get("BS_FILM_COTE") or (0 if BOSS else 44))        # la vue est tournée d'autant : sinon le héros cache l'ennemi ; un boss a déjà son cadrage
REACH = float(os.environ.get("BS_FILM_PORTEE") or (420 if BOSS else 210))      # à moins de tant de cm, le héros frappe
KIT = {"severe": "BSSevereKitComponent", "breche": "BSBrecheComponent", "demain_9": "BSDemain9KitComponent"}.get(os.environ.get("BS_FILM_HEROS"), "BSHeroCombatComponent")
PACK = "/Game/BestSlayer/AnimationsParagon/%s/" % WHO
LIB, SYS = unreal.GameplayStatics, unreal.SystemLibrary


class Scene:
    def __init__(self):
        self.combat = self.foe = None
        self.wait, self.clock, self.dead, self.press, self.asked = 0, 0, None, 0, 0
        self.log, self.notes, self.home = [], [], None
        self.handle = unreal.register_slate_pre_tick_callback(self.tick)

    def tick(self, _):
        try:
            self.step()
        except Exception as error:          # une scène cassée rend la main au lieu de laisser le jeu ouvert
            unreal.log_error("FILM : %s" % error)
            self.end("erreur : %s" % error)

    def begin(self):
        found = [c for c in unreal.ObjectIterator(getattr(unreal, KIT)) if not c.get_name().startswith("Default__") and c.get_world() and c.get_owner() and LIB.get_player_pawn(c, 0) == c.get_owner()]
        if not found:
            return False
        self.combat, self.hero, self.world = found[0], found[0].get_owner(), found[0].get_world()
        self.pc = LIB.get_player_controller(self.world, 0)
        show = self.hero.get_component_by_class(unreal.BSModelPresenter)
        return show is not None and show.has_model()

    def seek(self):
        """L'ennemi demandé, seul : les renforts d'un boss restent, ils font partie du combat."""
        kind = unreal.BSBossBase if BOSS else getattr(unreal, "BSPlay" + WHO.capitalize())
        foes = [a for a in LIB.get_all_actors_of_class(self.world, kind)]
        if foes or BOSS:
            return foes[0] if foes else None
        if not self.asked:
            SYS.execute_console_command(self.world, "EnableCheats")
            SYS.execute_console_command(self.world, "summon /Script/BestSlayer.BSPlay" + WHO.capitalize())
        self.asked += 1
        if self.asked > 5 * FPS:
            raise RuntimeError("l'ennemi n'est pas venu")
        return None

    def step(self):
        if self.combat is None or not self.wait:
            self.clock += 1
            if self.clock > 7200:
                raise RuntimeError("aucun héros en jeu")
            self.wait = 1 if self.begin() else 0
            return
        self.wait += 1
        self.combat.set_editor_property("blink_on_hurt", False)
        if "BSTrainingShield" not in [str(t) for t in self.hero.tags]:
            self.hero.tags = list(self.hero.tags) + ["BSTrainingShield"]
        if self.wait < (2 if BOSS else 8) * FPS:            # voile de chargement ; un boss commence son entrée aussitôt
            self.clock = 0
            return
        if self.foe is None:
            self.foe = self.seek()
            if self.foe is None:
                return
            if not BOSS:
                way, here = unreal.Rotator(roll=0, pitch=0, yaw=self.pc.get_control_rotation().yaw).get_forward_vector() * 700, self.hero.get_actor_location()
                self.foe.set_actor_location(unreal.Vector(here.x + way.x, here.y + way.y, here.z + 20), False, True)
            self.show = self.foe.get_component_by_class(unreal.BSModelPresenter)
            self.pc.set_actor_tick_enabled(False)
            self.yaw, self.clock = self.pc.get_control_rotation().yaw, 0
        now, live = self.clock / FPS, SYS.is_valid(self.foe)
        gone = not live or self.foe.is_dead()
        if gone and self.dead is None:
            self.dead = now
            self.notes.append("mort à %.2f s" % now)
        way = (self.foe.get_actor_location() - self.hero.get_actor_location()) if live else None
        if way:
            self.yaw += max(-8.0, min(8.0, (way.rotator().yaw - self.yaw + 180) % 360 - 180))
        self.pc.set_control_rotation(unreal.Rotator(roll=0, pitch=self.pc.get_control_rotation().pitch, yaw=self.yaw + SIDE))
        self.combat.set_aim_yaw(self.yaw)
        strike, near = now >= WATCH and not gone, way is not None and (way.x ** 2 + way.y ** 2) ** 0.5 < REACH
        self.combat.set_move_input(unreal.Rotator(roll=0, pitch=0, yaw=self.yaw).get_forward_vector() if strike and not near else unreal.Vector())
        self.press += 1
        if strike and near and self.press % 3 == 0:
            self.combat.press_attack()
        if live and self.show:
            body = self.foe.get_component_by_class(unreal.SkeletalMeshComponent)
            here = self.foe.get_actor_location()
            spot = self.pc.project_world_location_to_screen(here, False)
            spot = spot[-1] if isinstance(spot, tuple) else spot
            self.log.append({"ecran": [round(spot.x), round(spot.y)] if spot else None, "t": round(now, 3), "geste": self.show.get_playing_clip(), "phase": str(self.foe.get_boss_state() if BOSS else self.foe.get_phase()).split(".")[-1].split(":")[0],
                             "attaque": str(self.foe.get_current_attack()) if BOSS else "", "annonce": round(self.foe.get_windup_amount() if BOSS else self.foe.get_telegraph_amount(), 3),
                             "pv": round(self.foe.get_health()), "loin": round((way.x ** 2 + way.y ** 2) ** 0.5), "corps": body.get_name() if body else ""})
        SYS.execute_console_command(self.world, "shot")
        self.clock += 1
        if self.clock >= SPAN * FPS or self.dead is not None and now > self.dead + AFTER:
            self.end("scène complète")

    def end(self, outcome):
        unreal.unregister_slate_pre_tick_callback(self.handle)
        clips = sorted({row["geste"] for row in self.log if row["geste"]})
        source = {c: "pack" if unreal.find_object(None, PACK + c + "." + c) else "modèle" for c in clips}
        with open(os.path.join(OUT, "journal.json"), "w", encoding="utf-8") as handle:
            json.dump({"issue": outcome, "gestes": source, "notes": self.notes, "images": self.log}, handle, ensure_ascii=False, indent=0)
        unreal.log("FILM : %s, %d images, gestes %s" % (outcome, len(self.log), source))
        SYS.quit_game(self.world, None, unreal.QuitPreference.QUIT, False) if self.combat else SYS.execute_console_command(None, "quit")


SCENE = Scene()
