#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

/**
 * Logique pure des boss (GDD design/gdd/boss-scriptes.md), reprise du jeu Godot :
 * boss_rules.gd, boss_phases.gd, boss_attack_selector.gd, boss_stagger.gd. En ticks de 60 Hz (ADR-0006).
 */
namespace BSBossRules
{
	constexpr int32 TicksPerSecond = 60;

	/** Durée (s) → ticks entiers, jamais négatif. */
	BESTSLAYER_API int32 ToTicks(float Seconds);
	/** R3 : préparation en ticks, jamais sous le télégraphe minimal. */
	BESTSLAYER_API int32 TelegraphTicks(float WindupS, float MinTelegraphS);
	/** R5 : récupération plus courte à chaque phase (× mult^(phase − 1)). */
	BESTSLAYER_API int32 RecoverTicks(float RecoverS, int32 Phase, float PhaseRecoverMult);
	/** Dégâts d'une attaque : base × boss × créneau × rage. */
	BESTSLAYER_API float ScaledDamage(float Base, float BossMult, float SlotMult, float Rage);
	/** F4 (coop) : PV × (1 + part × héros en plus). */
	BESTSLAYER_API float CoopHealthMult(int32 Heroes, float PerExtraHero);
	/** Onde de choc à sauter : touche un héros au sol dans la bande [rayon ± demi-largeur]. */
	BESTSLAYER_API bool RingHits(float FlatDist, float Radius, float HalfWidth, float HeroHeight, float JumpHeight);
}

/**
 * Qui efface une zone au sol, sur toute liste de zones (Id, bOwnClock, bHeld, Progress) : la zone d'une suite de coups
 * a son horloge ; une zone tenue suit un corps qui blesse encore et ne part qu'avec lui (Drop).
 */
namespace BSBossZoneRules
{
	template <typename TZone>
	bool IsCommon(const TZone& Zone) { return !Zone.bOwnClock && !Zone.bHeld; }
	/** Fin d'une attaque ; vrai si une zone est partie. */
	template <typename TZone>
	bool Clear(TArray<TZone>& Zones) { return Zones.RemoveAll([](const TZone& Zone) { return IsCommon(Zone); }) > 0; }
	template <typename TZone>
	void Fill(TArray<TZone>& Zones, float Progress)
	{
		for (TZone& Zone : Zones) { if (IsCommon(Zone)) { Zone.Progress = FMath::Clamp(Progress, 0.f, 1.f); } }
	}
	/** Le corps annoncé est parti : sa zone reste, pleine, jusqu'à Drop. */
	template <typename TZone>
	void Hold(TArray<TZone>& Zones, int32 Id)
	{
		for (TZone& Zone : Zones) { if (Zone.Id == Id) { Zone.bHeld = true; Zone.Progress = 1.f; } }
	}
	template <typename TZone>
	bool Drop(TArray<TZone>& Zones, int32 Id) { return Zones.RemoveAll([Id](const TZone& Zone) { return Zone.Id == Id; }) > 0; }
}

/**
 * Phases par seuils de PV (R5). Pas de saut de phase : un coup s'arrête au prochain seuil.
 * Seuil atteint pendant l'Étourdi : changement différé (Pending) ; les dégâts passent alors jusqu'au seuil suivant,
 * ou s'arrêtent à 1 PV avant la dernière phase (le boss ne meurt pas sans avoir joué sa phase).
 */
struct BESTSLAYER_API FBSBossPhases
{
	TArray<float> Thresholds;
	int32 Phase = 1;
	bool bPending = false;
	static constexpr float MinPendingHP = 1.f;

	FBSBossPhases() = default;
	explicit FBSBossPhases(const TArray<float>& InThresholds) : Thresholds(InThresholds) {}

	int32 PhaseCount() const { return Thresholds.Num() + 1; }
	/** PV du prochain seuil, ou −1 en dernière phase. */
	float NextThresholdHP(float MaxHealth) const;
	/** Dégâts réellement retirés (plafonnés au prochain seuil). */
	float ClampDamage(float Health, float MaxHealth, float Damage) const;
	/** Vrai si les PV sont au prochain seuil ou dessous. */
	bool Reached(float Health, float MaxHealth) const;
	/** Passe à la phase suivante ; renvoie son numéro. */
	int32 Advance();
	/**
	 * Minuteur de phase du boss final (boss_phases.gd > time_due) : vrai quand FightTicks de combat actif atteint
	 * IntervalTicks × phase actuelle, hors dernière phase. Ex. TimeDue(4500, 1, 4500, 2) = vrai ; (4499, …) = faux.
	 */
	static bool TimeDue(int32 FightTicks, int32 CurrentPhase, int32 IntervalTicks, int32 PhaseCount)
	{
		return IntervalTicks > 0 && CurrentPhase < PhaseCount && FightTicks >= IntervalTicks * CurrentPhase;
	}
};

/**
 * Armure à paliers du boss final (boss_armor.gd ; bosses.json > <boss> > armor). Les dégâts reçus sont cumulés sur
 * WindowTicks glissants ; au-delà de ThresholdShare des PV max, un palier monte (jusqu'à MaxTier, −ReductionPerTier
 * de dégâts chacun) et la fenêtre repart de zéro. Après CalmTicks sans dégât, un palier retombe. Aucun hasard.
 */
struct BESTSLAYER_API FBSBossArmor
{
	bool bEnabled = false;
	int32 WindowTicks = 300;
	float ThresholdShare = 0.12f;
	int32 MaxTier = 3;
	float ReductionPerTier = 0.15f;
	int32 CalmTicks = 180;
	int32 Tier = 0;

	/** Avance d'un pas : purge la fenêtre, fait retomber un palier après le calme. */
	void Tick();
	/** Multiplicateur de dégâts du palier courant (1 = aucune armure). */
	float DamageMult() const { return bEnabled ? FMath::Max(1.f - ReductionPerTier * static_cast<float>(Tier), 0.f) : 1.f; }
	/** Enregistre des dégâts réellement infligés ; vrai si un palier vient de monter. */
	bool Record(float Damage, float MaxHealth);

private:
	struct FEntry { int32 Tick; float Damage; };
	TArray<FEntry> Window;
	int32 Now = 0;
	int32 LastHitTick = 0;
};

/**
 * Sélection pondérée des attaques (R4, F3). Prête si : phase dans [min, max], recharge écoulée, distance dans
 * [min_range, max_range], pas MaxRepeats fois de suite. Poids × RepeatWeightMult si c'était la dernière.
 * Ids triés : l'ordre des données ne change pas le tirage.
 */
class BESTSLAYER_API FBSBossAttackSelector
{
public:
	FBSBossAttackSelector() = default;
	FBSBossAttackSelector(const TMap<FName, FBSBossAttackData>& InAttacks, float InRepeatWeightMult, int32 InMaxRepeats);

	/** Avance les recharges d'un tick. */
	void Tick();
	/** Attaques prêtes (triées) pour cette phase et cette distance (m). */
	TArray<FName> ReadyAttacks(int32 Phase, float DistM) const;
	float WeightOf(FName Id) const;
	/** Tire une attaque prête et l'enregistre ; NAME_None si aucune n'est prête (pas de tirage consommé). */
	FName Choose(FRandomStream& Rng, int32 Phase, float DistM);
	/**
	 * Même tirage, parmi les attaques prêtes que CanUse accepte (boss_base.gd > _choose_attack filtre ready_attacks par
	 * _can_use : l'Aimant du Recycleur exige des cubes). Filtre toujours vrai = Choose ci-dessus, tirage identique.
	 */
	FName Choose(FRandomStream& Rng, int32 Phase, float DistM, TFunctionRef<bool(FName)> CanUse);
	/**
	 * Même tirage, poids multipliés par WeightMult (boss_base.gd > adaptive_mults : contre d'une habitude du joueur).
	 * Multiplicateur toujours 1 = Choose ci-dessus, tirage identique.
	 */
	FName Choose(FRandomStream& Rng, int32 Phase, float DistM, TFunctionRef<bool(FName)> CanUse, TFunctionRef<float(FName)> WeightMult);
	/** Enregistre une attaque lancée hors tirage (enchaînement scripté). */
	void Record(FName Id);

	const TArray<FName>& GetHistory() const { return History; }
	int32 GetCooldownTicks(FName Id) const { const int32* C = Cooldowns.Find(Id); return C ? *C : 0; }

private:
	bool WouldExceedRepeats(FName Id) const;

	TMap<FName, FBSBossAttackData> Attacks;
	float RepeatWeightMult = 0.5f;
	int32 MaxRepeats = 2;
	TArray<FName> History;
	TMap<FName, int32> Cooldowns;
};

/**
 * Jauge de déséquilibre (R6, F2). Gains : normal, finisher, lame (dos), renvoi ; par étiquette des autres kits.
 * Pleine → Étourdi StunTicks, dégâts × DamageTakenMult, puis jauge à 0. Hors attaque (DecayDelay), elle baisse.
 */
class BESTSLAYER_API FBSBossStagger
{
public:
	FBSBossStagger() = default;
	FBSBossStagger(const FBSBossCommonData& Common, int32 Heroes, float PerExtraHero);

	static float ThresholdFor(float Base, float PerExtraHero, int32 Heroes);
	/** Vrai si l'impact vient du dos du boss (angle > AngleDeg avec son avant, au sol). */
	static bool IsBackHit(const FVector& BossForward, const FVector& BossPos, const FVector& Origin, float AngleDeg);

	float GainFor(FName Tag, bool bFromBack) const;
	bool IsStunned() const { return StunLeft > 0; }
	float TakenMult() const { return IsStunned() ? DamageTakenMult : 1.f; }
	/** Ajoute un coup ; vrai si la jauge vient de se remplir (début de l'Étourdi). */
	bool AddHit(FName Tag, bool bFromBack = false);
	/**
	 * Gain direct hors coup (œuf brisé de la Mère-Crachat, boss_stagger.gd > add_amount) ; compte comme un coup pour
	 * le délai de décroissance. Rien si étourdi ou Amount ≤ 0. Vrai si la jauge vient de se remplir.
	 */
	bool AddAmount(float Amount);
	/** Avance d'un tick ; vrai au tick où l'Étourdi se termine. */
	bool Tick(bool bAllowDecay = true);

	/** L'équipe change : seuil × Ratio, jauge à la même part. */
	void Rescale(float Ratio) { Threshold *= Ratio; FirstThreshold *= Ratio; Value *= Ratio; }

	/**
	 * Étourdissement mérité (stagger > rare_threshold, rare_growth, rare_cap) : un premier seuil plus haut, relevé de
	 * rare_growth fois ce premier seuil à chaque étourdissement, sans dépasser rare_cap fois (CapMost fois si la difficulté en donne un, plus bas). À appeler avant le premier
	 * coup ; sans ces clés (données de Godot), rien ne change.
	 */
	void MakeRare(const FBSBossCommonData& Common, float CapMost = 0.f);
	/** Étourdissements déjà pris. */
	int32 GetStuns() const { return Stuns; }
	/** L'étourdissement en cours dure encore exactement Ticks pas (exécution). Rien hors étourdissement. */
	void HoldStun(int32 Ticks) { StunLeft = IsStunned() ? FMath::Max(Ticks, 1) : 0; }

	float GetValue() const { return Value; }
	/** Jauge montrée : elle monte avec les coups puis, étourdi, se vide avec le temps qu'il reste à en profiter. */
	float GetShown() const { return IsStunned() ? Threshold * FMath::Clamp(static_cast<float>(StunLeft) / static_cast<float>(FMath::Max(StunTicks, 1)), 0.f, 1.f) : Value; }
	float GetThreshold() const { return Threshold; }
	float GetBackAngleDeg() const { return BackAngleDeg; }

private:
	bool Fill();

	float Threshold = 100.f;
	float FirstThreshold = 100.f;
	float RareGrowth = 0.f;
	float RareCap = 1.f;
	int32 Stuns = 0;
	float Value = 0.f;
	float DecayPerTick = 5.f / 60.f;
	int32 DecayDelayTicks = 60;
	int32 TicksSinceHit = 1 << 30;
	int32 StunTicks = 180;
	int32 StunLeft = 0;
	float DamageTakenMult = 1.25f;
	float BackAngleDeg = 120.f;
	TMap<FName, float> Gains;
	TMap<FName, float> TagGains;
};

/**
 * Géométrie pure du Contremaître (contremaitre.gd, boss_zones.gd). Positions au sol (X, Y d'Unreal), unités au choix
 * de l'appelant tant qu'elles sont cohérentes (le jeu passe des mètres, comme les JSON).
 */
namespace BSContremaitreMath
{
	/** Vrai si P est dans la couronne [Inner, Outer] autour de Center. */
	BESTSLAYER_API bool InAnnulus(const FVector& P, const FVector& Center, float Inner, float Outer);
	/** Vrai si P est dans le couloir qui part de Origin vers Dir (longueur, demi-largeur). */
	BESTSLAYER_API bool InCorridor(const FVector& P, const FVector& Origin, const FVector& Dir, float Length, float HalfWidth);
	/** Count directions en étoile, régulièrement espacées à partir de l'angle Start (radians). */
	BESTSLAYER_API TArray<FVector> StarDirs(float Start, int32 Count);
	/**
	 * Longueur de la charge du Bélier depuis From (relatif au centre de l'arène) dans Dir : jusqu'au mur (Wall, < 0 = aucun)
	 * ou au bord du carré de demi-côté Edge, moins WallMargin, bornée à [MinLength, MaxLength].
	 * Exemple : depuis le centre vers +X, Edge 30, sans mur, marge 2,5 → 27,5.
	 */
	BESTSLAYER_API float RamLength(const FVector& From, const FVector& Dir, float Wall, float Edge,
		float MaxLength, float MinLength, float WallMargin);
	/** Hauteur de la Chute de la presse à la part K (0..1) du vol : montée qui ralentit, sommet tenu, chute qui accélère. */
	BESTSLAYER_API float LeapHeight(float K, float Height, float Rise = 0.4f, float Hold = 0.2f);
	/** Part horizontale du trajet du saut à la part K du vol : au-dessus de la zone au sommet, puis chute droite. */
	BESTSLAYER_API float LeapGlide(float K, float Rise = 0.4f, float Hold = 0.2f);
	/** Moulinet : la chaîne passée de Before à After (radians, After ≥ Before) a-t-elle balayé l'angle Angle ? */
	BESTSLAYER_API bool ChainCrossed(float Angle, float Before, float After);
}
