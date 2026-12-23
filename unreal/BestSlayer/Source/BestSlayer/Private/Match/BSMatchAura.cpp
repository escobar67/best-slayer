#include "Match/BSMatchAura.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Match/BSMatchHeroRig.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	const FName MatchAuraKey(TEXT("transformations"));
}

UBSMatchAuraComponent::UBSMatchAuraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

FVector UBSMatchAuraComponent::Feet() const
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	return Hero ? Hero->GetActorLocation() - FVector(0.f, 0.f, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : FVector::ZeroVector;
}

void UBSMatchAuraComponent::Gain(ACharacter& Hero, const FLinearColor& Color, float Scale)
{
	UBSMatchAuraComponent* Self = Hero.FindComponentByClass<UBSMatchAuraComponent>();
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Hero);
	if (!Self)
	{
		Self = NewObject<UBSMatchAuraComponent>(&Hero);
		Self->RegisterComponent();
		Self->Lamp = NewObject<UPointLightComponent>(&Hero);
		Self->Lamp->SetMobility(EComponentMobility::Movable);
		Self->Lamp->SetupAttachment(Hero.GetRootComponent());
		Self->Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Self->Lamp->SetIntensity(0.f);
		Self->Lamp->SetAttenuationRadius(FBSMatchAura::LightRangeCm);
		Self->Lamp->SetCastShadows(false);
		Self->Lamp->RegisterComponent();
		if (Vfx) { Self->CandelaPerEnergy = Vfx->GetConfig().CandelaPerEnergy; }
	}
	Self->Aura.Add(Color);
	Self->Lamp->SetLightColor(Self->Aura.LightColor());
	if (Scale > 0.f && Scale != 1.f && Hero.GetMesh())
	{
		// Les pieds restent au sol : le modèle est posé sur eux
		Hero.GetMesh()->SetRelativeScale3D(Hero.GetMesh()->GetRelativeScale3D() * static_cast<double>(Scale));
	}
	if (!Vfx)
	{
		return;
	}
	const FVector Ground = Self->Feet();
	const FVector Chest = Ground + FVector(0.f, 0.f, 105.f);
	Vfx->Play(Chest, 1.f, [&Ground, &Chest, &Color](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		BSVfxRecipes::ItemStar(Sim, Cfg, Chest, 190.f, Color, 1.4f);
		BSVfxRecipes::ItemBloom(Sim, Cfg, Chest, 150.f, Color);
		BSVfxRecipes::ItemPulse(Sim, Cfg, Ground, Color);
	});
	Vfx->SetOverlay(MatchAuraKey, [Weak = TWeakObjectPtr<UBSMatchAuraComponent>(Self), Ref = Vfx->GetEnergyRef()](const FVector& Eye, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		if (const UBSMatchAuraComponent* Live = Weak.Get()) { Live->Aura.Draw(Glow, Eye, Ref); }
	});
}

void UBSMatchAuraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this)) { Vfx->SetOverlay(MatchAuraKey, ABSVfxWorld::FOverlay()); }
	Super::EndPlay(EndPlayReason);
}

void UBSMatchAuraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
	Aura.Tick(DeltaTime, Feet(), !Rig || !Rig->IsDead());
	if (Lamp)
	{
		Lamp->SetWorldLocation(Feet() + FVector(0.f, 0.f, FBSMatchAura::LightHeightCm));
		Lamp->SetIntensity(Aura.LightEnergy() * CandelaPerEnergy);
	}
}
