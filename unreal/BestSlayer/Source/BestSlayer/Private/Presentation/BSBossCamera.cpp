#include "Presentation/BSBossCamera.h"

#include "Bosses/BSBossBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/BSSettingsSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hero/Control/BSHeroArmComponent.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Presentation/BSBossExecutionStage.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	/** Un autre boss ne prend l'image que s'il est nettement plus près : deux boss à égale distance ne se la disputent pas. */
	constexpr double BossCameraSwitch = 0.75;
	/** Image relevée d'au moins cela (degrés) : un bras qui va et vient la ferait pomper, il reste donc court un moment. */
	constexpr float BossCameraRaisedDeg = 1.f;
	/** Un boss abattu garde l'image ce temps-là (s) : sa chute se voit entière, tête comprise, jusqu'au plan de fin. */
	constexpr float BossCameraFallS = 4.f;
	/** Sa hauteur suit sa chute : au bout de ce temps (s), l'image ne vise plus que cette part de sa taille. */
	constexpr float BossCameraDropS = 1.8f;
	constexpr float BossCameraDownShare = 0.3f;
}

const ABSBossBase* FBSBossCamera::Choose(const ACharacter& Hero, double RangeCm)
{
	const ABSBossBase* Best = nullptr;
	double Nearest = 0.0;
	for (TActorIterator<ABSBossBase> It(Hero.GetWorld()); It; ++It)
	{
		const double Away = FVector::Dist(It->GetActorLocation(), Hero.GetActorLocation());
		if (It->IsDead() || It->GetBossState() == EBSBossState::Intro || Away > RangeCm) { continue; }
		const double Weighed = Kept == *It ? Away * BossCameraSwitch : Away;
		if (!Best || Weighed < Nearest)
		{
			Best = *It;
			Nearest = Weighed;
		}
	}
	return Best;
}

void FBSBossCamera::Update(const ACharacter& Hero, USpringArmComponent& Boom, float VerticalFovDeg, const FBSCameraData& Data, float DeltaSeconds)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	const UWorld* World = Hero.GetWorld();
	const ABSBossBase* Framed = Data.bBossFight && World ? Choose(Hero, static_cast<double>(Data.BossFightRangeM) * 100.0) : nullptr;
	const ABSBossBase* Fallen = Kept.Get();
	FallenS = Fallen && Fallen->IsDead() ? FallenS + DeltaSeconds : 0.f;
	if (!Framed && Data.bBossFight && Fallen && Fallen->IsDead() && !Fallen->IsHidden() && FallenS < BossCameraFallS)
	{
		Framed = Fallen;
	}
	if (Kept != Framed)
	{
		Lens.Forget();
		Kept = Framed;
	}
	// À genoux, il ne menace plus : l'image revient vers le héros, qui va frapper
	const bool bKneels = Framed && Framed->GetBossState() == EBSBossState::Stunned;
	FightShare = FMath::Lerp(FightShare, bKneels ? FBSBossFraming::KneelFightShare : Framed ? 1.f : 0.f, 1.f - FMath::Exp(-Data.BossFightK * DeltaSeconds));

	// Un bras plus court ne traverse aucun mur, et la visée ne bouge pas : le joueur garde sa caméra
	const FBSBossExecutionConfig* Execution = UBSBossExecutionStage::Rules(Hero.GetWorld());
	const float Close = Execution ? UBSBossExecutionStage::CloseUpOf(Hero) : 0.f;
	FVector ChestAt = FVector::ZeroVector;
	float HeroRiseM = 0.f;
	const bool bFocus = Close > 0.f && UBSBossExecutionStage::FocusOf(Hero, ChestAt, HeroRiseM);
	CloseShare = Close;
	CloseArmM = Close > 0.f ? Execution->CloseArmM : 0.f;
	CloseFovDeg = Close > 0.f ? Close * Execution->CloseFovDeg : 0.f;
	CloseRiseM = bFocus ? Close * HeroRiseM * Execution->CloseRiseShare : 0.f;
	CloseTiltDeg = 0.f;

	FBSBossFraming Rules = P.BossFraming;
	// Un champ qui respire donne le mal de mer à ceux qui ont demandé des mouvements réduits
	if (Mine.bReduceMotion) { Rules.FovAddDeg = 0.f; }
	UBSHeroArmComponent* Own = Cast<UBSHeroArmComponent>(&Boom);
	const USkeletalMeshComponent* Mesh = Framed ? Framed->GetMesh() : nullptr;
	if (!Mesh || !Mine.bBossFraming)
	{
		Lens.Step(Rules, P.BossPace, nullptr, DeltaSeconds);
		if (Own) { Own->SetBossStance(Lens.Shoulder.Value * 100.f, 0.f); }
		return;
	}

	const FVector At = Hero.GetActorLocation();
	const FVector Feet = At - FVector(0.0, 0.0, static_cast<double>(Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	const FRotator Look = Hero.GetControlRotation().GetNormalized();
	const FRotationMatrix Flat(FRotator(0.0, Look.Yaw, 0.0));
	const FVector Ahead = Flat.GetUnitAxis(EAxis::X);
	const FVector Right = Flat.GetUnitAxis(EAxis::Y);
	const FVector Pivot = Boom.GetComponentLocation();

	FBSBossFraming::FScene Scene;
	Scene.PivotHeightM = static_cast<float>(Pivot.Z - Feet.Z) / 100.f;
	Scene.PitchDeg = static_cast<float>(Look.Pitch);
	Scene.VerticalFovDeg = VerticalFovDeg + Data.BossFightFovAddDeg * FightShare;
	Scene.Aspect = UBSHeroLensComponent::ScreenAspect(Cast<APlayerController>(Hero.GetController()));
	Scene.ShoulderM = static_cast<float>(Boom.SocketOffset.Y) / 100.f;
	Scene.LensFloorM = P.CameraLensFloorM > 0.f ? P.CameraLensFloorM : Scene.LensFloorM;
	Scene.ArmM = Data.Distance + Data.BossFightExtraDistance * FightShare;
	// Place libre derrière le joueur, mesurée sur le plus long bras possible : la réponse ne dépend pas de la caméra en cours
	Scene.TallM = Framed->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.f / 100.f;
	const float LongestM = Scene.ArmM + Rules.ExtraArmM;
	FBSArmEase::FFan Fan;
	if (Own)
	{
		Fan = Own->Feel(Pivot, Pivot - Look.Vector() * static_cast<double>(LongestM * 100.f) + Right * Boom.SocketOffset.Y);
		Scene.FreeArmM = FBSArmEase::Along(P.CameraArm, LongestM, Scene.ShoulderM, Fan);
	}
	const auto Place = [&Feet, &Ahead, &Right](const FVector& Where, float PadM)
	{
		const FVector Off = (Where - Feet) / 100.0;
		FBSBossFraming::FPoint Out;
		Out.HeightM = static_cast<float>(Off.Z) + PadM;
		// Vers la caméra aussi : un bras tendu au-dessus du héros monte plus haut dans l'image que son os
		Out.AheadM = static_cast<float>(FVector::DotProduct(Off, Ahead)) - PadM;
		Out.SideM = static_cast<float>(FVector::DotProduct(Off, Right));
		Out.SideM += Out.SideM > 0.f ? PadM : -PadM;
		return Out;
	};
	const FVector BossAt = Framed->GetActorLocation();
	const FBoxSphereBounds Box = Mesh->Bounds;
	const bool bFallen = Framed->IsDead();
	double Top = Box.Origin.Z + Box.BoxExtent.Z;
	if (bFallen)
	{
		// Ni ses morceaux projetés ni ses os en chute libre ne lèvent l'image vers le ciel : le héros resterait hors du cadre
		const float Down = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(FallenS / BossCameraDropS, 0.f, 1.f));
		Top = FMath::Min(Top, Feet.Z + static_cast<double>(Scene.TallM * 100.f * FMath::Lerp(1.f, BossCameraDownShare, Down)));
	}
	Scene.Points.Add(Place(FVector(BossAt.X, BossAt.Y, Top), 0.f));
	if (const TArray<FName>* Bones = bFallen ? nullptr : P.BossBones.Find(Framed->BossId))
	{
		for (const FName Bone : *Bones)
		{
			if (Mesh->DoesSocketExist(Bone)) { Scene.Points.Add(Place(Mesh->GetSocketLocation(Bone), P.BossBonePadM)); }
		}
	}
	if (Execution && bKneels)
	{
		FBSBossFraming::Kneel(Scene, Place(UBSBossExecutionStage::ChestOf(*Framed, *Execution, nullptr), 0.f));
	}
	const FBSBossFraming::FPoint Middle = Place(BossAt, 0.f);
	Scene.AsideDeg = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Middle.SideM), Middle.AheadM));
	if (Own)
	{
		// Le bras se pose selon sa longueur voulue : ce premier cadrage la donne, celui de Step part de la vraie place
		const float WantM = Scene.ArmM + Rules.Solve(Scene).ExtraArmM;
		const float RealM = FBSArmEase::Along(P.CameraArm, WantM, Scene.ShoulderM, Fan);
		if (RealM < WantM - 0.01f) { Scene.FreeArmM = RealM; }
	}
	Lens.Step(Rules, P.BossPace, &Scene, DeltaSeconds);
	if (bFocus)
	{
		// L'image pose celui qui frappe en bas, à la hauteur de son bond, et garde le torse qu'il frappe ; sa visée ne bouge pas
		FBSBossFraming::FScene Near = Scene;
		Near.ArmM = ArmLengthCm(Data) / 100.f;
		FBSBossFraming::FShot Shot;
		Shot.DropM = Lens.Drop.Value - CloseRiseM;
		Shot.FovAddDeg = Lens.Fov.Value - CloseFovDeg;
		CloseTiltDeg = Close * (Lens.Tilt.Value - FBSBossFraming::BetweenDeg(Near, Shot, HeroRiseM, Place(ChestAt, 0.f)));
	}
	if (Own) { Own->SetBossStance(Lens.Shoulder.Value * 100.f, Lens.Tilt.Value > BossCameraRaisedDeg ? P.BossPace.CornerHoldS : 0.f); }
}

float FBSBossCamera::ArmLengthCm(const FBSCameraData& Data) const
{
	const float Plain = Data.Distance + Data.BossFightExtraDistance * FightShare + Lens.Arm.Value;
	// Jamais si près que le héros s'effacerait devant la caméra (hero_hide_distance_m, et sa marge de retour)
	const float Nearest = FMath::Min(Plain, FBSPresentationData::Get().HeroHideDistanceM * 1.5f);
	return FMath::Max(FMath::Lerp(Plain, FMath::Min(Plain, CloseArmM), CloseShare), Nearest) * 100.f;
}
