#pragma once

#include "Bosses/BSBossAdaptive.h"
#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Subsystems/WorldSubsystem.h"
#include "BSBossObserver.generated.h"

/** Un boss contre une habitude pour la première fois : sa réplique, à montrer à ce joueur seulement. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FBSOnHabitAnnounced, int32 /*Slot*/, const FString& /*BossName*/, const FString& /*Line*/);

/**
 * Mémoire des esquives de la partie, commune à tous ses boss (`src/gameplay/bosses/boss_observer.gd`). Le directeur de
 * la partie l'ouvre, y inscrit les héros, y compte leurs esquives et y fait avancer le temps ; les boss y lisent leurs
 * profils. Fermée (partie courte, essai d'un boss seul) : aucun profil, le boss reste scripté pur.
 */
UCLASS()
class BESTSLAYER_API UBSBossObserver : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** L'observateur du monde de Context ; nul hors d'une partie. */
	static UBSBossObserver* Of(const UObject* Context);

	/** Nouvelle partie : tout est oublié. BossesJson : `bosses.json` aplati. */
	void Begin(const FBSFlatJson& BossesJson);
	void RegisterHero(int32 Slot, AActor* Hero);
	/** Emplacement du héros ; 0 s'il n'est pas inscrit. */
	int32 SlotOf(const AActor* Hero) const;
	/** Esquive de ce joueur : direction tenue, vue depuis sa caméra (X = droite, Y = arrière). */
	void RecordDodge(int32 Slot, const FVector2D& Move) { Model.RecordDodge(Slot, Move); }
	void Advance(double Seconds) { Model.Advance(Seconds); }
	/** Partie suspendue : ce que les boss ont retenu, et sa reprise (après Begin). */
	FBSBossMemorySave MakeSave() const { return Model.MakeSave(); }
	void Restore(const FBSBossMemorySave& Save) { Model.Restore(Save); }

	/** Profils du moment, par emplacement : le boss les fige à son apparition et à chaque phase. */
	TMap<int32, TArray<FBSBossHabit>> Profiles() const;
	/** Contres déclarés pour ce boss. */
	FBSBossCounters CountersOf(FName BossId) const;
	/** Annonce le contre d'une habitude, une seule fois par joueur et par partie. */
	void Announce(int32 Slot, EBSDodgeHabit Habit, FName BossId, const FString& BossName);

	FBSOnHabitAnnounced OnHabitAnnounced;

private:
	struct FSeat
	{
		int32 Slot = 0;
		TWeakObjectPtr<AActor> Hero;
	};
	FBSBossAdaptive Model;
	TArray<FSeat> Seats;
	/** Contres et répliques seulement. */
	FBSFlatJson Json;
};
