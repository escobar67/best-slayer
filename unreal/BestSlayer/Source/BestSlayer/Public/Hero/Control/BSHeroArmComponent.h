#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "Presentation/BSArmEase.h"
#include "BSHeroArmComponent.generated.h"

/** Bras de caméra du héros : celui d'Unreal, sans ses sauts devant un pilier (FBSArmEase, presentation.json > camera_arm). */
UCLASS(ClassGroup = (BestSlayer), meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSHeroArmComponent : public USpringArmComponent
{
	GENERATED_BODY()

public:
	/** Décor autour du bras, de Origin à Tip : l'axe, puis les moustaches (m). */
	FBSArmEase::FFan Feel(const FVector& Origin, const FVector& Tip) const;
	/** Combat de boss : pas de côté de l'objectif une fois posé (cm), et temps (s) où un bras raccourci le reste ; 0, 0 : bras du jeu. */
	void SetBossStance(float InAsideCm, float InHoldS) { AsideCm = InAsideCm; BossHoldS = InHoldS; }

protected:
	virtual FVector BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, bool bHitSomething, float DeltaTime) override;

private:
	/** Part libre (0 à 1) du chemin de Origin à Tip. */
	float Reach(const FVector& Origin, const FVector& Tip) const;
	/** Lens, décalé à droite du pas de côté que laisse le décor. */
	FVector StepAside(const FVector& Origin, const FVector& Lens, float DeltaTime);

	/** Lens, écarté des murs de côté et passé au-dessus d'un obstacle bas. Wanted : place voulue sans décor. */
	FVector GiveRoom(const FVector& Origin, const FVector& Wanted, const FVector& Lens, float DeltaTime);
	/** Monte (m) à prévoir pour ce bras. */
	float RiseWanted(const FVector& Origin, const FVector& Wanted, float ArmM) const;

	FBSArmEase Ease;
	FBSArmRoom Room;
	/** Bras au-dessus de l'obstacle (m), à cette image. */
	float HighM = 0.f;
	FBSArmAside Aside;
	float AsideCm = 0.f;
	float BossHoldS = 0.f;
	FVector LastOrigin = FVector::ZeroVector;
	/** Cour : carré que l'objectif ne quitte pas (cm), cherché une fois par seconde tant que l'arène n'est pas là. */
	FVector RoomCenter = FVector::ZeroVector;
	double RoomHalf = 0.0;
	bool bRoomKnown = false;
	float RoomLookS = 0.f;
	/** Objectif jamais au ras du sol (presentation.json > camera_arm > lens_floor_m). */
	FVector Lift(const FVector& Lens) const;
	FVector KeepIn(const FVector& Origin, const FVector& Lens, float DeltaTime);
};
