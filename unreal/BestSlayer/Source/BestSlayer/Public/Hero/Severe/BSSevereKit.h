#pragma once

#include "CoreMinimal.h"
#include "Combat/BSAttackRunner.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSHeroStats.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Hero/Common/BSKitBolts.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "Hero/Severe/BSSevereConfig.h"
#include "Hero/Severe/BSSevereCrescents.h"

/**
 * Sévère en logique pure (GDD Héros & compétences > Sévère ; Contrôleur du héros F4, F7), portée sans changement de
 * comportement de `player.gd`, `hero_tick.gd`, `hero_attack.gd`, `hero_moves.gd`, `hero_rush.gd`, `hero_plunge.gd`,
 * `hero_skill.gd`, `hero_ultimate.gd`, `roster_kit.gd` (parties Sévère), `severe_crescents.gd` et `kit_bolts.gd`.
 *
 * Un appel de Tick = un tick de simulation à 60 Hz, dans l'ordre de `hero_tick.gd > step`. Le kit interroge le monde
 * (IBSHeroWorld : murs, sol, cibles, coups) et décrit au composant ce qu'il doit montrer (événements) et la vitesse
 * du corps. Les dégâts restent décidés par la cible (IBSHittable via IBSHeroWorld::ApplyHit), comme `Combat.hit`.
 *
 * Kit :
 *  - Attaque (clic) : Croissants d'obsidienne. Clic = un croissant, à gauche puis à droite ; tous partis, le clic
 *    suivant les écarte (finisher) et projette les tessons (augment) ; chaque touche pose une braise.
 *  - Clic maintenu au sol : Éventail d'éclats (charge, éclats perçants qui explosent au premier contact).
 *  - Saut : élévation (lévitation) ; saut pendant le combo = Envol de braise.
 *  - Clic en l'air : Frappe céleste (suspension, croissants qui piquent, onde au tick d'impact, descente douce).
 *  - Dash : glissade ; clic pendant ou juste après = Comète (ruée invulnérable, braise au contact, Sceau porté).
 *  - Compétence : Sceau de braise (pulsations, flammèches, détonation par le finisher ou la Frappe céleste,
 *    braises consommées = Braise royale).
 *  - Ultime : Couronne ardente (préparation invulnérable, vague en cône, croissants en éventail ; augments Double
 *    couronne et Bûchers de la Couronne).
 *  - Combos : Retour brûlant, Éclats enflammés, Couronne scellée, Contre-sort, Sceau porté.
 *
 * États exclusifs du corps (une seule ligne à la fois, comme `hero_tick.gd`) :
 * | État              | Entrée                                         | Sortie                                         |
 * |-------------------|------------------------------------------------|------------------------------------------------|
 * | Libre             | —                                              | clic → Coup ; dash → Dash ; saut ; clic en l'air → Frappe céleste ; maintien → Charge |
 * | Coup (croissant)  | clic, un croissant prêt                        | « done » → Libre ; dash → Dash (combo gardé)    |
 * | Charge            | clic maintenu hold_ticks au sol                | relâché → Éventail ; dash, saut, compétence, ultime, coup reçu → perdue |
 * | Dash              | touche, recharge finie, au sol ou dash aérien  | fin des ticks → Libre ; clic → Comète ; saut → Élévation |
 * | Comète            | clic pendant le dash ou dans la fenêtre        | fin de la ruée → Récupération (combo ouvert si touché) |
 * | Frappe céleste    | clic en l'air (1 tick après un saut, sinon 4)  | hover_ticks → Libre (descente)                  |
 * | Préparation ultime| ultime prêt                                    | windup écoulé → vague ; invulnérable            |
 *
 * Hors de ce portage (listé dans la PR) : objets de comportement (Finisher Explosif, Gant de Surcharge, rouille, écho
 * de dash, légendaires de `_item_fx`), PvP, effets visuels (le composant reçoit les événements).
 */

/** Entrées d'un tick. Mètres et m/s, Z en haut, lacet Unreal en degrés (positif = à droite). */
struct BESTSLAYER_API FBSSevereTickInput
{
	/** Appuis du tick (front montant). */
	bool bAttackPressed = false;
	bool bDashPressed = false;
	bool bJumpPressed = false;
	bool bSkillPressed = false;
	bool bUltimatePressed = false;
	/** Clic d'attaque tenu ce tick (charge de l'Éventail). */
	bool bAttackHeld = false;
	/** Direction voulue à plat (longueur ≤ 1), relative à la caméra. */
	FVector MoveDir = FVector(0, 0, 0);
	/** Visée du viseur fixe : lacet et tangage (degrés, positif = vers le haut). */
	float AimYawDeg = 0.f;
	float AimPitchDeg = 0.f;
	/** Lacet des croissants aimanté vers un ennemi proche (BSHitGeometry::MeleeSnapYaw, `hero_attack.gd > melee_yaw`). */
	float SwingYawDeg = 0.f;
	bool bHasSwingYaw = false;
	bool bGrounded = true;
	/** Pieds (m). */
	FVector Position = FVector(0, 0, 0);
	/** Vitesse réellement gardée par le déplacement du tick précédent (m/s). */
	FVector Velocity = FVector(0, 0, 0);
};

/** Vitesse voulue du corps (m/s), Z comprise : Sévère gère elle-même sa gravité (lévitation). */
struct BESTSLAYER_API FBSSevereMove
{
	FVector Velocity = FVector(0, 0, 0);
};

/** Ce que le composant doit montrer ou jouer. Aucun n'a d'effet sur la simulation. */
enum class EBSSevereEvent : uint8
{
	/** Son Name joué en At. */
	Sound,
	/** Secousse de caméra de Value (trauma). */
	Shake,
	/** Ressenti d'impact (`impact_feel`) : Name = clé `feedback.json > hitstop_ms`, Name2 = clé `shake` (vide = aucune),
	 *  Name3 = clé `shake > kick` sans « _m » (vide = aucun), Target = cible, Dir = du héros vers la cible. */
	Feel,
	/** Geste spécial (`special_attack`) : Name = charge, charge_cancel, charge_release, dash, plunge, ember_rise. */
	Special,
	/** Indice de combo pour le HUD (`combo_cue`) : Name = charge_ready, charge_full, seal_carry, burning_return,
	 *  ignited_shards, sealed_crown, counter_spell, dash_followup. */
	ComboCue,
	/** Départ d'un coup du combo : Step 0, 1 ou 2 (clip `animation_bank.clips.combo[Step]`), Dir. */
	Attacked,
	/** Un croissant part (Step 0 ou 1) ou l'écart est armé (Step 2), Dir = visée avec le tangage. */
	CrescentThrown,
	/** Les croissants s'écartent (finisher) : At = centre. */
	CrescentSplit,
	/** Frappe céleste : zone annoncée au sol (At, Value = rayon, Value2 = temps avant l'impact). */
	AirCastTelegraph,
	/** Éruption de feu (onde, détonation, explosion d'éclat, bûcher) : At = sol, Value = rayon, Value2 = force. */
	Eruption,
	/** Sceau posé (At, Value = rayon), déplacé (SealMoved), pulsation (SealPulse), effacé (SealCleared). */
	SealPlaced,
	SealMoved,
	SealPulse,
	SealCleared,
	/** Un projectile du kit touche : At = point d'impact. */
	BoltHit,
	/** Éventail relâché : At = origine, Value = part de charge, Value2 = nombre d'éclats. */
	FanRelease,
	DashStart,
	/** Élévation (saut de Sévère) : souffle de braise au sol (At). */
	Rise,
	/** Elle se pose (At). */
	Landed,
	/** Préparation de l'ultime : Value = durée (s), Dir = visée. */
	UltimateWindup,
	/** Sortie de l'ultime ou seconde vague (Name = « echo ») : At = origine, Dir, Value = portée, Value2 = demi-angle. */
	UltimateWave,
	/** Bûcher posé : At, Value = rayon, Value2 = délai. */
	PyrePlanted,
	/** Orbe ennemie renvoyée par un croissant (Target = orbe). */
	ProjectileReflected,
	Died,
	/** Fin de partie pendant la préparation de l'ultime : aucune vague. */
	UltimateCancel,
	/** Fin de partie : un éclat en vol s'éteint (At). */
	Fizzle,
	/** Fin de partie : tout ce qui était annoncé ou lancé s'arrête. */
	StandDown,
};

struct BESTSLAYER_API FBSSevereEventData
{
	EBSSevereEvent Type = EBSSevereEvent::Sound;
	FString Name;
	FString Name2;
	FString Name3;
	FVector At = FVector(0, 0, 0);
	FVector Dir = FVector(1, 0, 0);
	float Value = 0.f;
	float Value2 = 0.f;
	uint64 Target = 0;
	int32 Step = -1;
};

class BESTSLAYER_API FBSSevereKit : public IBSSevereCrescentHandler, public IBSKitBoltHandler
{
public:
	/**
	 * Réglages et catalogue de stats (`stats.json`) ; les bases du héros (max_health, armor) remplacent celles du
	 * catalogue (`player.gd > _build_stat_block`).
	 */
	void Configure(const FBSSevereConfig& InConfig, const FBSHeroStats& Catalog);
	const FBSSevereConfig& GetConfig() const { return Config; }
	/** Duel : préparation d'ultime d'au moins MinS secondes, pour qu'un adversaire ait le temps de la voir. */
	void HoldUltWindup(float MinS) { Config.UltWindup = FMath::Max(Config.UltWindup, MinS); }

	/** Avance d'un tick (1/60 s). */
	void Tick(const FBSSevereTickInput& In, IBSHeroWorld& World);
	/** Événements depuis le dernier ClearEvents (Tick, ReceiveHit) ; le composant les joue puis appelle ClearEvents. */
	const TArray<FBSSevereEventData>& GetEvents() const { return Events; }
	void ClearEvents() { Events.Reset(); }
	const FBSSevereMove& GetMove() const { return Move; }

	/** Coup d'un ennemi (`hero_hurt.gd > on_damage`, hors objets et PvP). */
	FBSHeroHurtResult ReceiveHit(const FBSHeroIncomingHit& Hit);
	/** Réapparition : kit remis à zéro, jauge gardée ; invulnérabilité et part de PV données par la partie. */
	void Respawn(float InvulnerabilitySeconds = 0.f, float HealthRatio = 1.f);
	/** Pose le corps et ses croissants d'un coup (apparition, réapparition) : rien ne vient de l'ancienne place. */
	void PlaceAt(const FVector& NewFeet, float YawDeg);
	/** Hauteur du modèle flottant au-dessus des pieds (m) : à donner au maillage, les croissants la suivent déjà. */
	float HoverLift() const { return Crescents.GetLift(); }

	// --- Stats et objets ---
	FBSHeroStats& GetStats() { return Stats; }
	const FBSHeroStats& GetStats() const { return Stats; }
	/** Après un changement de stats ou d'objets : PV max, armure, course, nombre de croissants (`sync_crescents`). */
	void SyncStats();
	/** Effet spécial d'objet (crown_pyres, unique_seal_burst) : nombre d'exemplaires portés. */
	void SetSpecialCount(const FString& Special, int32 Count);
	int32 SpecialCount(const FString& Special) const;

	/** Stat de dégâts du héros pour le paquet (`_hero_opts`) : damage_mult, × bonus d'esquive lue si renforcé. */
	float DamageStat() const;
	/** Coup d'un effet d'objet déjà porté : il charge l'ultime comme les autres coups du héros. */
	void CreditItemHit(const FString& Tag, bool bKilled);
	float CritChance() const { return Stats.Get(TEXT("crit_chance")); }
	float CritDamage() const { return Stats.Get(TEXT("crit_damage")); }

	// --- Lecture (HUD, animation, tests) ---
	const FBSHeroBody& GetBody() const { return Body; }
	FBSHeroBody& GetBody() { return Body; }
	/** Recharge complète de la compétence, objets compris (s). */
	float SkillCooldownTotal() const;
	const FBSUltimateGauge& GetGauge() const { return Gauge; }
	FBSUltimateGauge& GetGauge() { return Gauge; }
	const FBSSevereCrescents& GetCrescents() const { return Crescents; }
	/** 1 : l'ennemi visé est au fil, à la distance où le finisher frappe le plus fort. Les croissants s'allument. */
	float GetEdgeLit() const { return EdgeLit; }
	const FBSKitBolts& GetBolts() const { return Bolts; }
	const FBSAttackRunner& GetRunner() const { return Runner; }
	bool IsAttacking() const { return bAttacking; }
	int32 ComboStep() const { return CurrentStep; }
	bool IsCharging() const { return bCharging; }
	/** Perd la charge sans rien lancer ; il faut relâcher puis rappuyer pour recharger. */
	void AbandonCharge() { CancelCharge(); }
	/** Fin de partie : coup, charge, Frappe céleste et ultime s'arrêtent sans porter. */
	void StandDown();
	/** Part de charge (0..1), −1 sous le seuil (`current_ratio`). */
	float ChargeRatio() const;
	bool IsLunging() const { return StrikeTicksLeft > 0; }
	bool IsAirCasting() const { return AirCastLeft > 0; }
	bool IsUltimateWindup() const { return UltWindupTicks >= 0; }
	/** Ce que les règles d'un duel (PvP) ont besoin de savoir ; From et HeroPosition en mètres. */
	void DescribeDuel(const FVector& From, const FVector& HeroPosition, FBSHeroDuelState& Out) const;
	/** Invulnérable : corps (dash, après un coup, mort), Comète, préparation de l'ultime (`player.gd > is_invulnerable`). */
	bool IsInvulnerable() const;
	/** Préparation de l'ultime ou Frappe céleste en cours (`_severe_casting`) : pas de course, pas de compétence. */
	bool IsCasting() const { return UltWindupTicks >= 0 || AirCastLeft > 0; }
	float BodyYawDeg() const { return BodyYaw; }
	FVector AttackDir() const { return AttackDirection; }
	bool IsSealActive() const { return ZoneLeft > 0; }
	FVector SealCenter() const { return Zone; }
	int32 SealPulsesLeft() const { return ZoneLeft; }
	/** Rayon du Sceau (`skill.radius × braise_radius_mult`). */
	float SealRadius() const;
	/** Braises vives sur une cible (0 si aucune ou expirées). */
	int32 BraiseCount(uint64 Enemy) const;
	/** Distance au sol du point visé, bornée à [min(aim.ground_min_m, MaxM), MaxM] (`aim_ground_distance`). */
	float AimGroundDistance(float MaxM, const IBSHeroWorld& World) const;

	// --- Règles pures (testables seules) ---
	/** `hero_moves.gd > charge_ratio`. */
	static float ChargeRatioOf(int32 Ticks, int32 MinTicks, int32 FullTicks);
	/** `hero_moves.gd > fan_count`. */
	static int32 FanCount(const FBSSevereConfig& C, int32 Bonus);
	/** Éclats que lancerait l'Éventail maintenant. */
	int32 FanShards() const { return FanCount(Config, Stats.GetInt(TEXT("crescent_count_add"))); }
	/** `AimRules.ground_distance` (tangage en degrés, positif = vers le haut). */
	static float GroundDistance(float PitchDeg, float Height, float MinM, float MaxM);

	// IBSSevereCrescentHandler
	virtual void OnCrescentHit(uint64 Enemy, int32 Step, const FVector& Origin) override;
	virtual void OnCrescentSplit(const FVector& Center) override;
	virtual void OnProjectileReflected(uint64 Orb) override;
	// IBSKitBoltHandler
	virtual void OnBoltHit(FBSKitBolt& Bolt, uint64 Enemy, const FVector& Origin) override;
	virtual void OnBoltEnd(FBSKitBolt& Bolt, const FVector& Position, uint64 Struck) override;

private:
	// Ordre du tick
	void KitTick(float Dt);
	void TickChargeInput(const FBSSevereTickInput& In);
	void UpdateBodyRotation(float Dt, const FVector& InputDir);

	// Attaque
	EBSPressAnswer AttackAnswer() const;
	/** Début protégé de la Comète (`dash_attack.invulnerable_ticks`) ; toute la ruée si elle suit une esquive lue. */
	bool IsDashStrikeGuarded() const;
	void RequestAttack();
	void StartAttack();
	void ProcessAttack();
	void CancelAttack();
	void ClearComboFlags() { bComboHitLive = false; }
	bool IsFinisher() const { return !bSpecialDash && CurrentStep == 2; }

	// Dash et Comète
	bool DashReady() const;
	void StartDash(const FVector& InputDir);
	void ProcessDash();
	void EndDash();
	void StartDashAttack();
	void ProcessStrike();
	void ProcessStrikeRecover();
	bool CarrySeal(const FVector& From, const FVector& To, const FVector& Dir);
	void OnDashHit(uint64 Target);

	// Déplacement, élévation, Frappe céleste
	void ProcessMovement(const FVector& InputDir, bool bJumpPressed);
	bool CanJump() const;
	void DoJump();
	void OnJump(bool bWasAttacking, bool bWindowOpen, bool bWasOnFloor);
	void EmberRise();
	void StartAirCast();
	void ProcessAirCast();
	int32 SeverePlunge();

	// Charge
	bool CanStartCharge() const;
	bool CanKeepCharging() const;
	void StartCharge();
	void CancelCharge();
	void MovesCancel();
	void ReleaseCharge();
	void ReleaseFan(const FVector& Forward, float Ratio);

	// Compétence
	void UseSkill();
	void Detonate(const FVector& Point, bool bAnyRange, bool bCompleted, float Mult, const FString& Tag);
	void ClearSeal();
	void LaunchEmbers();
	void LaunchShards(const FVector& Center);
	void CutSkillCooldown(float Seconds);

	// Ultime
	void UseUltimate();
	void ReleaseUltimate();
	void ReleaseCrownEcho();
	void PlantPyre(const FVector& Position);
	void TickPyres();
	void TickSevereCombos();

	// Braises
	void AddBraise(uint64 Enemy);
	void ConsumeBraises(const TArray<uint64>& Touched);
	void FanBlast(FBSKitBolt& Bolt, const FVector& Position);

	// Coups
	FBSKitHitResult DealHit(uint64 Target, const FBSKitHit& Hit);
	/** `roster_kit.gd > _hit` : dégâts × skill_damage_mult, recul 5, feu, critique tiré. */
	int32 KitHit(uint64 Target, float Damage, const FVector& Origin, const FString& Tag);
	/** `roster_kit.gd > _area` : disque, renvoie les ennemis effectivement touchés. */
	void KitArea(const FVector& Center, float Radius, float Damage, const FString& Tag, TArray<uint64>& OutTouched);
	void Feel(uint64 Target, const FString& Kind, bool bCrit);
	void EmitFeel(uint64 Target, const FString& Hitstop, const FString& ShakeKey, const FString& Kick);

	// Monde et aides
	FVector FloorPoint(const FVector& P) const { return World->FloorPoint(P); }
	FVector GroundAhead(const FVector& Offset) const;
	FVector AimForward() const;
	float Stat(const TCHAR* Name) const { return Stats.Get(Name); }
	bool ClearTo(const FVector& Origin, uint64 Enemy) const;

	void Emit(EBSSevereEvent Type, const FString& Name = FString(), const FVector& At = FVector(0, 0, 0), float Value = 0.f,
		float Value2 = 0.f);
	void Sound(const FString& Name, const FVector& At);
	void Shake(float Amount);
	void Cue(const FString& Name) { Emit(EBSSevereEvent::ComboCue, Name); }
	void Special(const FString& Name) { Emit(EBSSevereEvent::Special, Name, Feet); }
	void Die();
	void ResetKit();
	/** Éclats, bûchers, braises et Sceau (pas les croissants). */
	void ClearFires();

	FBSSevereConfig Config;
	FBSHeroStats Stats;
	FBSHeroBody Body;
	FBSUltimateGauge Gauge;
	FBSAttackRunner Runner;
	FBSSevereCrescents Crescents;
	void WatchEdge(float Dt);
	float EdgeLit = 0.f;
	FBSKitBolts Bolts;

	TArray<FBSSevereEventData> Events;
	FBSSevereMove Move;
	/** Monde du tick en cours (valide pendant Tick seulement). */
	IBSHeroWorld* World = nullptr;

	struct FSpecial
	{
		FString Name;
		int32 Count = 0;
	};
	TArray<FSpecial> Specials;

	// Tick en cours
	FVector Feet = FVector(0, 0, 0);
	FVector Velocity = FVector(0, 0, 0);
	bool bGrounded = true;
	bool bWasGrounded = true;
	float AimYaw = 0.f;
	float AimPitch = 0.f;
	float SwingYaw = 0.f;
	bool bHasSwingYaw = false;
	float BodyYaw = 0.f;

	// Attaque
	bool bAttacking = false;
	bool bAttackBuffered = false;
	/** Frappe au rebond : multiplicateur de chaque croissant, fixé à son lancer. */
	float CrescentFactor[3] = {1.f, 1.f, 1.f};
	/** Coup qui a lancé chaque croissant, et s'il est une Trempe : le croissant touche plus tard. */
	int32 CrescentSwing[3] = {0, 0, 0};
	bool bCrescentTemper = false;
	bool bComboHitLive = false;
	/** Lien en attente après une Comète qui a touché (`_pending_combo_link = "dash"`). */
	bool bPendingDashLink = false;
	bool bSpecialDash = false;
	int32 CurrentStep = 0;
	FVector AttackDirection = FVector(1, 0, 0);
	FVector AimDirection = FVector(1, 0, 0);

	// Dash et Comète
	int32 TicksSinceDash = 999;
	int32 StrikeTicksLeft = 0;
	/** Dégâts de la Comète en cours : moindres si elle est martelée (FBSHeroReflex::RushYield). */
	float StrikeDamage = 0.f;
	int32 StrikeRecover = 0;
	bool bSealCarried = false;
	bool bDashStrikeConnected = false;
	TArray<uint64> StrikeHits;
	/** Récupération après l'Éventail (`_plunge_recover`) : ni course, ni coup, ni saut. */
	int32 PlungeRecover = 0;

	// Frappe céleste
	int32 AirCastLeft = 0;
	int32 AirCastTick = 0;
	bool bAirCastUsed = false;
	bool bHasAirTarget = false;
	FVector AirTarget = FVector(0, 0, 0);

	// Ultime
	int32 UltWindupTicks = -1;
	float EchoIn = -1.f;
	FVector EchoDir = FVector(1, 0, 0);
	float CrownScale = 1.f;
	bool bCrownEchoWave = false;
	struct FPyre
	{
		FVector Center = FVector(0, 0, 0);
		float Release = 0.f;
		TArray<uint64> Hits;
	};
	TArray<FPyre> Pyres;
	int32 PyresRemaining = 0;

	// Charge (Éventail)
	int32 HoldTicks = 0;
	bool bHoldEligible = false;
	bool bCharging = false;
	int32 ChargeTicks = 0;
	bool bChargeReadyShown = false;
	bool bChargeFullShown = false;

	// Sceau
	FVector Zone = FVector(0, 0, 0);
	int32 ZoneLeft = 0;
	int32 ZoneTotal = 0;
	float PulseIn = 0.f;
	/** Sceau affiché : SealCleared n'est envoyé qu'une fois. */
	bool bSealShown = false;

	// Braises
	struct FBraise
	{
		uint64 Enemy = 0;
		int32 Count = 0;
		float Expiry = 0.f;
	};
	TArray<FBraise> Braises;
	float KitClock = 0.f;
};
