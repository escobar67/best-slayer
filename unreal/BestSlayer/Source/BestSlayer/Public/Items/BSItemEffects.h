#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Items/BSHeroInventory.h"
#include "Items/BSItemGesture.h"
#include "Progression/BSItemCatalog.h"

/**
 * Effets de comportement des objets communs à tous les héros (GDD Objets & raretés R16), portés de
 * `src/gameplay/items/item_behaviors.gd` (18 effets de famille) et des effets génériques de `hero_attack.gd`,
 * `hero_rush.gd`, `hero_progress.gd`, `hero_hurt.gd` et `hero_items.gd` (Finisher Explosif, Gant de Surcharge, écho de
 * dash, vampirisme, Sablier, Second souffle, Bastion). Les effets propres à un kit (Tempête, Citadelle…) restent dans
 * les kits des héros, qui lisent FBSItemSpecials.
 *
 * Règles communes : aucun tirage au hasard ; toutes les valeurs dans `loot_items.json > special_params` ; un dégât
 * d'effet ne nourrit aucun compteur, et la mort causée par une explosion, un éclat ou une onde d'élimination n'en
 * relance aucune (profondeur 1), même si le moteur annonce cette mort au tick suivant.
 */

/** Une réaction à montrer : la présentation y branche ses effets, ses couleurs et ses sons. */
enum class EBSItemCue : uint8
{
	/** Zone autour de From, rayon Radius. */
	Burst,
	/** Trait de From à To, demi-largeur Radius. */
	Line,
	/** Éclat bref sur le héros ou la cible (soin, bouclier, recharge rendue) ; Radius 0 = sans anneau. */
	Pulse,
	/** Un effet se prépare : prochaine attaque armée, charges prêtes, cape réarmée. */
	Ready,
	/** Le bouclier de l'Égide vient de céder. */
	Broken
};

struct BESTSLAYER_API FBSItemCue
{
	/** Nom de l'effet (« kill_burst ») : clé de `special_params`. */
	FString Effect;
	EBSItemCue Shape = EBSItemCue::Burst;
	FVector From = FVector(0, 0, 0);
	FVector To = FVector(0, 0, 0);
	float Radius = 0.f;
	/** Couleur de l'effet (« #ff7a1f »). */
	FString Color;
	/** Son du catalogue audio ; vide sans son propre. */
	FString Sound;
	/** Traumatisme de caméra (0 à 1, échelle de `add_shake`) ; 0 = aucune secousse. */
	float Shake = 0.f;
};

/** Ce que les effets demandent au héros. Le composant du héros l'implémente ; les tests, un faux héros. */
class BESTSLAYER_API IBSItemEffectHost
{
public:
	virtual ~IBSItemEffectHost() = default;

	virtual IBSHeroWorld& ItemWorld() = 0;
	/** Tick de simulation (60 Hz). */
	virtual int32 ItemTick() const = 0;
	/** Pieds du héros (m). */
	virtual FVector HeroFeet() const = 0;
	/** Direction de l'attaque en cours, à défaut celle du regard ; à plat. */
	virtual FVector HeroAimDir() const = 0;
	virtual float HeroHealth() const = 0;
	virtual float HeroMaxHealth() const = 0;
	virtual float HeroArmor() const = 0;
	/** Vague en cours, 0 hors d'une partie ; héros porté. */
	virtual int32 ItemWave() const { return 0; }
	virtual FString ItemHero() const { return FString(); }
	/** Soin borné au maximum ; renvoie le soin réel. */
	virtual float HealHero(float Amount) = 0;
	/** Second souffle : le coup mortel laisse le héros à 1 PV, invulnérable InvulnSeconds secondes. */
	virtual void SurviveAtOneHealth(float InvulnSeconds) = 0;
	/** Raccourcit la recharge, plancher du héros respecté (FBSHeroBody::CooldownAfterCut). */
	virtual void CutSkillCooldown(float Seconds) = 0;
	virtual void CutDashCooldown(float Seconds) = 0;
	virtual void ResetDashCooldown() = 0;
	virtual void ShowItemCue(const FBSItemCue& Cue) = 0;
};

/** Coup reçu par le héros, après la perte de PV. */
struct BESTSLAYER_API FBSItemHurt
{
	/** PV vraiment perdus (après armure et bouclier). */
	float Lost = 0.f;
	/** Dégâts du coup avant l'armure. */
	float Base = 0.f;
	/** PV avant ce coup. */
	float HealthBefore = 0.f;
	/** Ennemi qui a frappé ; 0 = inconnu (piège, zone, tireur déjà mort). */
	uint64 AttackerId = 0;
	/** Brûlure ou zone au sol : ne réveille ni carapace, ni plaques, ni Bastion. */
	bool bSoft = false;
};

/** Réglages des effets, lus une fois dans `special_params`. */
struct BESTSLAYER_API FBSItemEffectsConfig
{
	/** Zone de dégâts : rayon, dégâts par exemplaire, recul. */
	struct FArea { float Radius = 0.f; float Damage = 0.f; float Knockback = 0.f; };

	struct FKillBurst { FArea Area; } KillBurst;
	struct FBladeWave { int32 HitsNeeded = 1; float Damage = 0.f; float Length = 0.f; float HalfWidth = 0.f; float Knockback = 0.f; } BladeWave;
	struct FBloodNova { FArea Area; float Threshold = 0.f; float HealRatio = 0.f; int32 CooldownTicks = 0; } BloodNova;
	struct FThorns { float Ratio = 0.f; float Flat = 0.f; float Range = 0.f; float Knockback = 0.f; float Stun = 0.f; } Thorns;
	struct FSkillEmpower { FArea Area; int32 Charges = 0; float Ring = 0.f; } SkillEmpower;
	struct FDashThrough { float Damage = 0.f; float Radius = 0.f; float Stun = 0.f; float Knockback = 0.f; float HitRing = 0.f; float EndRing = 0.f; } DashThrough;
	struct FKillShards { int32 Count = 0; float Range = 0.f; float Damage = 0.f; float Knockback = 0.f; } KillShards;
	struct FWhirlCleave { FArea Area; int32 HitsNeeded = 1; } WhirlCleave;
	struct FKillPulse { FArea Area; int32 KillsNeeded = 1; float HealRatio = 0.f; } KillPulse;
	struct FGuardShock { FArea Area; int32 BlowsNeeded = 1; } GuardShock;
	struct FSkillNova { FArea Area; } SkillNova;
	struct FDashLanding { FArea Area; float Stun = 0.f; } DashLanding;
	struct FDashStrike { FArea Area; } DashStrike;
	struct FSkillFan { int32 Count = 0; float SpreadDeg = 0.f; float Length = 0.f; float HalfWidth = 0.f; float Damage = 0.f; float Knockback = 0.f; } SkillFan;
	struct FHitMend { int32 HitsNeeded = 1; float HealRatio = 0.f; } HitMend;
	struct FSkillWard { float Shield = 0.f; int32 DurationTicks = 0; float Ring = 0.f; } SkillWard;
	struct FHurtRecharge { float Cut = 0.f; int32 CooldownTicks = 0; float Ring = 0.f; } HurtRecharge;

	struct FFinisherBlast { FArea Area; float Shake = 0.f; } FinisherBlast;
	struct FOverchargeChain { int32 HitsNeeded = 1; float Damage = 0.f; int32 TargetsBase = 0; float Range = 0.f; float Knockback = 0.f; } OverchargeChain;
	struct FDashEcho { FArea Area; } DashEcho;
	struct FVampireKill { float Heal = 0.f; } VampireKill;
	struct FHourglass { float Cut = 0.f; } Hourglass;
	struct FLastBreath { FArea Burst; float Invuln = 0.f; int32 RiposteTicks = 0; float RiposteHeal = 0.f; float RiposteHealCap = 0.f; int32 RechargeKills = 0; float Ring = 0.f; float Shake = 0.f; } LastBreath;
	/** Dette de la Faille : le coup mortel suivant est effacé, une fois par dette. */
	struct FRiftDebt { FArea Burst; float Heal = 0.f; float Shake = 0.f; } RiftDebt;
	struct FBulwarkPulse { FArea Area; float ArmorRatio = 0.f; int32 CooldownTicks = 0; } BulwarkPulse;

	bool Load(const FBSItemCatalog& Catalog, const FBSFlatJson& LootItems, TArray<FString>& OutErrors);
	/** Couleur de l'effet ; blanc si les données n'en donnent pas. */
	FString Color(const FString& Effect) const { return FBSItemCatalog::TextOf(Colors, Effect, TEXT("#ffffff")); }

	TArray<FBSTextPair> Colors;
	/** Gestes des cartes croisées, des mutations et des braises ; vide sans réglages. */
	TArray<FBSItemGesture> Gestures;
	/** Dégâts ajoutés aux gestes à chaque vague (`loot_items.json > gesture_growth_per_wave`) ; 0 : figés. */
	float GestureGrowth = 0.f;
};

/** Règles pures des effets (testées seules, sans monde). */
namespace BSItemEffectRules
{
	/** Compteur après Hits coups : renvoie combien de fois l'effet part, garde le reste dans Counter. */
	BESTSLAYER_API int32 Step(int32& Counter, int32 Hits, int32 Needed);
	/** Le coup fait passer les PV sous le seuil, recharge prête, héros encore debout. */
	BESTSLAYER_API bool NovaTriggers(float Before, float After, float MaxHealth, float Threshold, int32 Tick, int32 ReadyTick);
	/** Dégâts renvoyés : (coup × Ratio + Flat) par exemplaire. */
	BESTSLAYER_API float ThornsDamage(float Received, float Ratio, float Flat, int32 Stacks);
	/** Dégâts qui passent le bouclier ; Ward perd ce qu'il absorbe, ou tombe à 0 s'il a expiré. */
	BESTSLAYER_API float WardAbsorb(float Damage, float& Ward, int32 Tick, int32 EndTick);
	/** Count directions à plat autour de Forward, SpreadDeg degrés entre deux voisines. */
	BESTSLAYER_API TArray<FVector> FanDirs(const FVector& Forward, int32 Count, float SpreadDeg);
	/** Soin d'un coup de riposte, sans dépasser le reste du plafond ni les PV manquants. */
	BESTSLAYER_API float RiposteHeal(float Dealt, float Ratio, float CapLeft, float Missing);
}

/** État des effets d'un héros, valable sur l'horloge du héros. Pour une suspension : SaveState et LoadState. */
struct BESTSLAYER_API FBSItemEffectsState
{
	int32 WaveHits = 0;
	int32 WhirlHits = 0;
	int32 MendHits = 0;
	int32 ChainHits = 0;
	int32 PulseKills = 0;
	int32 ShockBlows = 0;
	int32 EmpowerCharges = 0;
	bool bStrikeArmed = false;
	int32 NovaReadyTick = 0;
	int32 RechargeReadyTick = 0;
	int32 BulwarkReadyTick = 0;
	float Ward = 0.f;
	int32 WardEndTick = 0;
	/** Éliminations avant que la Cape du Dernier Souffle se réarme ; 0 = prête. */
	int32 BreathKillsLeft = 0;
	int32 RiposteEndTick = 0;
	float RiposteHealed = 0.f;
	/** Dettes de la Faille déjà consommées. */
	int32 DebtsUsed = 0;
};

/**
 * Effets d'objets d'un héros. Le héros prévient à chaque événement ; les effets frappent par IBSHeroWorld.
 *
 * Ordre pour un coup reçu : Absorb → TrySecondWind → perte de PV → OnDamageTaken.
 */
class BESTSLAYER_API FBSItemEffects
{
public:
	/** Host, réglages et compteurs doivent vivre plus longtemps que l'objet. */
	FBSItemEffects(IBSItemEffectHost& InHost, const FBSItemEffectsConfig& InConfig, const FBSItemSpecials& InSpecials)
		: Host(&InHost), Config(&InConfig), Specials(&InSpecials) {}

	/**
	 * Une attaque du héros a touché Hits ennemis ; At = pieds du premier touché. À appeler une fois par coup de mêlée ou
	 * par tir qui touche, jamais pour une compétence ni pour un effet. bRush : seulement la percée et l'Estoc
	 * (`start_lunge` de Godot), qui ne chargent pas le Gant de Surcharge ; le Bélier de Brèche, lui, le charge (faux).
	 * Blow : FBSKitHit::Blow, une frappe ne compte qu'une fois pour les gestes, même si elle touche image après image.
	 */
	static constexpr int32 NotABlow = -2147483647;
	void OnAttackHits(int32 Hits, const FVector& At, bool bRush = false, int32 Blow = 0);
	/**
	 * Dernier coup du combo (première frappe seulement) : explosion à Center. Renvoie les ennemis touchés, à ajouter à
	 * ceux du coup avant OnAttackHits (mêlée).
	 */
	int32 OnFinisher(const FVector& Center);
	void OnSkillUsed();
	/** From : pieds du héros avant le départ (m). */
	void OnDashStart(const FVector& From);
	void OnDashEnd(const FVector& From, const FVector& To);
	/** Ennemi tué par le héros ; HitTag = étiquette du coup mortel (coupe les chaînes d'effets). */
	void OnKill(uint64 VictimId, const FVector& VictimFeet, const FString& HitTag);
	/** Coups portés par le kit cette image, étiquettes comprises (gestes « kit »). */
	void OnKitHit(uint64 TargetId, const FVector& Feet, const FString& Tag);
	/** Une fois par image, avant tout le reste : les frappes en attente partent. */
	void Tick();
	/** Dégâts vraiment infligés par le héros : soigne pendant la riposte du Second souffle. */
	void OnHitDealt(float Dealt);

	/** Avant la perte de PV : le bouclier de l'Égide absorbe ce qu'il peut. Renvoie les dégâts restants. */
	float Absorb(float Damage);
	/** Le coup serait mortel et la cape est prête : le héros survit (vrai = ne retirer aucun PV, coup terminé). */
	bool TrySecondWind(float Damage);
	/** La Cape du Dernier Souffle se déclenche, sans condition : le poste qui décide des morts l'a dit. */
	void Breathe();
	/**
	 * Débordement, à redire à chaque pas : cape permise ou non ; RechargeTicks > 0 : elle se réarme après ce temps, et les
	 * éliminations de monstres ne comptent plus (LoadState la réarme à l'élimination d'un héros).
	 */
	void SetDuelBreath(bool bAllowed, int32 RechargeTicks);
	/** Déclenchements de la cape depuis la création. */
	int32 GetBreaths() const { return Breaths; }
	/** Après la perte de PV. */
	void OnDamageTaken(const FBSItemHurt& Hurt);

	bool IsRiposteActive() const { return Host->ItemTick() < State.RiposteEndTick; }
	const FBSItemEffectsState& GetState() const { return State; }
	/** Pour une suspension : les ticks deviennent des durées restantes, l'horloge repart à 0 à la reprise. */
	FBSItemEffectsState SaveState() const;
	/** Reprend un état de SaveState sur l'horloge actuelle du héros. */
	void LoadState(const FBSItemEffectsState& Saved);
	/** Nouvelle partie : compteurs, recharges et bouclier à zéro, cape prête. */
	void Reset()
	{
		State = FBSItemEffectsState();
		Moves = FBSItemGestureState();
	}
	const FBSItemGestureState& GetMoves() const { return Moves; }

	/** Étiquette de dégâts d'un effet : ce coup ne compte pas comme une attaque. */
	static bool IsEffectTag(const FString& Tag);

private:
	int32 Stacks(const TCHAR* Effect) const { return Specials->Count(Effect); }
	/** Frappe Id ; vrai si le coup a porté. */
	bool Strike(uint64 Id, const TCHAR* Effect, float Damage, float Knockback, const FVector& From, bool bArea, float Stun = 0.f,
		const TCHAR* DamageType = TEXT("physique"));
	int32 StrikeArea(const FVector& Center, const FBSItemEffectsConfig::FArea& Area, int32 Count, const TCHAR* Effect,
		const TCHAR* Sound = TEXT(""), uint64 Excluded = 0, float Stun = 0.f, float Shake = 0.f);
	/** Frappe tout ce que croise une lame droite de Length m partie du héros. */
	void StrikeLine(const FVector& Origin, const FVector& Dir, float Length, float HalfWidth, float Damage, float Knockback,
		const TCHAR* Effect, const TCHAR* Sound);
	void Cue(const TCHAR* Effect, EBSItemCue Shape, const FVector& From, const FVector& To, float Radius, const TCHAR* Sound = TEXT(""),
		float Shake = 0.f) const;
	void Chain(int32 Count);
	void KillShards(uint64 VictimId, const FVector& At);
	void KillPulse();
	void Thorns(const FBSItemHurt& Hurt);
	void BloodNova(const FBSItemHurt& Hurt);
	void GiveWard(float Shield, int32 DurationTicks);
	/** Un événement du héros : tout geste porté qui l'attend compte, et part s'il est prêt (BSItemGesture.cpp). */
	void Gesture(FBSItemGesture::EOn On, const FVector& Point, const FVector& From, int32 Hits = 1, const FString& Tag = FString(), int32 Blow = 0);
	void Launch(int32 Index, const FVector& Point, const FVector& From);
	void Pulse(const FBSItemGestureState::FPending& Now, bool bLast);
	void GestureLine(const FBSItemGesture& G, const FVector& Origin, const FVector& Dir, float Length, float Damage, TArray<uint64>& Struck, bool bLoud);

	IBSItemEffectHost* Host;
	const FBSItemEffectsConfig* Config;
	const FBSItemSpecials* Specials;
	FBSItemEffectsState State;
	FBSItemGestureState Moves;
	int32 Breaths = 0;
	bool bBreathAllowed = true;
	int32 BreathRecharge = 0;
	int32 BreathReadyTick = 0;
};
