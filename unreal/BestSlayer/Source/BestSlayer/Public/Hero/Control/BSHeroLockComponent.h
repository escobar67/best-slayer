#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Core/BSSettingsModel.h"
#include "Hero/Control/BSHeroKitPort.h"
#include "Hero/Control/BSHeroLock.h"
#include "BSHeroLockComponent.generated.h"

class APlayerController;
class UBSLockMarkWidget;
class USpringArmComponent;

/**
 * Verrouillage de cible du joueur de cette machine (G10) : lit la touche, cherche les cibles, tourne le regard, pose le
 * repère. Rien ne part sur le réseau de plus que la visée habituelle ; un allié ou un bot n'en a pas. Posé par BSHeroControl::Seat.
 *
 * Dans le contrôleur, avant de résoudre la visée :
 *   if (!Lock->TakeLook(YawDeg, PitchDeg)) { AddLook(YawDeg, PitchDeg); }   // souris
 *   Lock->Drive(*this, StickLook, LookScale, bCanAct, DeltaTime);
 */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroLockComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Une cible est tenue : le stick ne tourne plus la caméra, il en change. */
	bool IsLocked() const { return Lock.IsOn(); }
	/** Cible tenue ; nulle sans verrouillage. */
	const AActor* GetTarget() const { return Lock.IsOn() ? Held.Get() : nullptr; }
	/** Geste de souris (degrés de l'image) ; vrai s'il est pris par le verrouillage. */
	bool TakeLook(float YawDeg, float PitchDeg);
	/** À chaque image, après les entrées et avant SolveAim. bCanAct : ni menu, ni cartes, ni pause ; Scale : sensibilité et sens choisis. */
	void Drive(APlayerController& Player, const FVector2D& Stick, const FBSLookScale& Scale, bool bCanAct, float Dt);
	void Release();

	/** Point visé par les coups quand la cible est près du centre de l'image ; faux contre un joueur ou sans l'aide à la visée. */
	bool AimPoint(const FVector& From, const FVector& Axis, FVector& OutAt) const;
	/** Part des secousses de caméra gardée : la cible reste lisible. */
	float ShakeShare() const { return Lock.IsOn() ? Config.ShakeShare : 1.f; }
	/** Place, demi-hauteur (cm), âge de la prise (s) et fermeté du repère ; faux : rien à dessiner. */
	bool GetMark(FVector& OutAt, float& OutHalfCm, float& OutAgeS, float& OutGrip) const;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Cibles possibles ; bAll faux : seulement celle qu'on tient (les autres n'intéressent pas cette image). */
	void Gather(const FVector& Eye, bool bAll);
	/** Tout ce que ce joueur peut frapper dans la portée, mannequins compris. */
	TArray<AActor*> Reachable() const;
	void SeatMark(APlayerController& Player);
	void Announce(FBSHeroLock::EEvent Event);

	FBSHeroKitPort Kit;
	FBSHeroLockConfig Config;
	FBSHeroLock Lock;
	FVector2D Mouse = FVector2D::ZeroVector;
	TArray<FBSLockFoe> Foes;
	TWeakObjectPtr<AActor> Held;
	TWeakObjectPtr<USpringArmComponent> Arm;
	UPROPERTY(Transient) TObjectPtr<UBSLockMarkWidget> Mark;
	float AgeS = 0.f;
	bool bRival = false;
};
