#include "UI/Hud/BSFoeBarsSight.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"

namespace BSFoeBarsSightDetail
{
	/** Au-delà, un ennemi ordinaire puis une Élite ne sont plus une menace à lire (m). */
	constexpr float FarM = 32.f;
	constexpr float EliteFarM = 48.f;
	/** Distance où la barre a sa pleine taille (m), et plus petite échelle. */
	constexpr float NearM = 9.f;
	constexpr float Smallest = 0.45f;
	/** Écart entre la tête et la barre (cm). */
	constexpr float LiftCm = 28.f;
}

FBSFoeBarsSight::FBSFoeBarsSight(const APlayerController* Player, float Width) : Eye(Player), W(Width)
{
	const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
	if (!Camera) { return; }
	From = Camera->GetCameraLocation();
	Look = Camera->GetCameraRotation();
	TanHalf = FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
	const APawn* Body = Player->GetPawn();
	const UBSHeroLockComponent* Hold = Body ? Body->FindComponentByClass<UBSHeroLockComponent>() : nullptr;
	Locked = Hold ? Hold->GetTarget() : nullptr;
	bValid = true;
}

FVector FBSFoeBarsSight::Above(const ABSEnemyBase& Foe)
{
	return Foe.GetActorLocation() + FVector(0.f, 0.f, Foe.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + BSFoeBarsSightDetail::LiftCm);
}

bool FBSFoeBarsSight::Read(const ABSEnemyBase& Foe, bool bElite, FBSRunHudFoe& Out) const
{
	using namespace BSFoeBarsSightDetail;
	// Hors d'atteinte (Fissureur sous terre, apparition) : une barre trahirait sa place
	if (!bValid || Foe.IsDead() || Foe.GetMaxHealth() <= 0.f || !Foe.CanReceiveHeroHit()) { return false; }
	const FVector Local = Look.UnrotateVector(Above(Foe) - From);
	const float AwayM = static_cast<float>(Local.Size()) / 100.f;
	if (Local.X < 50.0 || AwayM > (bElite ? EliteFarM : FarM)) { return false; }
	const float PerCm = W * 0.5f / (static_cast<float>(Local.X) * TanHalf);
	Out.X = W * 0.5f + static_cast<float>(Local.Y) * PerCm;
	Out.Y = IBSMenuCanvas::Height * 0.5f - static_cast<float>(Local.Z) * PerCm;
	if (Out.X < 0.f || Out.X > W || Out.Y < 0.f || Out.Y > IBSMenuCanvas::Height) { return false; }
	const UCapsuleComponent* Hull = Foe.GetCapsuleComponent();
	Out.Key = Foe.GetUniqueID();
	Out.Health = FMath::Clamp(Foe.GetHealth() / Foe.GetMaxHealth(), 0.f, 1.f);
	Out.Near = FMath::Clamp(NearM / FMath::Max(AwayM, 0.1f), Smallest, 1.f);
	Out.BodyW = 2.f * Hull->GetScaledCapsuleRadius() * PerCm;
	Out.BodyH = (2.f * Hull->GetScaledCapsuleHalfHeight() + LiftCm) * PerCm;
	Out.bElite = bElite;
	Out.bWindup = Foe.IsWindingUp();
	Out.bLocked = Locked == &Foe;
	return true;
}

bool FBSFoeBarsSight::Read(ABSEnemyBase& Foe, FBSRunHudFoe& Out) const
{
	const UBSEliteComponent* Elite = Foe.FindComponentByClass<UBSEliteComponent>();
	const bool bElite = Elite && Elite->IsPromoted();
	if (bElite)
	{
		// Son étiquette passe dans le HUD : jamais cachée par le décor, toujours à la bonne taille
		if (UTextRenderComponent* Old = Foe.FindComponentByClass<UTextRenderComponent>(); Old && Old->IsVisible()) { Old->SetVisibility(false); }
	}
	if (!Read(static_cast<const ABSEnemyBase&>(Foe), bElite, Out)) { return false; }
	if (bElite)
	{
		const FColor Tone = Elite->GetAffixColor().ToFColorSRGB();
		Out.Title = Elite->GetLabel();
		Out.Tint = FBSMenuColor{static_cast<float>(Tone.R) / 255.f, static_cast<float>(Tone.G) / 255.f, static_cast<float>(Tone.B) / 255.f, 1.f};
	}
	return true;
}

FBSMenuRect FBSFoeBarsSight::Hero(const ACharacter& Me, float TallM, float WideM) const
{
	const FVector Mid = Look.UnrotateVector(Me.GetActorLocation() + FVector(0.f, 0.f, TallM * 50.f - Me.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) - From);
	if (!bValid || Mid.X <= 50.0) { return FBSMenuRect{}; }
	const float PerCm = W * 0.5f / (static_cast<float>(Mid.X) * TanHalf);
	const float HeroW = WideM * 100.f * PerCm;
	const float HeroH = TallM * 100.f * PerCm;
	return FBSMenuRect{W * 0.5f + static_cast<float>(Mid.Y) * PerCm - HeroW * 0.5f, IBSMenuCanvas::Height * 0.5f - static_cast<float>(Mid.Z) * PerCm - HeroH * 0.5f, HeroW, HeroH};
}

FBSMenuPoint FBSFoeBarsSight::Reticle() const
{
	return FBSMenuPoint{W * 0.5f, IBSMenuCanvas::Height * 0.5f * (1.f + UBSHeroViewComponent::AimScreenDrop(Eye))};
}
