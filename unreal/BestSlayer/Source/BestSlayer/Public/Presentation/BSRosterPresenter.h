#pragma once

#include "CoreMinimal.h"
#include "Animation/BSRosterAnimator.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Templates/UniquePtr.h"
#include "UObject/Object.h"
#include "BSRosterPresenter.generated.h"

class AActor;
class UBSModelPresenter;
class UStaticMeshComponent;

/**
 * Sévère, Demain-9 et Brèche à l'écran : écoute les événements publics de leur kit et choisit leurs clips par
 * FBSRosterAnimator (roster_animator.gd), pose la hauteur du corps (lévitation, ultime) et montre leurs accessoires
 * (éclats de Sévère, remparts de Brèche). Créé et avancé par UBSModelPresenter. Ne décide rien du gameplay.
 */
UCLASS()
class BESTSLAYER_API UBSRosterPresenter : public UObject
{
	GENERATED_BODY()

public:
	/** Vrai si l'acteur porte le kit d'un des trois héros. */
	static bool Drives(const AActor* Actor);

	void Start(UBSModelPresenter& InPresenter);
	void Stop();
	/** Une image, après le gameplay. */
	void Advance(float Dt);
	/** Accessoires seuls (l'arme suit la main) : le corps est tenu par une mise en scène. */
	void TickProps();
	/** Vrai si les vrais modèles des accessoires sont à l'écran (sinon : formes simples d'UBSMatchBody). */
	bool ShowsProps() const { return Props.Num() > 0; }

private:
	TWeakObjectPtr<UBSModelPresenter> Presenter;
	TWeakObjectPtr<UBSSevereKitComponent> Severe;
	TWeakObjectPtr<UBSDemain9KitComponent> Demain9;
	TWeakObjectPtr<UBSBrecheComponent> Breche;
	TUniquePtr<FBSRosterAnimator> Animator;
	FBSRosterCastLift Lift;
	bool bDeathShown = false;

	/** Pièces montrées ; Sévère : une par éclat visible, réemployées, deux formes en alternance. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Props;
	TArray<FString> PropPaths;
	/** Remparts de Brèche : part de l'élan suivie, et part tenue (0 en vol) de chaque côté. */
	float PropCarry = 0.f;
	float PropHeld[2] = {1.f, 1.f};
	/** Brèche : secondes pendant lesquelles ses remparts s'écartent pour laisser voir les poings, et leur ouverture (0 à 1). */
	float PropOpenS = 0.f;
	float PropOpen = 0.f;
	/** Ultime de Brèche : les remparts montent avec les poings (secondes restantes, part levée), puis se plantent avec eux. */
	float PropRaiseS = 0.f;
	float PropSlamS = 0.f;
	float PropRaise = 0.f;
	/** Chute des croissants de Sévère à sa mort : 0 en l'air, 1 au sol. */
	float ShardFall = 0.f;

	bool IsBodyFrozen() const;
	bool IsBodyDead() const;
	bool IsBodyCharging() const;
	/** Phases (ticks) du coup lancé → armement et durée (s). */
	void Swing(int32 Step, bool bPause, const TArray<int32>& Phases);
	void Flush();
	void Hurt(AActor* Attacker, const FVector& PushWorld, float KnockbackMS);
	void Struck(AActor* Target, const FVector& Direction, bool bHeavy, bool bArea, FName Tag) const;
	void LoadProps(FName ModelId);
	UStaticMeshComponent* AddProp(const FString& Path);
	void PlaceProp(int32 Index, const FVector& Center, const FRotator& Facing, float Scale);

	UFUNCTION()
	void HandleSevere(const FBSSevereEventInfo& SevereEvent);
	UFUNCTION()
	void HandleDemain9(const FBSDemain9EventInfo& DemainEvent);
	void HandleBreche(const FBSBrecheEventInfo& BrecheEvent);
	UFUNCTION()
	void HandleHurt(const FBSHeroHurtInfo& HurtInfo);
	UFUNCTION()
	void HandleBrecheHurt(const FBSBrecheHurtInfo& HurtInfo);
	UFUNCTION()
	void HandleSevereHit(const FBSRosterHitInfo& HitInfo);
	UFUNCTION()
	void HandleDemain9Hit(const FBSDemain9HitInfo& HitInfo);
	void HandleBrecheHit(const FBSBrecheHitInfo& HitInfo);
};
