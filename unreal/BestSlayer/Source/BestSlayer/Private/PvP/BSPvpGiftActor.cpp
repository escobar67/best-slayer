#include "PvP/BSPvpGiftActor.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "PvP/BSPvpEffects.h"

ABSPvpGift::ABSPvpGift()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void ABSPvpGift::Lay(int32 InGiftId, const FLinearColor& Ribbon, float Scale)
{
	GiftId = InGiftId;
	Look.Ribbon = Ribbon;
	Look.Scale = Scale;
	SparkLamp = ABSPvpEffects::AddLamp(*this, FLinearColor::FromSRGBColor(FColor(255, 138, 31)), 2.4f);
	TagLamp = ABSPvpEffects::AddLamp(*this, BSPvpFx::Burnt(Ribbon), 3.f);
	TagLamp->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	Effects = ABSPvpEffects::Ensure(*GetWorld());
	if (ABSPvpEffects* Fx = Effects.Get())
	{
		Fx->Glow(TagLamp, 0.8f);
		Fx->SetLayer(this, [this](const FVector& Eye, float, FBSVfxMesh& Solid, FBSVfxMesh& Glow, FBSVfxMesh&)
		{
			BSPvpFx::Gift(Solid, Glow, Eye, FBSPvpFrame::Upright(GetActorLocation(), GetActorRotation().Yaw), Look);
		});
	}
}

void ABSPvpGift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Look.Time += DeltaSeconds;
	const ABSPvpEffects* Fx = Effects.Get();
	if (!Fx || !SparkLamp)
	{
		return;
	}
	const FBSPvpFrame Feet = FBSPvpFrame::Upright(GetActorLocation(), GetActorRotation().Yaw);
	SparkLamp->SetWorldLocation(BSPvpFx::GiftSpark(Feet, Look));
	// La braise bat plus vite quand la mèche raccourcit
	const float Rate = FMath::Lerp(2.f, 11.f, 1.f - FMath::Clamp(Look.Fuse, 0.f, 1.f));
	Fx->Glow(SparkLamp, 0.6f + 1.4f * (0.5f + 0.5f * FMath::Sin(Look.Time * Rate * PI)));
}
