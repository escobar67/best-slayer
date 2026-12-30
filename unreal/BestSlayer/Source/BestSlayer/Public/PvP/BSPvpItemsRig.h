#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroHurtHooks.h"
#include "PvP/BSPvpItems.h"
#include "PvP/BSPvpMatch.h"

class AActor;
class ABSEnemyBase;
class ABSPvpDirector;
struct FBSItemDef;
struct FBSMatchHit;
struct FBSPvpFighter;

/**
 * Objets de duel dans le moteur, chez l'hôte : relève les corps pour FBSPvpItems et joue ses effets sur eux. Les stats
 * changent dans la progression, donc les invités voient les vitesses de l'hôte.
 *
 * Usage (ABSPvpDirector) : Open à la mise en place, Wire par combattant, Step à chaque pas, Close avant la fin du monde.
 */
class BESTSLAYER_API FBSPvpItemsRig : public IBSPvpItemsHost
{
public:
	explicit FBSPvpItemsRig(ABSPvpDirector& InOwner) : Owner(&InOwner) {}
	virtual ~FBSPvpItemsRig() override;
	FBSPvpItemsRig(const FBSPvpItemsRig&) = delete;
	FBSPvpItemsRig& operator=(const FBSPvpItemsRig&) = delete;

	void Open(const FBSPvpItemsConfig& Config);
	bool IsOpen() const { return Items.IsValid(); }
	void Wire(const FBSPvpFighter& F);
	void Close();
	/** Carte prise ; vrai si c'est une carte spéciale du Débordement. */
	bool Take(int32 Slot, const FBSItemDef& Item);
	TArray<FString> OwnedBy(int32 Slot) const { return Items ? Items->OwnedBy(Slot) : TArray<FString>(); }
	int32 Count(int32 Slot, const TCHAR* Special) const { return Items ? Items->Count(Slot, FString(Special)) : 0; }
	void NoteHit(int32 Slot, const FBSMatchHit& Hit);
	/** Un pas, puis les évènements à montrer. */
	TArray<FBSPvpEvent> Step(int32 Tick);
	/** Élimination d'un monstre par Slot ; Zone : la cour où il vivait. */
	void NoteKill(int32 Slot, const ABSEnemyBase& Enemy, bool bMiniboss, bool bElite, int32 Wave, EBSPvpTeam Zone);
	void NoteDown(int32 Victim, int32 Slayer);
	void NoteDuel(int32 Attacker, int32 Victim) { if (Items) { Items->OnDuel(Attacker, Victim); } }
	float DuelFactor(int32 Attacker, int32 Victim) { return Items ? Items->DuelFactor(Attacker, Victim) : 1.f; }
	void OpenBreach() { if (Items) { Items->OnBreachOpened(); } }

	virtual void HealBy(int32 Slot, float Amount) override;
	virtual void SetBonus(int32 Slot, const FString& Item, const FString& Stat, EBSStatLayer Layer, float Value) override;
	virtual void ClearBonus(int32 Slot, const FString& Item) override;
	virtual bool Reap(int32 Slot, uint64 Target) override;
	virtual bool ReapHero(int32 Slot, int32 Victim) override;
	virtual void BounceFrom(int32 Slot, uint64 Target, float RangeM, float Damage) override;
	virtual void PushMonsters(int32 Slot, float RadiusM, float SpeedMS) override;
	virtual bool BreakHero(int32 Slot, int32 By, const FVector2D& From, float SpeedMS, float Damage) override;
	virtual void DropPurse(int32 Slot, int32 Gold, const FVector2D& At) override;
	virtual float SlowScale(int32 Slot) const override;
	virtual void Tell(int32 Slot, const FString& Item, const FString& Moment, int32 Other, float Seconds) override;

private:
	class FHook : public IBSHeroHurtHook
	{
	public:
		FBSPvpItems* Items = nullptr;
		int32 Slot = 0;
		float Received = 0.f;
		TWeakObjectPtr<AActor> Body;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override;
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override;
	};
	/** Avant les relevés du duel (FBSPvpHurtMeter::Order) : la jauge ne compte que ce qui passe. */
	static constexpr int32 HookOrder = 10;

	FBSPvpEvent& Say(EBSPvpEventType Type, int32 Slot, const FString& Item);
	AActor* Struck(uint64 Target) const;

	ABSPvpDirector* Owner;
	TUniquePtr<FBSPvpItems> Items;
	TArray<TUniquePtr<FHook>> Hooks;
	TMap<uint64, TWeakObjectPtr<AActor>> Targets;
	TMap<int32, float> Speeds;
	TMap<int32, float> Dashes;
	/** Emplacements dont les stats ont changé : posées en fin de pas, jamais au milieu d'un coup. */
	TArray<int32> Stale;
	TArray<FBSPvpEvent> Said;
};
