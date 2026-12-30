#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Tutorial/BSTrainingStage.h"
#include "Tutorial/BSReboundCoach.h"
#include "Tutorial/BSTutorialModel.h"
#include "Tutorial/BSTutorialScreens.h"
#include "BSTutorialStage.generated.h"

class ABSMatchMarker;
class ABSMenuHubActor;
class ABSMenuHubDummy;
class UDecalComponent;
class USpotLightComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;

/**
 * Terrain du tutoriel (tutorial.gd), posé dans le Parvis des Astres : quatre mannequins, vestiaire, enclume, autel des
 * cartes, Faille, et la zone rouge à esquiver. Suit la liste d'actions (FBSTutorialModel) et l'affiche. Le héros y est
 * protégé et son ultime toujours prêt ; rien n'y est gagné ni enregistré.
 */
UCLASS()
class BESTSLAYER_API ABSTutorialStage : public ABSTrainingStage
{
	GENERATED_BODY()

public:
	ABSTutorialStage();
	/** Parvis où tout se pose ; à donner avant Begin. */
	void SetHub(ABSMenuHubActor* InHub);
	virtual bool Begin(ABSTrainingController& InPlayer) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnInteract() override;
	virtual void OnScreenEvent(const FBSMenuEvent& Event) override;
	const FBSTutorialModel& GetModel() const { return Model; }

private:
	struct FTarget
	{
		TWeakObjectPtr<ABSMenuHubDummy> Dummy;
		FVector2D At = FVector2D::ZeroVector;
		FBSMenuDummyMeter Meter;
		/** Heure du dernier coup, sur l'horloge de l'affichage. */
		float LastAt = -100.f;
	};
	/** Lumière qui respire (braises, cartes). */
	struct FGlowLamp
	{
		TWeakObjectPtr<UPointLightComponent> Lamp;
		float Candela = 0.f;
		float Phase = 0.f;
		bool bFire = false;
	};
	struct FCard
	{
		TWeakObjectPtr<USceneComponent> Pivot;
		FString Id;
		FVector Rest = FVector::ZeroVector;
	};

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Tutoriel") TObjectPtr<USceneComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Tutoriel") TObjectPtr<UDecalComponent> Zone;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ZoneInk;
	/** Sans la matière des zones : une nappe de lumière rouge à la taille de la zone. */
	UPROPERTY(Transient) TObjectPtr<USpotLightComponent> ZoneLight;
	TWeakObjectPtr<ABSMenuHubActor> Hub;

	FBSTutorialConfig Config;
	FBSTutorialModel Model;
	FBSTutorialDrill Drill;
	TSharedPtr<FBSTutorialOverlay> Overlay;
	TArray<FBSMenuStation> Stations;
	TArray<FTarget> Targets;
	TArray<FGlowLamp> Lamps;
	TArray<FCard> Cards;
	TArray<FBSMenuPicked> Samples;
	/** Carte prise à l'autel : elle s'envole, puis une autre reprend sa place. */
	int32 TakenCard = -1;
	float TakenAge = 0.f;
	int32 NearStation = -1;
	float Clock = 0.f;
	FDelegateHandle BrecheMoves;
	FDelegateHandle FantassinMoves;
	/** Enchaînements du Fantassin, nommés sur les mannequins. */
	FBSTutorialMoves Links;
	/** Fantassin : technique dont la touche ouvrira la suite. */
	FString Opening;
	FBSReboundCoach Coach;
	/** Panneau de la Faille ouvert : l'étape se valide à sa fermeture, pour que la réussite se voie. */
	bool bRiftPanel = false;
	bool bCardTaken = false;
	/** L'écran de fin a été montré. */
	bool bEndShown = false;
	/** Rouge de la zone, tel que ce joueur le voit. */
	FBSMenuColor ZoneTint = FBSMenuColor::Hex(0xE0331F);

	FVector DrillFeet = FVector::ZeroVector;
	/** Dernière image du héros, pour compter les gestes. */
	bool bSeen = false;
	FVector LastFeet = FVector::ZeroVector;
	bool bWasFalling = false;
	float LastDash = 0.f;
	float LastSkill = 0.f;
	float LastUltimate = 0.f;

	void Record(const FString& EventId, float Amount = 1.f);
	/** Un coup du combo part : le dernier, vers un mannequin proche, valide l'étape du combo quand elle est demandée. */
	void NoteSwing(int32 Step, bool bFinisher);
	void HandleStruck(int32 Damage, const FString& Tag, int32 Index);
	void WatchHero(float Dt);
	void BindCombos();
	virtual void OnSettings() override;
	void ShowCombo(const FString& Kind);
	UFUNCTION() void HandleSevereMove(const FBSSevereEventInfo& Event);
	UFUNCTION() void HandleDemain9Move(const FBSDemain9EventInfo& Event);
	void StepDrill(float Dt);
	void Strike();
	void ReadScreen();
	/** Point du parvis (m, repère de Godot) vers la base 1080p ; faux derrière la caméra. */
	bool Project(const FVector& World, FBSMenuPoint& Out) const;
	void PlaceGuide();
	void BuildForge();
	void BuildAltar(const FBSFlatJson& Loot);
	void AddLamp(const FVector& At, const FLinearColor& Color, float Energy, float RangeM, bool bFire);
	void AddBlock(const FVector& Center, const FVector& Size);
	void TickDecor(float Dt);
	FVector PointAt(const FVector2D& Plan, float UpM) const;
};

/**
 * Mode de jeu du tutoriel, avec n'importe lequel des quatre héros. La carte ouverte sert de ciel, le parvis est posé loin
 * de l'arène. Pour le lancer :
 *   L_Fonderie?game=/Script/BestSlayer.BSTutorialGameMode?BSHero=severe
 */
UCLASS()
class BESTSLAYER_API ABSTutorialGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSTutorialGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void StartPlay() override;

	/** Adresse du tutoriel pour un héros, à donner à OpenLevel. */
	static FString Address(const FString& Hero);

private:
	FString HeroId = TEXT("severe");
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubActor> HubActor;
	ABSMenuHubActor* EnsureHub();
};
