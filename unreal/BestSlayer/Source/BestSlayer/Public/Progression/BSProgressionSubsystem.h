#pragma once

#include "CoreMinimal.h"
#include "Progression/BSRunProgression.h"
#include "Subsystems/WorldSubsystem.h"
#include "UI/Hud/BSRunOfferReserve.h"
#include "UI/BSOfferModels.h"
#include "Waves/BSWaveDirector.h"
#include "BSProgressionSubsystem.generated.h"

class ABSEnemyBase;
class ABSGroundPickup;
class UBSOfferScreenWidget;
class UMaterialInterface;
struct FBSPickupModel;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBSOnHeroLeveledUp, int32 /*Slot*/, int32 /*Level*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnProgressChanged, int32 /*Slot*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FBSOnItemTaken, int32 /*Slot*/, const FBSItemDef& /*Item*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FBSOnResourceGained, int32 /*Slot*/, const TArray<FBSResourceAmount>& /*Gains*/, int32 /*OverflowXp*/);

/** Ce qu'un ennemi lâche en mourant. */
struct BESTSLAYER_API FBSKillLoot
{
	/** Valeur de la gemme, palier de temps et part de coop compris ; 0 = pas de gemme. */
	int32 Xp = 0;
	bool bElite = false;
	/** Affixe de l'Élite (`currencies.json > sources.elite.by_affix`). */
	FString Affix;
};

struct FBSRunOfferSave;
struct FBSRunSave;

/**
 * Progression dans le moteur : tient la partie (FBSRunProgression), le butin au sol et l'écran des cartes.
 * Inactif tant que personne n'appelle StartSlice ou BeginRun (ou que la console ne passe pas `bs.Progression 1`) :
 * sa présence ne change rien au jeu.
 *
 * Partie courte, un seul appel : `World->GetSubsystem<UBSProgressionSubsystem>()->StartSlice(Seed, Hero, TEXT("fantassin"));`
 * Partie complète (Match/) : BeginRun, RegisterHero pour chaque joueur, WatchDirector, SetEnemyLoot à l'apparition des Élites,
 * DropForBoss, FinishWave, OpenReward, EndRun.
 *
 * Le héros sans stats par nom (Fantassin) en reçoit ici : StatsOf(Slot). Les cartes y posent leurs effets ; à son
 * combat de les lire.
 */
UCLASS()
class BESTSLAYER_API UBSProgressionSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Solo de la partie courte : partie, héros au premier emplacement, vagues du directeur écoutées. Faux si refus. */
	bool StartSlice(int64 Seed, AActor* Hero, const FString& HeroId, FBSHeroStats* KitStats = nullptr);

	/** Nouvelle partie ; faux si les données manquent. Mode : « tranche », « complete »… (mutateurs). */
	bool BeginRun(int64 Seed, const FString& Mode);
	/** Écoute les vagues : butin de chaque ennemi, fin de vague, fin de partie. À appeler après BeginRun (StartSlice le fait). */
	void WatchDirector(ABSWaveDirector* InDirector);
	/** Fin de partie : offres fermées, plus rien n'est crédité. */
	void EndRun();
	bool IsRunning() const { return Run.IsValid() && Run->IsRunning(); }
	/** Règles de la partie ; nullptr avant BeginRun. */
	FBSRunProgression* GetRun() const { return Run.Get(); }
	const FBSProgressionData& GetData() const { return Data; }

	/**
	 * Inscrit un héros, ou rebranche un joueur dont le héros vient d'être recréé (il retrouve tout). KitStats : stats de
	 * son kit, qui doivent vivre autant que l'acteur ; nullptr : le sous-système lui en prépare.
	 */
	bool RegisterHero(int32 Slot, AActor* Hero, const FString& HeroId, FBSHeroStats* KitStats = nullptr);
	void UnregisterHero(int32 Slot);
	/** Stats du joueur ; nullptr s'il n'est pas inscrit ou si son héros a disparu. */
	const FBSHeroStats* StatsOf(int32 Slot) const;
	/** Emplacement du joueur de ce poste : c'est lui qui voit l'écran et entend les ramassages. */
	int32 LocalSlot = 1;

	/** Butin d'un ennemi déjà apparu (Élite, partage de coop). Sans appel : `enemies.json > xp` × palier de temps. */
	void SetEnemyLoot(ABSEnemyBase* Enemy, const FBSKillLoot& Loot);
	/** Lâche gemme et butin individuel au sol. Feet : pieds de la victime (cm). */
	void DropForKill(const FVector& Feet, const FBSKillLoot& Loot, int32 Wave);
	/** Pose au sol des ressources déjà tirées pour ce joueur, même quand bXpOnly retient le butin ordinaire. */
	void DropLoot(const FVector& Feet, int32 Slot, const TArray<FBSResourceAmount>& Gains);
	/** Lâche seulement l'expérience, attirée aussitôt : un survivant chassé par un boss. */
	void DropXp(const FVector& Feet, int32 Xp);
	/** Premier de deux boss vaincu : son expérience et sa part (`currencies.json > sources.twin`), aussitôt ; la grande récompense attend le second. */
	void DropForTwin(const FVector& Feet, int32 Xp, int32 Wave);
	/** Récompense d'un boss : part aussitôt vers les joueurs. */
	void DropForBoss(const FVector& Feet, int32 Xp, int32 Wave);
	/** Fin de vague : prime éventuelle (bPayPrime), et tout ce qui est au sol vient aux joueurs. */
	void FinishWave(int32 Wave, bool bPayPrime);

	/** Ouvre une récompense (boss, Faille, Autel, Convoi) pour ce joueur. MinRarity vide : épique ou mieux. */
	void OpenReward(int32 Slot, const FString& MinRarity = FString());
	/**
	 * Chute d'un boss : le directeur retient les offres de niveau, puis les rend avec OpenPending. Sans rapport avec le
	 * réglage du joueur (SetOfferReserve), qui garde ses offres même après.
	 */
	bool bHoldLevelOffers = false;
	/** Fin de la chute du boss : ouvre ce qu'elle retenait, sauf si le joueur garde ses offres en réserve. */
	bool OpenPending();
	/**
	 * « Niveaux en réserve » (levelup_ui.gd, option offer_reserve) : niveaux et récompenses attendent OpenReserve au lieu
	 * de figer la mêlée. Éteint tant que le HUD de la partie, qui a la touche et le repère, ne l'a pas allumé.
	 */
	void SetOfferReserve(bool bOn);
	/** Le joueur ouvre sa réserve (touche `open_offer`, ou mort du héros) ; faux si rien n'attend ou si un boss tombe. */
	bool OpenReserve();
	/** Offres en réserve (« OFFRE ×N »). */
	int32 PendingCount() const;
	/** Parmi elles, les récompenses de boss. */
	int32 PendingBossCount() const;
	/** Relances d'offres de niveau qu'il reste au joueur local ; −1 hors partie. */
	int32 RerollsLeft() const;
	/** Relance l'offre affichée ; faux si refus (plus de relance). */
	bool RerollShownOffer();
	/** « avant → après » de la carte Index de l'offre affichée. */
	TArray<FBSStatDelta> PreviewShownCard(int32 Index) const;
	/** Carte Index de l'offre affichée ; nullptr hors offre. */
	const FBSItemDef* ShownCard(int32 Index) const;
	/** Relances possibles sur l'offre affichée ; −1 sans offre. */
	int32 ShownRerolls() const;
	/** Héros d'un joueur ; nullptr s'il n'est pas inscrit ou a disparu. */
	AActor* HeroOf(int32 Slot) const;
	/**
	 * Partie suspendue : crédite tout ce qui est au sol, sans son ni écran. Les offres gagnées attendent (bHeld) :
	 * FillSave les garde, OpenPending les rouvre si la suspension échoue.
	 */
	void CollectAll();
	/** Part de la progression : niveau, objets, bourse, tirages, offres pas encore prises. */
	void FillSave(FBSRunSave& Out) const;
	/** Reprise, juste après BeginRun et RegisterHero : rejoue les objets sans son. Les offres gardées : ReopenOffers. */
	bool Resume(const FBSRunSave& Save);
	void ReopenOffers(const TArray<FBSRunOfferSave>& Kept);
	/** Objets rejoués par une reprise : rien à annoncer au joueur. */
	bool IsReplaying() const { return bQuiet; }
	/** Une offre est à l'écran : on ne suspend pas une partie au milieu d'un choix. */
	bool HasShownOffer() const { return ShownOffer > 0; }
	/** Écran à utiliser ; sinon celui du HUD de combat est trouvé tout seul. */
	void BindOfferScreen(UBSOfferScreenWidget* InScreen);
	/** Sans écran : la première carte est prise aussitôt (partie de contrôle, serveur sans affichage). */
	bool bAutoPick = false;
	/** Seules les gemmes d'XP tombent, ni or ni matériaux : le mode les partage lui-même (DropLoot). À poser avant BeginRun. */
	bool bXpOnly = false;
	/** Cartes et mutateurs que le joueur n'a pas encore ouverts au Foyer. À poser avant BeginRun ; vides : tout sort. */
	TArray<FString> LockedCards;
	TArray<FString> LockedMutators;

	FBSOnHeroLeveledUp OnLeveledUp;
	/** XP ou niveau changés. */
	FBSOnProgressChanged OnXpChanged;
	FBSOnProgressChanged OnWalletChanged;
	FBSOnItemTaken OnItemTaken;
	FBSOnResourceGained OnResourceGained;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FHeroEntry
	{
		int32 Slot = 0;
		TWeakObjectPtr<AActor> Actor;
		/** Stats préparées ici quand le kit n'en a pas. */
		TUniquePtr<FBSHeroStats> OwnStats;
	};
	/** Offre annoncée à l'écran et pas encore prise. */
	struct FQueuedOffer
	{
		EBSOfferKind Kind = EBSOfferKind::Level;
		int32 Level = 0;
		/** Rareté minimale demandée ; vide : celle du type d'offre. */
		FString MinRarity;
		/** Tirée d'avance (coop) ; −1 : tirée à l'ouverture (solo). */
		int32 OfferId = -1;
		/** Déjà annoncée à l'écran actuel. */
		bool bSent = false;
		/** En réserve : attend OpenPending. */
		bool bHeld = false;
	};

	bool LoadData();
	void BindRunEvents();
	void TryConsoleStart();
	ABSWaveDirector* FindDirector() const;
	void WatchEnemy(ABSEnemyBase* Enemy);
	void HandleActorSpawned(AActor* Actor);
	UFUNCTION() void HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero);
	UFUNCTION() void HandleMatchPhase(EBSMatchPhase NewPhase, int32 WaveNumber);
	UFUNCTION() void HandleHeroEndPlay(AActor* Actor, EEndPlayReason::Type Reason);

	FHeroEntry* FindHero(int32 Slot);
	static bool IsAlive(const AActor* Hero);
	/** Point visé par le butin : 90 cm au-dessus des pieds. */
	static FVector ChestOf(const AActor* Hero);
	void TickPickups(float Dt);
	void SpawnGem(const FVector& Feet, int32 Xp, bool bPull);
	void SpawnLoot(const FVector& Feet, int32 Slot, const TArray<FBSResourceAmount>& Gains, bool bPull);
	ABSGroundPickup* SpawnPickup(const FVector& At);
	void Collect(ABSGroundPickup* Pickup);
	void PlayCollectSound(const ABSGroundPickup& Pickup) const;
	/** Matériau partagé par couleur : facettes lumineuses, ou corps opaque. */
	UMaterialInterface* Paint(const FBSPickupModel& Model, bool bLit);
	void ClearPickups();
	/** Avance l'image du butin crédité jusqu'au héros : son et éclat à l'arrivée. */
	void TickGhosts(float Dt, int32& Trails);
	/** Une gemme du joueur, déjà comptée, vole encore vers lui. */
	bool AwaitsGem() const;

	void QueueOffer(int32 Slot, EBSOfferKind Kind, int32 Level, const FString& MinRarity = FString());
	void FindScreen();
	void SendQueued();
	void HandleCardsNeeded(EBSOfferKind Kind, int32 Level);
	UFUNCTION() void HandleCardChosen(const FString& CardId, int32 Index);

	FBSProgressionData Data;
	bool bDataLoaded = false;
	/** Rareté → son de prise d'une carte (`loot_items.json > pickup_fx.<rareté>.sound`). */
	TMap<FString, FString> TakeSounds;
	TUniquePtr<FBSRunProgression> Run;
	TArray<FHeroEntry> Heroes;
	TMap<TWeakObjectPtr<ABSEnemyBase>, FBSKillLoot> EnemyLoot;
	/** Vagues écoutées (partie courte) : ennemis et phases branchés tout seuls. */
	TWeakObjectPtr<ABSWaveDirector> Director;
	EBSMatchPhase LastPhase = EBSMatchPhase::Prep;
	/** La console n'ouvre qu'une partie par carte chargée. */
	bool bConsoleTried = false;
	FDelegateHandle SpawnHandle;
	/** Durée de la partie, pauses exclues (paliers de valeur des gemmes). */
	double PlayedS = 0.0;

	UPROPERTY(Transient) TArray<TObjectPtr<ABSGroundPickup>> Pickups;
	/** Butin déjà crédité dont l'image finit son vol : ne compte plus pour les règles. */
	UPROPERTY(Transient) TArray<TObjectPtr<ABSGroundPickup>> Ghosts;
	/** Le butin posé en ce moment vient d'un boss. */
	bool bBossDrop = false;
	/** Temps restant avant qu'un nouvel éclat de ramassage soit permis. */
	float FlashIn = 0.f;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UMaterialInterface>> Paints;

	TWeakObjectPtr<UBSOfferScreenWidget> Screen;
	FDelegateHandle CardsNeededHandle;
	TArray<FQueuedOffer> Queued;
	FBSRunOfferReserve Reserve;
	void ReleaseHeld();
	/** Offre affichée ; −1 sans offre. */
	int32 ShownOffer = -1;
	bool bQuiet = false;
};
