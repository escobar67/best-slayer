#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyBrains.h"

/**
 * Décision du Fissureur, du Soigneur et du Volant en logique pure (fissureur.gd, soigneur.gd, volant.gd ; GDD IA ennemie,
 * § Les types). Mêmes conventions que BSEnemyBrains.h : cm, secondes, X/Y au sol, un Step = 1/60 s.
 */

// ---------------------------------------------------------------- Fissureur

/** enemies.json > types > fissureur (m → cm). */
struct BESTSLAYER_API FBSFissureurTuning
{
	float MinDistance = 450.f;
	float MaxDistance = 800.f;
	float TriggerRange = 900.f;
	float AttackCooldown = 3.2f;
	float FirstAttackMin = 1.f;
	float FirstAttackMax = 2.f;
	/** Préparation : il s'enfonce. */
	float Burrow = 0.8f;
	float DigDepth = 160.f;
	/** Temps pour ressortir entier du sol (présentation). */
	float EmergeRise = 0.45f;
	float TunnelSpeed = 550.f;
	float TunnelStopDistance = 80.f;
	/** Fissures par plongée, une toutes les ZoneInterval s, ZoneLead cm devant lui. */
	int32 ZoneCount = 3;
	float ZoneInterval = 0.85f;
	float ZoneLead = 120.f;
	float ZoneTelegraph = 0.75f;
	float ZoneLength = 400.f;
	float ZoneWidth = 160.f;
	/** Le front court d'un bout à l'autre en FissureRush s. */
	float FissureRush = 0.2f;
	float Knockback = 6.f;
	float BurnTime = 1.4f;
	float BurnDps = 6.f;
	float BurnTick = 0.5f;

	/** Durée sous terre : la dernière fissure a fini son annonce et sa course. */
	float UndergroundTime() const { return static_cast<float>(FMath::Max(ZoneCount - 1, 0)) * ZoneInterval + ZoneTelegraph + FissureRush; }

	template <typename FGetter>
	static FBSFissureurTuning FromData(FGetter&& Get)
	{
		FBSFissureurTuning T;
		T.MinDistance = Get(TEXT("min_distance"), 4.5f) * 100.f;
		T.MaxDistance = Get(TEXT("max_distance"), 8.f) * 100.f;
		T.TriggerRange = Get(TEXT("trigger_range"), 9.f) * 100.f;
		T.AttackCooldown = Get(TEXT("attack_cooldown"), 3.2f);
		T.FirstAttackMin = Get(TEXT("first_attack_delay_0"), 1.f);
		T.FirstAttackMax = Get(TEXT("first_attack_delay_1"), 2.f);
		T.Burrow = Get(TEXT("burrow"), 0.8f);
		T.DigDepth = Get(TEXT("dig_depth"), 1.6f) * 100.f;
		T.EmergeRise = FMath::Max(Get(TEXT("emerge_rise"), 0.45f), 0.05f);
		T.TunnelSpeed = Get(TEXT("tunnel_speed"), 5.5f) * 100.f;
		T.TunnelStopDistance = Get(TEXT("tunnel_stop_distance"), 0.8f) * 100.f;
		T.ZoneCount = FMath::RoundToInt(Get(TEXT("zone_count"), 3.f));
		T.ZoneInterval = FMath::Max(Get(TEXT("zone_interval"), 0.85f), 0.1f);
		T.ZoneLead = Get(TEXT("zone_lead"), 1.2f) * 100.f;
		T.ZoneTelegraph = Get(TEXT("zone_telegraph"), 0.75f);
		T.ZoneLength = Get(TEXT("zone_length"), 4.f) * 100.f;
		T.ZoneWidth = Get(TEXT("zone_width"), 1.6f) * 100.f;
		T.FissureRush = FMath::Max(Get(TEXT("fissure_rush"), 0.2f), 0.05f);
		T.Knockback = Get(TEXT("knockback"), 6.f);
		T.BurnTime = Get(TEXT("burn_time"), 1.4f);
		T.BurnDps = Get(TEXT("burn_dps"), 6.f);
		T.BurnTick = FMath::Max(Get(TEXT("burn_tick"), 0.5f), 0.1f);
		return T;
	}
};

/**
 * Fissureur : garde ses distances, s'enfonce (préparation interruptible), file sous terre vers le héros en ouvrant des
 * fissures devant lui, puis ressort vulnérable. L'acteur ouvre les fissures (action OpenFissure, axe ActionDir).
 */
class BESTSLAYER_API FBSFissureurBrain : public FBSEnemyBrain
{
public:
	FBSFissureurTuning T;

	void Begin(IBSEnemyDice& Dice);
	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) override;

	float GetCooldown() const { return Cooldown; }
	int32 GetOpened() const { return Opened; }

private:
	float Cooldown = 1.5f;
	float StrafeSign = 1.f;
	float Windup = 0.8f;
	int32 Opened = 0;
};

/** Une fissure : couloir annoncé, front qui court (frappe chaque héros une fois), brûlure douce, puis elle se referme. */
struct BESTSLAYER_API FBSFissure
{
	/** Bout d'où part le front (cm, au sol) et axe unitaire. */
	FVector Origin = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	float LengthCm = 400.f;
	float HalfWidthCm = 80.f;
	float Telegraph = 0.75f;
	float Rush = 0.2f;
	float BurnTime = 1.4f;
	float BurnTick = 0.5f;
	float Age = 0.f;

	/** Ce qui se passe ce pas. */
	struct FEvents
	{
		/** Le front commence ce pas (son, secousse, éruption). */
		bool bOpened = false;
		/** Longueur ouverte pendant la course (cm) ; 0 : le front ne frappe pas. */
		float StrikeReach = 0.f;
		bool bBurn = false;
		bool bDone = false;
	};

	/** Centrée ZoneLead cm devant At. */
	static FBSFissure Make(const FBSFissureurTuning& T, const FVector& At, const FVector& Dir);
	FEvents Step(float Dt);
	/** Vrai si P (pieds) est dans les ReachCm premiers cm de la fissure. */
	bool Contains(const FVector& P, float ReachCm) const;
	/** Longueur ouverte Seconds après le début du front. */
	static float Reach(float Seconds, float RushS, float InLengthCm);

private:
	float BurnNext = 0.f;
	bool bOpen = false;
};

/** Dalles que soulèvent les fissures d'un Fissureur, tant qu'il est là. */
namespace BSFissureRules
{
	enum class ESlabs : uint8 { Keep, Wipe, Draw };
	/** Une image : redessiner les dalles, les retirer (plus aucune fissure, mais elles se voient encore) ou n'y pas toucher. */
	inline ESlabs Slabs(int32 OpenFissures, int32 ShownVertices)
	{
		return OpenFissures > 0 ? ESlabs::Draw : ShownVertices > 0 ? ESlabs::Wipe : ESlabs::Keep;
	}

	/** Mort ou chassé par un boss : ses fissures s'éteignent avec lui, annoncées comme en feu. OnEnd(Fissure) pour chacune. */
	template <typename TOpen, typename TEnd>
	void Quit(TArray<TOpen>& Open, TEnd&& OnEnd)
	{
		for (const TOpen& Each : Open) { OnEnd(Each); }
		Open.Reset();
	}
}

/** Enfoncement du corps du Fissureur (présentation) : 0 posé au sol, 1 sous terre. */
struct BESTSLAYER_API FBSFissureurBody
{
	/** Tué à mi-enfouissement, il remonte d'un coup : la chute et la dépouille se voient toujours en entier. */
	static constexpr float CorpseRise = 0.1f;

	float Depth = 0.f;

	/** À l'entrée d'une phase. */
	void Enter() { RiseFrom = Depth; }
	void Step(EBSEnemyPhase Phase, float PhaseTime, float WindupS, float RiseS);
	/** Mort : à appeler à chaque image, Dt nul pendant l'arrêt sur image. */
	void StepCorpse(float Dt) { Depth = FMath::Max(Depth - Dt / CorpseRise, 0.f); }

private:
	float RiseFrom = 0.f;
};

// ---------------------------------------------------------------- Soigneur

/** enemies.json > types > soigneur (m → cm). */
struct BESTSLAYER_API FBSSoigneurTuning
{
	float HealInterval = 4.f;
	float FirstHealMin = 1.5f;
	float FirstHealMax = 2.5f;
	float Windup = 0.9f;
	float Active = 0.3f;
	float HealRadius = 700.f;
	float HealFraction = 0.15f;
	float EliteTargetMult = 0.5f;
	float CapFraction = 0.6f;
	float MinMissing = 0.05f;
	int32 MaxTargets = 3;
	float FleeDistance = 550.f;
	float FleeSpeedMult = 1.15f;
	float RetreatOffset = 300.f;
	float AllyRadius = 1200.f;
	float KeepDistance = 1000.f;
	float ArriveDistance = 80.f;
	float LeashRadius = 1600.f;

	template <typename FGetter>
	static FBSSoigneurTuning FromData(FGetter&& Get)
	{
		FBSSoigneurTuning T;
		T.HealInterval = FMath::Max(Get(TEXT("heal_interval"), 4.f), 0.5f);
		T.FirstHealMin = Get(TEXT("first_heal_delay_0"), 1.5f);
		T.FirstHealMax = Get(TEXT("first_heal_delay_1"), 2.5f);
		T.Windup = Get(TEXT("windup"), 0.9f);
		T.Active = FMath::Max(Get(TEXT("active"), 0.3f), 1.f / 60.f);
		T.HealRadius = Get(TEXT("heal_radius"), 7.f) * 100.f;
		T.HealFraction = Get(TEXT("heal_fraction"), 0.15f);
		T.EliteTargetMult = Get(TEXT("elite_target_mult"), 0.5f);
		T.CapFraction = Get(TEXT("heal_cap_fraction"), 0.6f);
		T.MinMissing = Get(TEXT("min_missing_fraction"), 0.05f);
		T.MaxTargets = FMath::RoundToInt(Get(TEXT("max_targets"), 3.f));
		T.FleeDistance = Get(TEXT("flee_distance"), 5.5f) * 100.f;
		T.FleeSpeedMult = Get(TEXT("flee_speed_mult"), 1.15f);
		T.RetreatOffset = Get(TEXT("retreat_offset"), 3.f) * 100.f;
		T.AllyRadius = Get(TEXT("ally_radius"), 12.f) * 100.f;
		T.KeepDistance = Get(TEXT("keep_distance"), 10.f) * 100.f;
		T.ArriveDistance = Get(TEXT("arrive_distance"), 0.8f) * 100.f;
		T.LeashRadius = Get(TEXT("leash_radius"), 16.f) * 100.f;
		return T;
	}
};

/** Un allié vu par le Soigneur. */
struct BESTSLAYER_API FBSPatient
{
	FVector Pos = FVector::ZeroVector;
	float Health = 0.f;
	float MaxHealth = 0.f;
	/** Déjà rendu par des Soigneurs. */
	float Healed = 0.f;
	bool bElite = false;
	/** Mort, boss, le Soigneur lui-même, ou hors d'atteinte. */
	bool bExcluded = false;
	/** Rang dans la liste de l'acteur. */
	int32 Index = 0;
};

namespace BSHealRules
{
	/** PV rendus à une cible : part des PV max (réduite pour une Élite), bornée au manque et au plafond cumulé. */
	BESTSLAYER_API float Amount(const FBSPatient& P, const FBSSoigneurTuning& T);
	BESTSLAYER_API bool IsValid(const FVector& From, const FBSPatient& P, const FBSSoigneurTuning& T);
	/** Au plus MaxTargets cibles : la plus blessée d'abord (en part), puis la plus proche, puis X, puis Y. */
	BESTSLAYER_API TArray<FBSPatient> Select(const FVector& From, const TArray<FBSPatient>& All, const FBSSoigneurTuning& T);
	/** Fuite sous FleeDistance ; sinon derrière ses alliés, ou à KeepDistance du héros ; toujours dans la laisse. */
	BESTSLAYER_API FVector MoveVelocity(const FVector& At, const FVector& Hero, const FVector& Allies, bool bHasAllies, const FVector& Center,
		float Speed, const FBSSoigneurTuning& T);
	/** Au-delà de Radius du centre, la vitesse sortante devient une glissade le long du bord. */
	BESTSLAYER_API FVector Leash(const FVector& At, const FVector& V, const FVector& Center, float Radius);
}

/** Soigneur : reste derrière la horde, fuit le héros, et rend des PV aux plus blessés (préparation interruptible). */
class BESTSLAYER_API FBSSoigneurBrain : public FBSEnemyBrain
{
public:
	FBSSoigneurTuning T;

	void Begin(IBSEnemyDice& Dice);
	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) override;

	/** La recharge sera finie au prochain pas de Dt s : l'acteur doit chercher les blessés. */
	bool WantsPatients(float Dt) const { return Cooldown - Dt <= 0.f; }
	float GetCooldown() const { return Cooldown; }

private:
	float Cooldown = 2.f;
	float Windup = 0.9f;
	bool bHasAllies = false;
	FVector Allies = FVector::ZeroVector;
};

// ---------------------------------------------------------------- Volant

/** Étape visible du Volant, déduite de sa phase. */
enum class EBSVolantStage : uint8 { Orbit, Prep, Dive, Ground, Climb };

/**
 * Corps du Volant au sol et à la remontée, que l'animateur commun ne connaît pas : écrasé au contact, étalé tant que dure la
 * fenêtre de punition, même frappé, puis battant des ailes. Le reste du temps, l'animateur choisit (bHold faux).
 */
struct BESTSLAYER_API FBSVolantBody
{
	/** Les clips sont tenus ici et non par l'animateur. */
	bool bHold = false;
	/**
	 * Clip à lancer maintenant, vide si rien ne change. bLow : les pieds touchent le sol ; bStruck : un coup vient de porter ;
	 * bFinished : le dernier clip lancé est fini.
	 */
	FString Step(EBSVolantStage Stage, bool bLow, bool bStruck, bool bFinished);

private:
	FString Clip;
	FString Play(const TCHAR* Name);
};

/** enemies.json > types > volant (m → cm). */
struct BESTSLAYER_API FBSVolantTuning
{
	float FlyHeight = 140.f;
	float WindupRise = 50.f;
	/** 1/s, puis bornes en cm/s. */
	float ClimbGain = 4.f;
	float MaxClimbSpeed = 500.f;
	float MaxFallSpeed = 900.f;
	float AttackCooldown = 3.6f;
	float FirstAttackMin = 2.f;
	float FirstAttackMax = 3.f;
	float DiveMinDistance = 300.f;
	float DiveTriggerRange = 1000.f;
	float Windup = 0.85f;
	/** La visée se fige AimLock s avant le piqué. */
	float AimLock = 0.25f;
	float DiveSpeed = 1700.f;
	float DiveMaxDistance = 1000.f;
	float DiveMinTime = 0.2f;
	float HitRadius = 75.f;
	float Knockback = 7.f;
	float GroundTime = 1.3f;
	float ClimbTime = 0.6f;
	float GroundedDamageMult = 1.25f;
	float CenterOffset = 45.f;
	float OrbitRadius = 650.f;
	float OrbitLeadDeg = 25.f;
	float OrbitArrive = 30.f;
	float LeashRadius = 2100.f;
	/** m, comme enemies.json > ai > separation_distance. */
	float SeparationDistance = 2.2f;

	template <typename FGetter>
	static FBSVolantTuning FromData(FGetter&& Get)
	{
		FBSVolantTuning T;
		T.FlyHeight = Get(TEXT("fly_height"), 1.4f) * 100.f;
		T.WindupRise = Get(TEXT("windup_rise"), 0.5f) * 100.f;
		T.ClimbGain = Get(TEXT("climb_gain"), 4.f);
		T.MaxClimbSpeed = Get(TEXT("max_climb_speed"), 5.f) * 100.f;
		T.MaxFallSpeed = Get(TEXT("max_fall_speed"), 9.f) * 100.f;
		T.AttackCooldown = Get(TEXT("attack_cooldown"), 3.6f);
		T.FirstAttackMin = Get(TEXT("first_attack_delay_0"), 2.f);
		T.FirstAttackMax = Get(TEXT("first_attack_delay_1"), 3.f);
		T.DiveMinDistance = Get(TEXT("dive_min_distance"), 3.f) * 100.f;
		T.DiveTriggerRange = Get(TEXT("dive_trigger_range"), 10.f) * 100.f;
		T.Windup = Get(TEXT("windup"), 0.85f);
		T.AimLock = Get(TEXT("aim_lock"), 0.25f);
		T.DiveSpeed = FMath::Max(Get(TEXT("dive_speed"), 17.f), 1.f) * 100.f;
		T.DiveMaxDistance = Get(TEXT("dive_max_distance"), 10.f) * 100.f;
		T.DiveMinTime = Get(TEXT("dive_min_time"), 0.2f);
		T.HitRadius = Get(TEXT("hit_radius"), 0.75f) * 100.f;
		T.Knockback = Get(TEXT("knockback"), 7.f);
		T.GroundTime = Get(TEXT("ground_time"), 1.3f);
		T.ClimbTime = FMath::Max(Get(TEXT("climb_time"), 0.6f), 0.05f);
		T.GroundedDamageMult = Get(TEXT("grounded_damage_mult"), 1.25f);
		T.CenterOffset = Get(TEXT("center_offset"), 0.45f) * 100.f;
		T.OrbitRadius = Get(TEXT("orbit_radius"), 6.5f) * 100.f;
		T.OrbitLeadDeg = Get(TEXT("orbit_lead_deg"), 25.f);
		T.OrbitArrive = Get(TEXT("orbit_arrive"), 0.3f) * 100.f;
		T.LeashRadius = Get(TEXT("leash_radius"), 21.f) * 100.f;
		T.SeparationDistance = Get(TEXT("separation_distance"), 2.2f);
		return T;
	}
};

namespace BSVolantRules
{
	BESTSLAYER_API EBSVolantStage StageOf(EBSEnemyPhase Phase, float PhaseTime, float GroundTime);
	/** Hauteur voulue au-dessus du sol (cm). Le piqué suit sa propre ligne. */
	BESTSLAYER_API float TargetAltitude(EBSVolantStage Stage, const FBSVolantTuning& T);
	BESTSLAYER_API float VerticalSpeed(float Z, float TargetZ, const FBSVolantTuning& T);
	/** Point visé sur le cercle autour du héros, OrbitLeadDeg plus loin, ramené dans la laisse. */
	BESTSLAYER_API FVector OrbitPoint(const FVector& At, const FVector& Hero, float Sign, const FVector& Center, const FBSVolantTuning& T);
	BESTSLAYER_API FVector OrbitVelocity(const FVector& At, const FVector& Hero, float Sign, float Speed, const FVector& Center, const FBSVolantTuning& T);
	BESTSLAYER_API FVector DiveEnd(const FVector& From, const FVector& Aim, float MaxDistance);
	BESTSLAYER_API float DiveDuration(const FVector& From, const FVector& To, float Speed, float MinTime);
	BESTSLAYER_API bool CanDive(float Cooldown, float Distance, float MinDistance, float MaxDistance);
}

/** Volant : tourne autour du héros, se cabre en l'air (interruptible), pique en ligne droite, reste au sol, puis remonte. */
class BESTSLAYER_API FBSVolantBrain : public FBSEnemyBrain
{
public:
	FBSVolantTuning T;

	void Begin(IBSEnemyDice& Dice);
	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) override;

	EBSVolantStage Stage(EBSEnemyPhase Phase, float PhaseTime) const { return BSVolantRules::StageOf(Phase, PhaseTime, T.GroundTime); }
	/** Vitesse verticale voulue (cm/s) aux pieds Z, sol à GroundZ. */
	float VerticalSpeed(EBSEnemyPhase Phase, float PhaseTime, float Z, float GroundZ) const;

	const FVector& GetAimPoint() const { return AimPoint; }
	const FVector& GetDiveFrom() const { return DiveFrom; }
	const FVector& GetDiveTo() const { return DiveTo; }
	float GetDiveTime() const { return DiveTime; }
	float GetCooldown() const { return Cooldown; }

private:
	float Cooldown = 2.5f;
	float OrbitSign = 1.f;
	float Windup = 0.85f;
	FVector AimPoint = FVector::ZeroVector;
	FVector DiveFrom = FVector::ZeroVector;
	FVector DiveTo = FVector::ZeroVector;
	FVector DiveVelocity = FVector::ZeroVector;
	float DiveTime = 0.3f;
};
