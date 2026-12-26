#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroStats.h"
#include "PvP/BSDebordementRules.h"

class IBSPvpNumbers;

/** Cible d'un coup, du point de vue des objets de duel. */
enum class EBSPvpPrey : uint8 { Monster, Elite, Boss, Hero };

/** Réglages des objets de duel (`pvp_items.json > items.<id>.params` et `rules`). Durées en secondes, parts de 0 à 1. */
struct BESTSLAYER_API FBSPvpItemsConfig
{
	struct FGrudge { float MinHitShare = 0.03f, ShieldShare = 0.1f, DurationS = 4.f, CooldownS = 10.f; } Grudge;
	/** Follow : ce que gagne le coup suivant du porteur sur celui qu'il vient de traverser, pendant FollowS. */
	struct FGrave { float Slow = 0.2f, SlowS = 1.2f, RadiusM = 1.3f, HeightM = 0.8f, Follow = 0.f, FollowS = 0.f; } Grave;
	/** FarShare : part du soin pour un ennemi tué au-delà de RadiusM. */
	struct FRelay { float Kill = 0.01f, Elite = 0.04f, Hero = 0.06f, RadiusM = 3.f, FarShare = 0.f, AllyShare = 0.5f, AllyRadiusM = 8.f; } Relay;
	/** ExtraM : mètres ajoutés au dash, les mêmes pour tous ; 0 : DashMult. */
	/** DashPauses à 1 : un dash suspend la course au lieu de la remettre à zéro. */
	struct FHooves { float ChargeS = 3.f, MinSpeedShare = 0.5f, DashMult = 2.f, ExtraM = 0.f, DashPauses = 0.f; } Hooves;
	struct FLast { float HealthBelow = 0.25f, Speed = 0.25f, SpeedHurt = 0.15f, HurtWindowS = 4.f, LingerS = 2.f; } Last;
	struct FReap { float Monster = 0.1f, Elite = 0.05f, Hero = 0.08f; } Reap;
	struct FBounce { float RangeM = 4.f, Share = 0.2f; int32 Max = 4; TArray<FString> Tags; } Bounce;
	struct FSeal { float First = 0.1f, Extra = 0.02f, HeroExtra = 0.05f, Cap = 0.2f, WindowS = 2.5f; } Seal;
	struct FGuard { int32 Hits = 3; float WindowS = 3.f, RadiusM = 3.5f, KnockbackMS = 14.f, ArmorCut = 0.3f, ArmorCutS = 3.f, CooldownS = 6.f, HitShare = 0.f; } Guard;
	struct FMourn { float RadiusM = 12.f, ShieldShare = 0.25f, DurationS = 5.f, CooldownS = 20.f; } Mourn;
	struct FBark { float RestS = 3.f, HitMult = 0.5f; } Bark;
	struct FPact { float Lifesteal = 0.04f, TakenAdd = 0.1f; } Pact;
	struct FPurse { float Chance = 0.12f, RaidChance = 0.12f, Gold = 2.f, GoldPerWave = 0.04f, EliteChance = 1.f, EliteMult = 6.f; } Purse;
	/** Loss : crans perdus par coup reçu ; 0 : tous. */
	struct FBet { float PerHit = 0.02f, Cap = 0.2f, HeroCap = 0.1f, IdleS = 3.f; int32 Loss = 0; } Bet;
	struct FGlass { float Seconds = 10.f, Speed = 0.15f; } Glass;
	/** Ralentissement d'un héros : plafond, durée d'un épisode, puis répit. */
	struct FSlow { float Cap = 0.25f, ExitS = 1.2f, ImmuneS = 2.f; } Slow;
	/** Soins d'objets : part des PV max par fenêtre. */
	struct FHeal { float CapShare = 0.05f; int32 WindowTicks = 60; } Heal;

	static FBSPvpItemsConfig Load(const IBSPvpNumbers& Json);
};

/** Un héros vu par les objets au début d'un pas (m, à plat). */
struct BESTSLAYER_API FBSPvpItemBody
{
	int32 Slot = 0;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	FVector2D At = FVector2D::ZeroVector;
	/** Hauteur des pieds (m) : on esquive un dash en sautant. */
	float FeetM = 0.f;
	float SpeedMS = 0.f;
	float BaseSpeedMS = 5.f;
	/** Longueur de son dash sans objet (m). */
	float DashM = 4.f;
	bool bDashing = false;
	/** Attaque, compétence ou ultime en cours. */
	bool bActing = false;
	bool bAlive = true;
	float Health = 100.f;
	float MaxHealth = 100.f;
};

/** Ce que les objets font au monde ; le directeur l'applique aux corps. */
class IBSPvpItemsHost
{
public:
	virtual ~IBSPvpItemsHost() = default;
	virtual void HealBy(int32 Slot, float Amount) = 0;
	/** Remplace le bonus de Item sur Slot ; ClearBonus le retire. */
	virtual void SetBonus(int32 Slot, const FString& Item, const FString& Stat, EBSStatLayer Layer, float Value) = 0;
	virtual void ClearBonus(int32 Slot, const FString& Item) = 0;
	/** Achève un monstre touché, ou un héros. Faux : il était protégé. */
	virtual bool Reap(int32 Slot, uint64 Target) = 0;
	virtual bool ReapHero(int32 Slot, int32 Victim) = 0;
	/** Rebond doux depuis Target vers l'ennemi le plus proche. */
	virtual void BounceFrom(int32 Slot, uint64 Target, float RangeM, float Damage) = 0;
	/** Repousse les monstres autour de Slot, sans dégâts. */
	virtual void PushMonsters(int32 Slot, float RadiusM, float SpeedMS) = 0;
	/** Coupe la garde ou le geste de Slot, le repousse, et lui retire Damage PV sans jamais le tuer. */
	virtual bool BreakHero(int32 Slot, int32 By, const FVector2D& From, float SpeedMS, float Damage) = 0;
	virtual void DropPurse(int32 Slot, int32 Gold, const FVector2D& At) = 0;
	/** Durée d'un ralentissement après la Ténacité de la victime (0 à 1). */
	virtual float SlowScale(int32 Slot) const = 0;
	/** À montrer aux deux joueurs : Moment = « shield », « bark », « hooves », « broken », « slow », « wave », « reap », « heal », « haste ». */
	virtual void Tell(int32 Slot, const FString& Item, const FString& Moment, int32 Other, float Seconds) = 0;
};

/**
 * Objets de duel portés pendant une partie de Débordement (portage et refonte de `pvp_item_behaviors.gd`). Logique pure, à
 * 60 pas par seconde, chez l'hôte seul. Un coup d'effet ne relance jamais d'effet, et rien n'est tiré au hasard.
 *
 * Les coups portés sont notés puis joués au pas suivant : un effet ne frappe jamais au milieu du tick d'un kit.
 */
class BESTSLAYER_API FBSPvpItems
{
public:
	static constexpr int32 Tps = 60;

	FBSPvpItems(const FBSPvpItemsConfig& InConfig, IBSPvpItemsHost& InHost) : Cfg(InConfig), Host(&InHost) {}

	/** Le joueur Slot prend la carte spéciale Special. */
	void Take(int32 Slot, const FString& Special);
	int32 Count(int32 Slot, const FString& Special) const;
	bool HasAny() const;
	/** Objets de Slot, dans l'ordre où il les a pris ; un exemplaire de plus y est deux fois. */
	TArray<FString> OwnedBy(int32 Slot) const;
	void Step(int32 InTick, const TArray<FBSPvpItemBody>& InBodies);

	/** Coup porté par un geste du héros (jamais par un objet). HealthRatio : PV restants de la cible. */
	void OnHit(int32 Slot, uint64 Target, EBSPvpPrey Prey, const FString& Tag, bool bUltimate, float Damage, float HealthRatio);
	/** Coup d'un héros sur un héros qui a retiré des PV. */
	void OnDuel(int32 Attacker, int32 Victim);
	/** Multiplicateur d'un coup entre héros ; l'écorce de la victime se casse ici. */
	float DuelFactor(int32 Attacker, int32 Victim);
	/** Avant la perte de PV : ce qui passe le bouclier. */
	float Absorb(int32 Slot, float Damage);
	/** Après la perte de PV. Received : dégâts avant bouclier. */
	void OnHurt(int32 Slot, float Received, float HealthAfter, bool bSoft);
	/** Élimination ; bRaid : le monstre vivait dans la cour adverse. */
	void OnKill(int32 Slot, EBSPvpPrey Prey, const FVector2D& At, int32 Wave, bool bRaid);
	void OnHeroDown(int32 Victim);
	void OnBreachOpened();

	float ShieldOf(int32 Slot) const;

	// --- Règles pures (mêmes exemples que Godot) ---
	/** Ultime : part des PV max rendue. Exemples (10 %, 2 %, 5 %, 20 %) : 3 monstres → 0,14 ; 1 monstre + 2 héros → 0,2. */
	static float SealShare(int32 Monsters, int32 Heroes, const FBSPvpItemsConfig::FSeal& P);
	/** Bourse à la vague Wave. Exemple : vague 10 → 3 ; Élite → 17. */
	static int32 PurseGold(int32 Wave, bool bElite, const FBSPvpItemsConfig::FPurse& P);
	/** Seuil d'exécution, négatif pour un boss. */
	static float ReapBelow(EBSPvpPrey Prey, const FBSPvpItemsConfig::FReap& P);

private:
	struct FStruck
	{
		uint64 Target = 0;
		EBSPvpPrey Prey = EBSPvpPrey::Monster;
		float HealthRatio = 1.f;
		float Damage = 0.f;
		bool bSkill = false;
	};
	struct FSlowed
	{
		float Value = 0.f;
		int32 Start = -1;
		int32 End = -1;
		int32 Immune = -1;
	};
	struct FCarrier
	{
		int32 Slot = 0;
		TArray<FString> Owned;
		FBSPvpItemBody Body;
		FVector2D Before = FVector2D::ZeroVector;
		bool bSeen = false;
		TArray<FStruck> Struck;
		TArray<int32> ReapHeroes;

		float Shield = 0.f;
		int32 ShieldEnd = 0;
		int32 GrudgeReady = 0;
		int32 MournReady = 0;
		int32 DuelHurt = -1000000;
		int32 LastSwing = 0;
		bool bBark = false;
		int32 RunTicks = 0;
		bool bHooves = false;
		bool bHoovesSpent = false;
		int32 LastLinger = 0;
		float LastSpeed = 0.f;
		int32 BetStacks = 0;
		int32 BetTick = -1000000;
		int32 BetShown = 0;
		TArray<int32> Blows;
		int32 GuardReady = 0;
		bool bWave = false;
		int32 SealStart = -1000000;
		TArray<uint64> SealSeen;
		int32 SealHeroes = 0;
		float SealGiven = 0.f;
		/** Dernier héros traversé, et fin du bonus du coup suivant. */
		int32 FollowOn = 0;
		int32 FollowEnd = 0;
		int32 Bounces = 0;
		int32 LastSkill = -1000000;
		float PurseShare = 0.f;
		TArray<int32> Crossed;
		int32 GlassEnd = 0;
		int32 CutEnd = 0;
		FSlowed Slowed;
		/** Soins récents (tick, PV) : plafond par seconde. */
		struct FHealed { int32 At = 0; float Amount = 0.f; };
		TArray<FHealed> Heals;
	};
	static int32 Ticks(float Seconds) { return FMath::RoundToInt(Seconds * static_cast<float>(Tps)); }
	FCarrier& Of(int32 Slot);
	FCarrier* Seek(int32 Slot);
	const FCarrier* Find(int32 Slot) const;
	int32 CountOf(const FCarrier& C, const TCHAR* Special) const;
	bool IsFoe(const FCarrier& A, const FCarrier& B) const { return A.Body.Team != B.Body.Team; }
	void Heal(FCarrier& C, float Amount, const TCHAR* Item);
	void GiveShield(FCarrier& C, const TCHAR* Item, float Amount, float DurationS);
	/** Vrai si un ralentissement commence ou se prolonge. */
	bool Slow(FCarrier& Victim, int32 From, float Value, float Seconds);
	void PlayStruck(FCarrier& C);
	void StepGrave(FCarrier& C);
	void StepHooves(FCarrier& C);
	void StepLast(FCarrier& C);
	void StepBark(FCarrier& C);
	void StepBet(FCarrier& C);
	void StepGuard(FCarrier& C);
	void DropBet(FCarrier& C);
	/** Mort : plus rien d'acquis, les recharges restent. */
	void Fall(FCarrier& C);

	FBSPvpItemsConfig Cfg;
	IBSPvpItemsHost* Host;
	TArray<FCarrier> Carriers;
	int32 Tick = 0;
};
