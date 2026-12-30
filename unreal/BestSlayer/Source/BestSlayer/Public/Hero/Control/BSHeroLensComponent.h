#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Hero/Control/BSHeroShot.h"
#include "BSHeroLensComponent.generated.h"

class ACameraActor;
class ACharacter;
class APlayerCameraManager;
class APlayerController;
class UBSHeroEntranceComponent;
class UBSHeroLensGuard;
class UCameraComponent;
class UPostProcessComponent;
class UPrimitiveComponent;
class USpringArmComponent;

/** Option « Plans cinématiques » (Options > Jeu). */
UENUM(BlueprintType)
enum class EBSHeroShotChoice : uint8 { Full, Reduced, Off };

/**
 * Dernier mot sur l'image du joueur local, une fois le bras à ressort posé : la secousse ne pousse jamais l'objectif dans
 * un mur, et les plans des mises en scène (arrivée, mort, réapparition, relève) prennent l'image avec leur propre caméra
 * puis la rendent par un raccord exact (sequence_camera.gd, ADR-0017). Étalonnage désaturé pendant la mort.
 * Suit tout seul UBSHeroEntranceComponent, posé sur le même héros.
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroLensComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSHeroLensComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Plans") EBSHeroShotChoice Shots = EBSHeroShotChoice::Full;

	/** Vrai quand un plan tient l'image : le volant n'a pas à jouer son propre plan de mort. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Plans") bool IsShotActive() const { return Sequence.IsActive(); }
	/** Rend l'image tout de suite (fin de partie, retour à l'accueil). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Plans") void CancelShot();

	/** Position demandée (cm, secousses comprises) ramenée hors du décor ; appelée par UBSHeroLensGuard, une fois par image. */
	FVector KeepClear(const FVector& Wanted, float Dt);

	/** Largeur sur hauteur de l'écran du joueur ; 16/9 sans écran. */
	static float ScreenAspect(const APlayerController* Player);
	/** Champs de vision en degrés : les données sont verticales, Unreal est horizontal. */
	static float VerticalFov(float HorizontalDeg, float Aspect);
	static float HorizontalFov(float VerticalDeg, float Aspect);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	friend struct FBSHeroLensProbe; // test : un plan coupé par l'entrée d'un boss
	APlayerController* LocalPlayer() const;
	void HandlePhase(EBSHeroPhase Phase);
	FBSHeroShotInput Read(const APlayerController& Player) const;
	/** Image de la caméra de jeu, secousse comprise. */
	FBSHeroShotView GameView(const APlayerController& Player) const;
	void TickShot(float DeltaTime, APlayerController& Viewer);
	/** Distance (m) au premier décor entre deux points (m) ; négative : rien. */
	float TraceDecor(const FVector& FromM, const FVector& ToM) const;
	/** La vue est la nôtre ou celle du héros : ni entrée de boss, ni écran de fin. */
	bool MayTakeView(const APlayerController& Player) const;
	void GiveBack();
	/** Part de Way (cm) que l'objectif peut parcourir depuis Rest sans entrer dans le décor. */
	float ClearPart(const FVector& Rest, const FVector& Way) const;
	void SeatGuard(APlayerController& Player);
	void RemoveGuard();
	void ShowGrade();
	/**
	 * Corps (ennemi, allié, boss) traversés par l'objectif : retirés de la vue de ce joueur seulement, ombre gardée. Le corps et
	 * ce qui y est accroché, jamais un effet : une zone de dégâts reste visible. Refait à chaque image.
	 */
	void ClearBodies(APlayerController* Player, const FVector& LensAt);
	/** Nombre d'alliés dans la partie, et le plus proche encore debout. */
	int32 FindAlly(FVector& OutAtM, bool& bOutFound) const;

	FBSHeroSequenceCamera Sequence;
	/** Dernière image montrée, pour reconnaître une coupe franche. */
	FBSHeroShotView LastShown;
	bool bShownBefore = false;
	/** Image rendue de force (fin de partie) : l'étalonnage de mort s'efface aussi, jusqu'au prochain retour en vie. */
	bool bGradeMuted = false;
	/** Termes de la caméra de jeu, repris par les plans qui ne disent pas tout. */
	FBSHeroShotValues GameValues;
	float ProbeRadiusM = 0.25f;
	/** Fraction de la secousse permise par le décor ; se rouvre en douceur. */
	float LensPart = 1.f;
	/** Part des secousses gardée ; plus basse pendant un verrouillage de cible. */
	float LensShake = 1.f;

	TWeakObjectPtr<UBSHeroEntranceComponent> Entrance;
	TWeakObjectPtr<USpringArmComponent> Arm;
	TWeakObjectPtr<UCameraComponent> Eye;
	FDelegateHandle PhaseHandle;
	/** Séquence annoncée, prise en compte une fois le bras posé. */
	EBSHeroPhase Asked = EBSHeroPhase::None;
	bool bLoaded = false;
	bool bOwnsView = false;
	TWeakObjectPtr<APlayerController> Watcher;

	TWeakObjectPtr<APlayerCameraManager> Guarded;
	/** Corps retirés de la vue, et leurs morceaux dans la liste de ce joueur (APlayerController::HiddenPrimitiveComponents). */
	TSet<TWeakObjectPtr<ACharacter>> HiddenBodies;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> HiddenParts;
	TWeakObjectPtr<APlayerController> HiddenFor;

	UPROPERTY(Transient) TObjectPtr<UBSHeroLensGuard> Guard;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> ShotCamera;
	UPROPERTY(Transient) TObjectPtr<UPostProcessComponent> DeathGrade;
};
