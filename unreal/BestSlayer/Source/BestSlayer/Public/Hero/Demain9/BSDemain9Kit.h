#pragma once

#include "CoreMinimal.h"
#include "Combat/BSAttackRunner.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSHeroStats.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "Hero/Demain9/BSDemain9Config.h"

/**
 * Demain-9 en logique pure, 60 Hz fixes : tout son kit, fidèle au jeu Godot actuel.
 * Portage de `roster_kit.gd` (partie demain_9), `hero_moves.gd` (Élan, Talon à retardement, Piqué, échos, Paradoxe),
 * `hero_attack.gd` (combo « Contretemps »), `hero_rush.gd` (dash, percée, ruées), `hero_ultimate.gd`, `hero_tick.gd`
 * et `hero_skill.gd`. GDD : design/gdd/heros-et-competences.md (Demain-9), audit des héros du 2026-12-05 (§3.2).
 *
 * Le monde est injecté (IBSHeroWorld) et appelé de façon synchrone, comme `HitQuery` et `Combat.hit` dans Godot :
 * requêtes de cibles, coups, déplacements imposés (Aller-retour, retour, pas de l'ultime), tirage du critique.
 * Le corps commun (FBSHeroBody) tient PV, dash, mémoires d'entrée, étourdissement et recharge de la compétence.
 *
 * États (un seul à la fois, hors échos et ancre qui vivent en parallèle) et transitions :
 * | État              | Entrée                                             | Sortie                                              |
 * |-------------------|----------------------------------------------------|-----------------------------------------------------|
 * | Libre             | —                                                  | clic → Coup ; dash → Dash ; clic maintenu → Charge  |
 * | Coup (combo)      | clic au sol : coups 1, 2, 3 ou Talon (clic, clic, pause, clic) | fin des phases → Libre ; dash → Dash   |
 * | Charge (Élan)     | clic maintenu `hold_ticks` hors préparation/actif  | relâché → Ruée Élan (ou rien sous `min_ticks`)      |
 * | Dash              | dash prêt, hors ultime et percée ratée             | fin → Libre ; clic → Percée ; saut                  |
 * | Ruée (percée/Élan)| clic pendant le dash (ou juste après) / relâché    | fin → Récupération ; Élan : dash l'annule           |
 * | Récupération      | fin de ruée                                        | fin → Libre (coup 2 si percée touchée, finisher si Élan) |
 * | Piqué             | clic en l'air (≥ 4 ticks), rebonds < max           | touche → Rebond (Libre en l'air) ; sol → Récup. de Piqué |
 * | Préparation ultime| jauge pleine, hors dash/ruée/plongée               | après `windup` → Voyage (appuis)                    |
 * | Voyage de l'ultime| départ de l'ultime avec des cibles                 | appuis faits → retour au point d'incantation → Libre |
 *
 * En parallèle : ancre de l'Aller-retour (posée → retour par la compétence ou expiration), marques, échos retardés
 * (Talon, Élan, Élan inversé), échos de l'ultime, réserve de soin de Temps volé, jauge d'ultime.
 *
 * Écarts assumés (hors de la partie courte, ou propres au jeu en ligne) : pas de PvP ni de réseau (prédiction, répliques),
 * pas d'objets génériques (seulement les augments de Demain-9 et les stats), pas de coupe de retour ni d'objets
 * « Finisher Explosif », « Gant de Surcharge », légendaires de comportement.
 */

/** Entrées d'un tick. Mètres et m/s, Z en haut, lacet Unreal en degrés. */
struct BESTSLAYER_API FBSDemain9Input
{
	bool bAttackPressed = false;
	/** Clic gardé enfoncé à ce tick (charge de l'Élan). */
	bool bAttackHeld = false;
	bool bDashPressed = false;
	bool bJumpPressed = false;
	bool bSkillPressed = false;
	bool bUltimatePressed = false;
	/** Direction voulue à plat (longueur ≤ 1), déjà relative à la caméra. */
	FVector MoveDir = FVector(0, 0, 0);
	/** Lacet visé (centre de l'écran) : compétence, ultime, charge, Piqué, percée hors dash (`aim_forward`). */
	float AimYawDeg = 0.f;
	/** Lacet des coups du combo, aimanté par BSHitGeometry::MeleeSnapYaw (`hero_attack.gd > melee_yaw`). */
	float SwingYawDeg = 0.f;
	bool bHasSwingYaw = false;
	/** Tangage visé (degrés, positif = vers le haut) : le secteur du combo s'incline vers le viseur. */
	float AimPitchDeg = 0.f;
	bool bGrounded = true;
	/** Pieds du héros (m). */
	FVector Position = FVector(0, 0, 0);
	/** Vitesse réellement gardée par le mouvement (m/s). */
	FVector Velocity = FVector(0, 0, 0);
	/** Place libre jusqu'à la cible dans l'axe du coup (m) ; négative = pas de cible, aucun pas imposé. */
	float StepRoomM = -1.f;
};

/** Ce que le corps doit faire à ce tick. */
struct BESTSLAYER_API FBSDemain9Move
{
	/** Vitesse voulue (m/s). Z n'est imposée que si bOverrideZ (sinon la gravité du personnage s'applique). */
	FVector Velocity = FVector(0, 0, 0);
	bool bOverrideZ = false;
	bool bJumped = false;
	/**
	 * Fin du voyage de l'ultime : le héros est posé au point d'incantation sans collision (Godot `global_position =`),
	 * le composant le téléporte en TeleportTo (m, pieds).
	 */
	bool bTeleport = false;
	FVector TeleportTo = FVector(0, 0, 0);
};

/** Événements du tick, pour l'animation, les sons, les VFX et le HUD (positions en mètres). */
enum class EBSDemain9Event : uint8
{
	/** Départ d'un coup du combo (Step, bFinisher, bPause = Talon à retardement, Dir). */
	SwingStart,
	/** Tick actif d'un coup (Dir = axe du secteur, HalfAngleDeg, Reach, PitchDeg ; bDisc = cible collée). */
	SwingActive,
	SwingEnd,
	/** Orbes ennemies renvoyées par un coup d'épée (Count) : son « reflect ». */
	OrbReflected,
	/** Coup, ruée ou charge coupé avant sa fin : l'animation de coup s'arrête. */
	AttackCancelled,
	DashStart,
	DashEnd,
	Jump,
	/** Ruée en ligne : percée (bCharge faux) ou Élan (bCharge vrai), Dir. */
	LungeStart,
	LungeEnd,
	/** Charge de l'Élan : départ, seuil atteint (« charge_ready »), pleine (« charge_full », son full_sound), relâchée, perdue. */
	ChargeStart,
	ChargeReady,
	ChargeFull,
	ChargeRelease,
	ChargeCancel,
	/** Piqué : départ (Dir), rebond sur une touche, arrivée au sol sans toucher. */
	DiveStart,
	DiveBounce,
	DiveLand,
	/** Piqué coupé sans rebond ni arrivée au sol (étourdi, compétence, ultime, durée maximale) : la pose s'arrête. */
	DiveEnd,
	/** Écho retardé posé (Talon : bDisc faux, secteur From/Dir/Reach/HalfAngleDeg ; Élan : segment From → To, Radius ; Ticks). */
	EchoScheduled,
	/** Écho qui frappe (Tag : talon_echo, elan_echo, elan_inverse, paradoxe ; Count = cibles touchées). */
	EchoFired,
	/** Échos en attente retirés sans frapper (mort, réapparition) : effacer leurs télégraphes. */
	EchoesCleared,
	/** Ancre posée (From = point de l'ancre au sol, Ticks = durée en ticks) / effacée (retour ou expiration). */
	AnchorPlaced,
	AnchorCleared,
	/** Pas imposé (Aller, retour, appui de l'ultime) de From à To : traînée de temps. */
	Step,
	/** Retour à l'ancre de From à To (balayage, Count = cibles touchées). */
	Return,
	/** Marque posée ou prolongée sur TargetId (au point To, Ticks = durée qui reste). */
	MarkPlaced,
	/** Marque retirée de TargetId (Count = 1 : consommée par le retour, 0 : expirée ou effacée). */
	MarkCleared,
	/** Des coups ont porté à ce tick (combo ou ruée) : un seul son et une seule onde pour le groupe (Count, bFinisher, bCrit, bCharge, Tag). */
	Impact,
	UltimateWindup,
	UltimateRelease,
	/** Appui de l'ultime sur TargetId (« echo_step ») ; To = point de l'écho laissé. */
	UltimateStrike,
	/** Écho de l'ultime qui éclate en To (Radius, Count). */
	UltimateEcho,
	/** Point zéro (légendaire) : explosion en To, Radius. */
	ZeroPoint,
	/** Retour au point d'incantation (« demain_ultimate_land »). */
	UltimateLand,
	/** Ultime coupé (mort, réapparition) : préparation, voyage et caméra s'arrêtent. */
	UltimateCancel,
	/** La jauge vient de se remplir : l'ultime est prêt. */
	UltimateReady,
	/** Repère de combo pour le son et les VFX (Cue). */
	Cue,
};

/** Repères de combo (`combo_cue` côté Godot). */
enum class EBSDemain9Cue : uint8
{
	None,
	TempoCut,
	HeelRefund,
	CounterTime,
	Paradox,
	ReverseElan,
	AnchoredDive,
	AnchoredDiveRefund,
	DashFollowUp,
	ChargeFollowUp,
	/** Légendaire « Trois temps » : le dernier écho recharge l'Aller-retour. */
	EchoMarksReset,
	/** Augment « Temps rendu » : la réserve de Temps volé est remplie. */
	ReserveRefill,
	/** L'écho resté au départ est mûr : rappeler maintenant le fait frapper bien plus fort. */
	EchoRipe,
};

struct BESTSLAYER_API FBSDemain9EventData
{
	EBSDemain9Event Type = EBSDemain9Event::SwingStart;
	EBSDemain9Cue Cue = EBSDemain9Cue::None;
	int32 Step = -1;
	bool bFinisher = false;
	bool bPause = false;
	bool bCharge = false;
	bool bDisc = false;
	/** Au moins un coup critique dans le groupe (Impact). */
	bool bCrit = false;
	int32 ActiveIndex = 0;
	int32 ActiveCount = 0;
	int32 Ticks = 0;
	int32 Count = 0;
	FVector Dir = FVector(1, 0, 0);
	FVector From = FVector(0, 0, 0);
	FVector To = FVector(0, 0, 0);
	float Reach = 0.f;
	float HalfAngleDeg = 0.f;
	float Radius = 0.f;
	float PitchDeg = 0.f;
	/** Part de charge relâchée, 0..1 (ChargeRelease). */
	float Ratio = 0.f;
	uint64 TargetId = 0;
	/** Numéro de l'écho : relie EchoScheduled à son EchoFired (0 = sans objet). */
	int32 EchoId = 0;
	FString Tag;

	/** Premier tick actif du coup : ActiveIndex compte à partir de 1. À tester pour ce qui part une fois par coup (traînée, son). */
	bool IsFirstActive() const { return ActiveIndex == 1; }
};

/** Un coup qui a porté (chiffres de dégâts, étincelles, son d'impact). */
struct BESTSLAYER_API FBSDemain9HitRecord
{
	uint64 Target = 0;
	FString Tag;
	FString DamageType;
	int32 Final = 0;
	bool bCrit = false;
	bool bKilled = false;
	bool bArea = false;
	/** Coup renforcé par une esquive lue. */
	bool bEmpowered = false;
	/** Numéro de la frappe (FBSKitHit::Blow). */
	int32 Blow = 0;
	FVector From = FVector(0, 0, 0);
};

/** Ressenti cumulé du tick (feedback.json) : le composant le joue (gel, secousse, kick). */
struct BESTSLAYER_API FBSDemain9Feedback
{
	/** Gel le plus long demandé ce tick (ms), 0 = aucun. */
	int32 HitstopMs = 0;
	/** Corps figés avec le héros (cibles touchées). */
	TArray<uint64> FrozenTargets;
	float Trauma = 0.f;
	float KickM = 0.f;
	FVector KickDir = FVector(0, 0, 0);
	void Stop(int32 Ms) { HitstopMs = FMath::Max(HitstopMs, Ms); }
	void Shake(float Amount) { Trauma += Amount; }
	void Kick(float M, const FVector& Dir) { if (M > KickM) { KickM = M; KickDir = Dir; } }
};

class BESTSLAYER_API FBSDemain9Kit
{
public:
	static constexpr float TickSeconds = 1.f / 60.f;
	/** Marge des conversions secondes → ticks (`player.gd > TICK_EPSILON`). */
	static constexpr float TickEpsilon = 0.000001f;

	// --- Valeurs codées en dur côté Godot pour Demain-9 (écarts code / données, signalés dans la PR) ---
	/** Demi-angle du secteur de chaque coup du combo (`hero_attack.gd > deal_hits`) ; `attack.half_angle_deg` est ignoré. */
	static constexpr float SwingHalfAngles[3] = {24.f, 41.f, 61.f};
	/** Portée du coup 2 × 0,90 (`hero_attack.gd > deal_hits`). */
	static constexpr float Step2RangeFactor = 0.9f;
	/** Élan donné au départ d'un coup (m/s) : 3,4, finisher 4,5 (`hero_attack.gd > start`). */
	static constexpr float StepForward = 3.4f;
	static constexpr float FinisherStepForward = 4.5f;
	/** Cible collée touchée dès le premier tick actif (m, `hero_attack.gd > deal_hits`). */
	static constexpr float CloseRange = 0.4f;
	/** Recul des coups du kit (Aller, retour, appuis, échos de l'ultime) : `roster_kit.gd > _hit`. */
	static constexpr float KitKnockback = 5.f;
	/** Secousse au départ de l'ultime (`hero_ultimate.gd > release`). */
	static constexpr float UltReleaseTrauma = 0.6f;
	/** Secousse d'un rebond du Piqué (`hero_moves.gd > _bounce`). */
	static constexpr float DiveBounceTrauma = 0.3f;
	/** Ticks d'envol avant qu'un clic devienne un Piqué (`hero_attack.gd > request`). */
	static constexpr int32 DiveAirborneTicks = 4;
	/** Hauteurs (m) : poitrine des ruées et du retour (0,9), départ du balayage du Piqué (0,6), ligne de vue du Point zéro (0,65). */
	static constexpr float ChestHeight = 0.9f;
	static constexpr float DiveSweepHeight = 0.6f;
	static constexpr float ClearLineHeight = 0.65f;
	/** Rayon du balayage de l'aller et du retour (m, `roster_kit.gd`). */
	static constexpr float ReturnSweepRadius = 0.85f;
	/** Rayon d'un Élan inversé (m) : l'écho part de l'ancre si elle est à plus de 0,5 m de l'arrivée. */
	static constexpr float ReverseElanMinDistance = 0.5f;
	/** Sortie de ruée (× vitesse de course). */
	static constexpr float LungeExitSpeedFactor = 0.5f;
	/** Hauteur des disques de coup (m, `hit_query.gd > disc`) : pas vertical de la recherche de cibles de l'ultime. */
	static constexpr float DiscBandHeight = 2.4f;

	void Configure(const FBSDemain9Config& InConfig);
	const FBSDemain9Config& GetConfig() const { return Config; }
	/** Duel : préparation d'ultime d'au moins MinS secondes, pour qu'un adversaire ait le temps de la voir. */
	void HoldUltWindup(float MinS) { Config.UltWindup = FMath::Max(Config.UltWindup, MinS); }

	/** Stats du héros (catalogue `stats.json`, augments) : à charger avant Configure ou après, sans effet sur l'état. */
	FBSHeroStats Stats;
	/** Ajoute un effet spécial d'objet (echo_marks, zero_point, unique_anchor_burst). */
	void AddSpecial(const FString& Name) { Specials.Add(Name); }
	/** Retire un exemplaire de l'effet ; faux s'il n'est pas porté. */
	bool RemoveSpecial(const FString& Name);
	/**
	 * Reporte sur le corps les stats qu'il garde (max_health, armor, knockback_resist). Fait à chaque tick ; à appeler
	 * après un changement hors tick si le HUD doit le voir tout de suite. PV max : `StatFormulas.apply_max_health_change`.
	 */
	void RefreshStats();
	/** Gravité du personnage : `gravity_multiplier` × stat `gravity_mult`. */
	float GravityScale() const { return Config.Body.GravityMultiplier * Stat(TEXT("gravity_mult"), 1.f); }
	int32 SpecialCount(const FString& Name) const;

	/** Avance d'un tick (1/60 s) ; World est appelé pendant le tick (requêtes, coups, déplacements imposés). */
	void Tick(const FBSDemain9Input& In, IBSHeroWorld& World);

	const TArray<FBSDemain9EventData>& GetEvents() const { return Events; }
	const TArray<FBSDemain9HitRecord>& GetHits() const { return Hits; }
	const FBSDemain9Move& GetMove() const { return Move; }
	const FBSDemain9Feedback& GetFeedback() const { return Feedback; }

	/**
	 * Coup d'un ennemi (`hero_hurt.gd > on_damage`) : le corps décide (invulnérabilité, armure, super-armure, recul) ;
	 * le kit ajoute la jauge (gain par tranche de 5 dégâts), coupe l'attaque, la charge et le Piqué s'il est étourdi.
	 * Hors d'un tick, GetEvents() rend ensuite les seuls événements de ce coup (coupures, ancre effacée à la mort) ;
	 * pendant un tick (IsTicking), ils s'ajoutent à ceux du tick.
	 */
	FBSHeroHurtResult ReceiveHit(const FBSHeroIncomingHit& Hit);

	/**
	 * Réapparition : PV pleins, tout remis à zéro (la jauge est gardée, comme Godot). GetEvents() rend ensuite ce qu'il
	 * faut arrêter à l'écran (dash, charge, Piqué, échos, ancre, marques, ultime).
	 */
	void Reset();
	/** Réapparition en partie (`hero_life.gd > respawn`) : Reset, puis HealthRatio des PV et l'invulnérabilité donnée. */
	void Respawn(float InvulnerabilitySeconds, float HealthRatio);
	/** Vrai pendant Tick : un coup reçu à ce moment laisse ses événements dans ceux du tick. */
	bool IsTicking() const { return bTicking; }

	/**
	 * Un coup de ce héros a interrompu une préparation ennemie par son recul (F7, `Combat.events().interrupted`) :
	 * gain « interrupt » de la jauge. Le Contre-temps (retour à l'ancre) le compte lui-même.
	 */
	void NotifyInterrupted();
	/** Coup d'un effet d'objet déjà porté : jauge d'ultime et « Temps volé », comme les autres coups du héros. */
	void CreditItemHit(const FBSKitHit& Hit, const FBSKitHitResult& Result, uint64 Target, IBSHeroWorld& World);

	// --- Lecture (HUD, animation, tests) ---
	const FBSHeroBody& GetBody() const { return Body; }
	/** Coup en cours : ses phases (ticks) calent l'animation. */
	const FBSAttackRunner& GetRunner() const { return Runner; }
	FBSHeroBody& GetBody() { return Body; }
	/** Recharge complète de la compétence, objets compris (s). */
	float SkillCooldownTotal() const;
	const FBSUltimateGauge& GetGauge() const { return Gauge; }
	FBSUltimateGauge& GetGauge() { return Gauge; }
	bool IsAttacking() const { return bAttacking; }
	/** Un coup du combo peut partir à ce tick sans nouveau clic : la visée aimantée doit être à jour. */
	bool WantsSwingAim() const { return bAttacking || bAttackBuffered || bCharging || Body.Reflex.IsHeld(EBSHeroAction::Attack); }
	bool IsDashing() const { return Body.IsDashing(); }
	bool IsLunging() const { return StrikeTicksLeft > 0; }
	bool IsCharging() const { return bCharging; }
	bool IsDiving() const { return bDiving; }
	bool IsUltimateWindup() const { return UltWindupTicks >= 0; }
	/** Perd la charge de l'Élan au prochain tick, sans ruée ; il faut rappuyer pour recharger. */
	void AbandonCharge() { bAbandonAsked = true; }
	/** Fin de partie : au prochain tick, tout coup, charge, écho ou ultime s'arrête sans porter. */
	void StandDown() { bStandDownAsked = true; }
	bool IsUltimateTravelling() const { return bUltReturn; }
	/** Ultime en cours (préparation ou voyage) : ni compétence, ni dash, ni déplacement (`_demain_casting`). */
	bool IsCasting() const { return UltWindupTicks >= 0 || bUltReturn; }
	/** Ce que les règles d'un duel (PvP) ont besoin de savoir ; From et HeroPosition en mètres. */
	void DescribeDuel(const FVector& From, const FVector& HeroPosition, FBSHeroDuelState& Out) const;
	/**
	 * Invulnérable (`player.gd > is_invulnerable`) : dash, percée (la ruée de l'Élan reste vulnérable), juste après un
	 * coup reçu, préparation de l'ultime, mort.
	 */
	bool IsInvulnerable() const;
	bool IsDead() const { return Body.IsDead(); }
	/** Ticks d'invulnérabilité à montrer (clignotement) : coup reçu, réapparition ou fin d'ultime (`_hurt_ticks`). */
	int32 VisibleIframesLeft() const { return FMath::Max(Body.HurtIframesLeft(), PostUltIframes); }
	int32 ComboStep() const { return ComboStepIndex; }
	bool IsFinisher() const;
	bool IsPauseVariant() const { return bPauseVariant; }
	/** Prochain coup du combo si le joueur clique maintenant (curseur du HUD). */
	int32 NextStepPreview() const;
	/** Part de charge (0..1), −1 sous le seuil ou hors charge. */
	float ChargeRatio() const;
	/** Ancre posée : point (m) et ratio 0..1 du temps qui reste ; faux sans ancre. */
	bool AnchorPoint(FVector& Out) const;
	float AnchorRatio() const;
	/** L'écho est mûr : c'est le bon moment du rappel. */
	bool IsEchoRipe() const;
	bool IsAnchorHeld() const { return bAnchorHeld; }
	/** Vrai si la cible porte une marque de l'Aller-retour. */
	bool IsMarked(uint64 Id) const;
	int32 DiveBounces() const { return DiveBounceCount; }
	float HealReserve() const { return HealReserveValue; }
	float HealCapacityNow() const;
	int32 PendingEchoes() const { return Echoes.Num(); }
	int32 PendingUltEchoes() const { return UltEchoes.Num(); }
	FVector AttackDir() const { return AttackDirection; }
	FVector Facing() const { return FacingDir; }
	FVector Position() const { return Pos; }
	/** Recharge de la compétence (0..1) et ratio du dash, pour le HUD. */
	float SkillCooldownRatio() const { return Body.SkillCooldownRatio(); }
	float DashCooldownRatio() const { return Body.GetDash().CooldownRatio(); }
	/** La compétence peut-elle repartir (rappel de l'ancre possible même en recharge) ? */
	bool HasRecast() const { return ReturnLeft > 0.0; }
	/** Secondes qui restent pour rappeler l'ancre (HUD). */
	float RecastSeconds() const { return static_cast<float>(FMath::Max(ReturnLeft, 0.0)); }
	double Clock() const { return ClockS; }

	/** `hero_moves.gd > charge_ratio` : 0 au seuil, 1 à `full`, −1 sous le seuil. */
	static float ChargeRatioFor(int32 Ticks, int32 MinTicks, int32 FullTicks);
	/** `hero_moves.gd > dive_damage`. */
	static float DiveDamageFor(float Base, float PerBounce, int32 Bounces);
	/** `player.gd > _cooldown_ticks` : premier tick où le compte en secondes atteignait 0. */
	static int32 CooldownTicks(double Seconds);

private:
	enum class ESpecial : uint8 { None, Dash, Charge };

	/** Écho retardé de `hero_moves.gd` (Talon à retardement, écho de l'Élan, Élan inversé, Paradoxe). */
	struct FEcho
	{
		int32 Id = 0;
		int32 Ticks = 0;
		bool bSweep = false;
		FVector From = FVector(0, 0, 0);
		FVector To = FVector(0, 0, 0);
		FVector Dir = FVector(1, 0, 0);
		float Reach = 0.f;
		float HalfAngle = 0.f;
		float Radius = 0.f;
		float Damage = 0.f;
		float FullDamage = 0.f;
		float Knockback = 0.f;
		FString Tag;
		bool bMark = false;
	};

	struct FMark
	{
		uint64 Id = 0;
		double Until = 0.0;
	};

	// --- Outils ---
	void TickState(const FBSDemain9Input& In, IBSHeroWorld& World);
	/** Coupe et signale tout ce qui est en cours (mort, réapparition). */
	void StopEverything();
	FBSDemain9EventData& Emit(EBSDemain9Event Type);
	void EmitCue(EBSDemain9Cue Cue);
	float Stat(const TCHAR* Name, float Default) const { return Stats.GetOr(Name, Default); }
	FVector AimForward(const FBSDemain9Input& In) const;
	/** Applique un coup et ses suites communes (jauge, Temps volé, esquive lue) ; renvoie le résultat. */
	FBSKitHitResult Land(IBSHeroWorld& World, uint64 Id, FBSKitHit Hit);

	// --- Combo (hero_attack.gd) ---
	EBSPressAnswer AttackAnswer(const FBSDemain9Input& In) const;
	void RunActions(const FBSDemain9Input& In, IBSHeroWorld& World, bool bDashPressed, bool bJumpPressed);
	/** Début protégé de la percée (`dash_attack.invulnerable_ticks`) ; toute la ruée si elle suit une esquive lue. */
	bool IsDashStrikeGuarded() const;
	void RequestAttack(const FBSDemain9Input& In, IBSHeroWorld& World);
	void StartSwing(const FBSDemain9Input& In);
	void ResetState();
	void ProcessSwing(const FBSDemain9Input& In, IBSHeroWorld& World);
	void DealHits(int32 K, int32 N, IBSHeroWorld& World);
	void CancelAttack();
	void ClearComboFlags() { bComboHitLive = false; bPauseReady = false; }
	bool PauseFinisherReady() const;

	// --- Dash, percée, ruées (hero_rush.gd) ---
	bool RunnerLocked() const;
	bool DashReady(bool bGrounded) const;
	void StartDash(const FBSDemain9Input& In);
	void EndDash();
	void StartDashAttack(const FBSDemain9Input& In);
	void StartLunge(const FVector& Dir, ESpecial Kind, float Damage, float Knockback, int32 StrikeTicks, float StrikeSpeed,
		float HitRadius, int32 RecoverTicks, const FString& Tag);
	void ProcessStrike(const FBSDemain9Input& In, IBSHeroWorld& World);
	void ProcessStrikeRecover(const FBSDemain9Input& In);
	void RefundDashCooldown(float Fraction);

	// --- Combos avancés (hero_moves.gd) ---
	void TickInput(const FBSDemain9Input& In);
	bool CanStartCharge(bool bGrounded) const;
	bool CanKeepCharging() const;
	void StartCharge();
	void CancelCharge();
	void ReleaseCharge(const FBSDemain9Input& In);
	void CancelMoves(bool bClearEchoes);
	void ScheduleHeelEcho(const FVector& Origin, const FVector& Dir, float Reach, float HalfAngle, float Damage, float Knockback);
	void OnStrikeEnd(ESpecial Kind, const FVector& From, const FVector& To, float Damage, float Knockback);
	void TriggerParadox(const FVector& From, const FVector& To, float Ratio, IBSHeroWorld& World);
	void TickEchoes(IBSHeroWorld& World);
	void FireEcho(const FEcho& Echo, IBSHeroWorld& World);
	bool CanDive(bool bGrounded) const;
	void StartDive(const FBSDemain9Input& In);
	void TickDive(IBSHeroWorld& World);
	void Bounce();
	void DiveLand();
	void OnFloor();

	// --- Kit (roster_kit.gd) ---
	void KitTick(IBSHeroWorld& World);
	void UseSkill(const FBSDemain9Input& In, IBSHeroWorld& World);
	void KitUseSkill(const FVector& Direction, IBSHeroWorld& World);
	void ReturnToAnchor(IBSHeroWorld& World);
	/** Le retour coupe de Start à Finish : dégâts, marques récoltées, remboursements. */
	void CutReturn(const FVector& Start, const FVector& Finish, float Share, IBSHeroWorld& World);
	/** Bout de l'aller : d'où part l'écho laissé seul (FBSDemain9Config::EchoReturns). */
	FVector OutboundEnd = FVector(0, 0, 0);
	void StepBy(const FVector& Offset, IBSHeroWorld& World);
	void MarkOutbound(const FVector& Start, const FVector& Finish, IBSHeroWorld& World);
	void Mark(uint64 Id, float Duration, IBSHeroWorld& World);
	void ClearAnchor();
	/** Retire la marque I et le signale. */
	void ClearMark(int32 I, bool bConsumed);
	/** Chaque marque récoltée par le retour éclate sur ses voisins (FBSDemain9Config::MarkBurstRatio). */
	void BurstMarks(const TArray<uint64>& Harvested, IBSHeroWorld& World);
	FBSKitHitResult KitHit(IBSHeroWorld& World, uint64 Id, float Damage, const FVector& Origin, const FString& Tag);
	/** Ressenti d'un appui ou d'un écho de l'ultime : petite secousse sans gel, ou palier « ultimate » pour le coup final. */
	void UltimateFeel(bool bFinal, const TArray<uint64>& Touched);
	TArray<uint64> KitArea(IBSHeroWorld& World, const FVector& Center, float Radius, float Damage, const FString& Tag);
	void OnMeleeHit(uint64 Id, bool bFinisher, IBSHeroWorld& World);
	void OnDashHit(uint64 Id, IBSHeroWorld& World);
	void RunnerHeal(const FBSKitHit& Hit, const FBSKitHitResult& Result, uint64 Target, IBSHeroWorld& World);
	void RefundSkillCooldown(float Fraction);

	// --- Ultime (hero_ultimate.gd, roster_kit.gd > ultimate) ---
	void UseUltimate(const FBSDemain9Input& In);
	void ReleaseUltimate(const FBSDemain9Input& In, IBSHeroWorld& World);
	TArray<uint64> UltimateTargets(IBSHeroWorld& World, float Reach) const;
	void TickUltimateTravel(IBSHeroWorld& World);
	void ReleaseZeroPoint(const FVector& At, IBSHeroWorld& World);

	// --- Déplacement ---
	bool CanJump(bool bGrounded) const;
	void ProcessMovement(const FBSDemain9Input& In, bool bJumpPressed);
	void DoJump();
	void ProcessDash();
	void SetMark(uint64 Id, double Until, IBSHeroWorld& World);
	float AnchorDuration() const;
	void UpdateFacing(const FBSDemain9Input& In);

	FBSDemain9Config Config;
	FBSHeroBody Body;
	FBSUltimateGauge Gauge;
	FBSAttackRunner Runner;
	TArray<FString> Specials;
	bool bTicking = false;

	TArray<FBSDemain9EventData> Events;
	TArray<FBSDemain9HitRecord> Hits;
	FBSDemain9Move Move;
	FBSDemain9Feedback Feedback;

	FVector Pos = FVector(0, 0, 0);
	float AimPitch = 0.f;
	FVector AttackDirection = FVector(1, 0, 0);
	FVector FacingDir = FVector(1, 0, 0);

	// Combo
	int32 ComboStepIndex = 0;
	bool bAttacking = false;
	bool bAttackBuffered = false;
	bool bComboHitLive = false;
	bool bPauseReady = false;
	bool bPauseVariant = false;
	bool bSwingCutDone = false;
	TArray<uint64> SwingHits;
	TArray<uint64> SwingOrbs;

	// Ruées
	ESpecial Special = ESpecial::None;
	int32 TicksSinceDash = 999;
	int32 StrikeTicksLeft = 0;
	int32 StrikeRecover = 0;
	bool bStrikeConnected = false;
	FVector StrikeFrom = FVector(0, 0, 0);
	float StrikeDamage = 0.f;
	float StrikeKnockback = 0.f;
	float StrikeSpeed = 0.f;
	float StrikeRadius = 0.f;
	int32 StrikeRecoverTicks = 0;
	FString StrikeTag;
	/** Récupération d'un Piqué raté (`_plunge_recover` côté Godot). */
	int32 PlungeRecover = 0;

	// Charge, Piqué, échos
	int32 IdleTicks = 999;
	int32 HoldTicks = 0;
	/** Coup coupé par la charge, à reprendre si elle est relâchée trop tôt (−1 = aucun). */
	int32 ChargeLinkStep = -1;
	bool bHoldEligible = false;
	bool bCharging = false;
	int32 ChargeTicks = 0;
	bool bChargeReadyShown = false;
	bool bChargeFullShown = false;
	bool bEchoOnStrikeEnd = false;
	TArray<FEcho> Echoes;
	int32 NextEchoId = 1;
	bool bDiving = false;
	int32 DiveTicks = 0;
	int32 DiveBounceCount = 0;
	FVector DiveDir = FVector(1, 0, 0);
	TArray<uint64> DiveHits;
	bool bAnchoredChain = false;

	// Kit (secondes, comme Godot : le jeu compte en secondes à pas fixe)
	double ClockS = 0.0;
	TArray<FMark> Marks;
	double ReturnLeft = 0.0;
	FVector Anchor = FVector(0, 0, 0);
	bool bAnchorHeld = false;
	double HeelReadyAt = 0.0;
	double ReserveReadyAt = 0.0;
	float HealReserveValue = 0.f;

	// Ultime
	int32 UltWindupTicks = -1;
	bool bAbandonAsked = false;
	bool bStandDownAsked = false;
	/** Invulnérabilité après le départ de l'ultime (`hurt_ticks` = invulnerability − windup), tenue par le kit. */
	int32 PostUltIframes = 0;
	bool bUltReturn = false;
	FVector UltOrigin = FVector(0, 0, 0);
	TArray<uint64> UltTargets;
	TArray<FVector> UltEchoes;
	/** Le coup final de l'ultime a eu son ressenti (dernier appui porté) ; sinon le dernier écho le prend. */
	bool bUltFinalFelt = false;
	double UltStepIn = 0.0;
	double UltEchoLeft = 0.0;
	float UltEchoDamage = 0.f;
	int32 ZeroPointEchoes = 0;
	float ZeroPointPool = 0.f;
};
