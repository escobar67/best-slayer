#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Items/BSItemCueFx.h"
#include "Items/BSItemEffects.h"
#include "Items/BSItemFeed.h"
#include "Items/BSItemHurtHook.h"
#include "Items/BSItemsData.h"
#include "BSHeroItemsComponent.generated.h"

class ACharacter;
class UBSBrecheComponent;
class UBSDemain9KitComponent;
class UBSHeroCombatComponent;
class UBSSevereKitComponent;
struct FBSBrecheEventInfo;
struct FBSBrecheHitInfo;
struct FBSCombatEventData;
class FBSDashModel;
struct FBSDemain9EventInfo;
struct FBSDemain9HitInfo;
struct FBSHitPacket;
struct FBSRosterHitInfo;
struct FBSSevereEventInfo;

/** Coup d'un effet d'objet qui a porté (cm). */
struct BESTSLAYER_API FBSItemHitInfo
{
	TWeakObjectPtr<AActor> Target;
	int32 Damage = 0;
	bool bKilled = false;
	bool bArea = false;
	/** Nom de l'effet (« kill_burst ») et type de dégâts (« physique », « foudre »). */
	FName Tag;
	FName DamageType;
	FVector Direction = FVector::ForwardVector;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnItemHit, const FBSItemHitInfo&);

/** Branchement « coup reçu » qui prévient son composant : les ripostes des objets attendent la fin du coup. */
class BESTSLAYER_API FBSDeferredItemHurtHook : public FBSItemHurtHook
{
public:
	FBSDeferredItemHurtHook(FBSItemEffects& InEffects, int32& InDepth) : FBSItemHurtHook(InEffects), Depth(&InDepth) {}

	virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override;
	virtual bool PreventHeroDeath(const FBSHeroHurtView& Hurt) override;
	virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override;

private:
	int32* Depth;
};

/**
 * Effets spéciaux des objets (Lame du Carnage, Pas de foudre, Égide…) sur le héros qui porte ce composant, quel que soit
 * son kit. Créé par le volant de la partie au premier objet à effet : sans lui, rien ne change.
 *
 * Il écoute le kit, puis joue les effets dans son propre tick, après celui du kit (FBSItemFeed). Un effet ne frappe donc
 * jamais au milieu d'un tick de combat ; ceux qui répondent à un coup reçu frappent à l'image suivante.
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSHeroItemsComponent : public UActorComponent, public IBSItemEffectHost, public IBSHeroWorld
{
	GENERATED_BODY()

public:
	UBSHeroItemsComponent();

	/** Composant de ce héros, créé s'il manque ; nullptr si les données des objets sont illisibles (voir le journal). */
	static UBSHeroItemsComponent* Ensure(ACharacter& Hero, FName InHeroId);

	/** Ajoute un exemplaire d'un effet (`loot_items.json > items.<id>.special`). */
	void AddSpecial(const FString& Special);
	void DropSpecial(const FString& Special) { Specials.Drop(Special); }
	/** Effets de la forge déjà posés sur ce corps (UBSMatchHeroRig::FollowForge). */
	int32 ForgeGiven = 0;
	int32 CountOf(const FString& Special) const { return Specials.Count(Special); }
	/** État des effets (HUD, suspension) ; nullptr avant Ensure. */
	const FBSItemEffects* GetEffects() const { return Effects.Get(); }
	/** Partie reprise : éliminations avant que la Cape du Dernier Souffle se réarme, dettes de la Faille consommées. */
	void RestoreBreath(int32 KillsLeft, int32 DebtsUsed = 0);
	/** Duel : cape permise ou non ; RechargeS > 0 : réarmée par le temps, plus par les monstres. */
	void SetDuelBreath(bool bAllowed, float RechargeS);
	/** Héros dont l'hôte décide la vie et la mort : la cape attend son annonce (Breathe) au lieu de se déclencher. */
	void FollowToldDeaths();
	void Breathe();
	/** Coup ou mort annoncés par l'hôte, que le kit de ce poste n'a pas vus : les effets « au coup » et « à l'élimination » partent. */
	void HearHit(AActor& Struck, const FString& Tag, int32 Final) { NoteHit(&Struck, Tag, Final, false); }
	void HearKill(AActor& Victim, bool bByItem);
	/** Coup d'un objet sur un corps donné, dégâts déjà multipliés par ceux du héros ; rend les dégâts portés. */
	int32 StrikeOne(AActor& Struck, float Damage, const FString& Tag, const FVector& FromFeetM);

	/** Coups des effets : le volant les compte et les montre comme ceux du héros. */
	FBSOnItemHit OnItemHit;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- IBSItemEffectHost (mètres, pieds) ---
	virtual IBSHeroWorld& ItemWorld() override { return *this; }
	virtual int32 ItemTick() const override { return static_cast<int32>(Clock); }
	virtual FVector HeroFeet() const override;
	virtual FVector HeroAimDir() const override;
	virtual float HeroHealth() const override;
	virtual float HeroMaxHealth() const override;
	virtual float HeroArmor() const override;
	virtual int32 ItemWave() const override;
	virtual FString ItemHero() const override { return HeroId.ToString(); }
	virtual float HealHero(float Amount) override;
	virtual void SurviveAtOneHealth(float InvulnSeconds) override;
	virtual void CutSkillCooldown(float Seconds) override;
	virtual void CutDashCooldown(float Seconds) override;
	virtual void ResetDashCooldown() override;
	virtual void ShowItemCue(const FBSItemCue& Cue) override;

	// --- IBSHeroWorld (mètres, pieds) : les effets n'ont besoin que des zones, des traits et des coups ---
	virtual FVector ClipPath(const FVector& From, const FVector& To) const override;
	virtual FVector FloorPoint(const FVector& P) const override { return P; }
	virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override;
	virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override;
	virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override { Out.Reset(); }
	virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override;
	virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override;
	virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override;
	virtual bool IsAlive(uint64 Id) const override;
	virtual bool IsWindingUp(uint64 Id) const override { return false; }
	virtual bool InterruptWindup(uint64 Id) override { return false; }
	virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override;
	virtual void Stun(uint64 Id, float Seconds) override;
	virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override {}
	virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override { Out.Reset(); }
	virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override { return false; }
	virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override { return 0; }
	virtual FVector MoveHero(const FVector& Delta) override { return FVector::ZeroVector; }
	virtual float RandomUnit() override { return 0.5f; }

private:
	struct FTarget
	{
		uint64 Key = 0;
		FVector Feet = FVector::ZeroVector;
		float Radius = 0.f;
		float Height = 0.f;
	};
	struct FLateHit
	{
		uint64 Id = 0;
		FBSKitHit Hit;
	};
	/** Vagues et zones coupées par un mur (enemies.json > ai.area_cover). */
	struct FCover
	{
		bool bEnabled = true;
		float OriginLift = 0.6f;
		float TargetLift = 0.9f;
		float BossTargetLift = 2.f;
		float MinDistance = 0.5f;
		TArray<FString> ExemptTags;
	};

	bool Setup(ACharacter& Hero, FName InHeroId);
	bool LoadData(TArray<FString>& OutErrors);
	void Bind();
	void Unbind();
	void SetHook(bool bOn);
	bool IsReady() const { return Effects.IsValid() && Feed.IsValid(); }
	FBSItemFeedFrame ReadFrame() const;
	FBSDashModel* DashOfHero() const;
	float DamageStat() const;
	/** Marque les effets qui durent (bouclier, charges, riposte), à intervalle régulier. */
	void ShowHeldEffects();
	FVector HeroAttackDir() const;
	void NoteHit(AActor* Struck, const FString& Tag, int32 Final, bool bKilled, int32 Blow = 0);
	/** Finisher de mêlée, ou des remparts : devant le héros. */
	void NoteFinisherAhead(bool bAddToHits);
	AActor* ActorOf(uint64 Id) const;
	template <typename TTest> void Collect(const FVector& Ref, float Radius, TTest Test, TArray<uint64>& Out) const;
	bool IsBehindCover(const AActor& Struck, const FVector& StruckFeet, const FBSKitHit& Hit) const;

	UFUNCTION() void HandleSevereHit(const FBSRosterHitInfo& Hit);
	UFUNCTION() void HandleSevereEvent(const FBSSevereEventInfo& Info);
	UFUNCTION() void HandleDemain9Hit(const FBSDemain9HitInfo& Hit);
	UFUNCTION() void HandleDemain9Event(const FBSDemain9EventInfo& Info);
	void HandleBrecheHit(const FBSBrecheHitInfo& Hit);
	void HandleBrecheEvent(const FBSBrecheEventInfo& Info);
	void HandleFantassinHit(AActor* Struck, const FBSHitPacket& Packet, int32 FinalDamage);
	void HandleFantassinEvent(const FBSCombatEventData& Event);

	TWeakObjectPtr<ACharacter> Body;
	TWeakObjectPtr<UBSSevereKitComponent> Severe;
	TWeakObjectPtr<UBSDemain9KitComponent> Demain9;
	TWeakObjectPtr<UBSBrecheComponent> Breche;
	TWeakObjectPtr<UBSHeroCombatComponent> Fantassin;

	FName HeroId;
	/** Partie de la vague lue par ItemWave, cherchée une fois. */
	mutable TWeakObjectPtr<const class ABSMatchDirector> Match;
	FBSItemsData Data;
	FBSItemSpecials Specials;
	TUniquePtr<FBSItemEffects> Effects;
	TUniquePtr<FBSItemFeed> Feed;
	TUniquePtr<FBSDeferredItemHurtHook> Hook;
	FCover Cover;
	float ChainFree = 0.f;
	float ChainSoftCap = 0.f;
	float DashExtraS = 0.f;

	/** Ticks de 60 Hz écoulés : horloge des recharges et des durées d'effet. */
	double Clock = 0.0;
	int32 DashStartTick = 0;
	int32 NextHeldTick = 0;
	FBSItemCueGate CueGate;
	bool bWasDashing = false;
	/** Finisher de Brèche annoncé : il souffle au premier rempart lancé. */
	bool bRempartFinisher = false;
	/** Plus de 0 pendant un coup reçu : les coups des effets sont gardés dans LateHits. */
	int32 HurtDepth = 0;
	TArray<FLateHit> LateHits;
	mutable TMap<uint64, TWeakObjectPtr<AActor>> Known;
};
