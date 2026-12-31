#include "Hero/Control/BSHeroArmComponent.h"

#include "Arena/BSArenaStage.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	/** Pivot déplacé de plus que cela en une image (cm) : téléportation. */
	constexpr double HeroArmTeleportCm = 300.0;
	/** Pas de côté trop petit pour se voir (cm) : aucune sonde. */
	constexpr float HeroArmAsideCm = 1.f;
}

FBSArmEase::FFan UBSHeroArmComponent::Feel(const FVector& Origin, const FVector& Tip) const
{
	const FBSArmEase::FConfig& Rules = FBSPresentationData::Get().CameraArm;
	const FVector Way = Tip - Origin;
	const float Full = static_cast<float>(Way.Size()) / 100.f;
	const FCollisionQueryParams Query(FName(TEXT("BSHeroArm")), false, GetOwner());
	const auto Turned = [&Way, &Rules](int32 Step) { return FRotator(0.0, static_cast<double>(Rules.StepDeg * static_cast<float>(Step)), 0.0).RotateVector(Way); };
	const auto Touch = [this, &Origin, &Query](const FVector& Along, FHitResult& OutHit)
	{
		return GetWorld()->SweepSingleByChannel(OutHit, Origin, Origin + Along, FQuat::Identity, ProbeChannel, FCollisionShape::MakeSphere(ProbeSize), Query)
			&& !OutHit.bStartPenetrating;
	};
	FBSArmEase::FFan Fan;
	FHitResult Hit;
	Fan.FreeM = Touch(Way, Hit) ? Full * Hit.Time : Full;
	for (int32 I = 1; I <= Rules.Whiskers; ++I)
	{
		for (const int32 Side : {-1, 1})
		{
			FBSArmEase::FSide One{Full, Full};
			const FVector Along = Turned(Side * I);
			if (Touch(Along, Hit))
			{
				One.FreeM = Full * Hit.Time;
				One.NextM = FBSArmEase::Carry(One.FreeM, static_cast<float>(FVector::DotProduct(Along, Hit.Normal)), static_cast<float>(FVector::DotProduct(Turned(Side * (I - 1)), Hit.Normal)));
			}
			Fan.Sides.Add(One);
		}
	}
	return Fan;
}

FVector UBSHeroArmComponent::BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, bool bHitSomething, float DeltaTime)
{
	FBSArmEase::FConfig Rules = FBSPresentationData::Get().CameraArm;
	Rules.HoldS = FMath::Max(Rules.HoldS, BossHoldS);
	const APawn* Hero = Cast<APawn>(GetOwner());
	const UWorld* World = GetWorld();
	const FVector Origin = GetComponentLocation() + TargetOffset;
	const FVector Way = DesiredArmLocation - Origin;
	const double Full = Way.Size();
	// Alliés et bots n'ont pas d'image à eux : rien à lisser
	if (Rules.Whiskers <= 0 || !World || !Hero || !Hero->IsLocallyControlled() || Full < 1.0)
	{
		return Super::BlendLocations(DesiredArmLocation, TraceHitLocation, bHitSomething, DeltaTime);
	}
	if (FVector::DistSquared(Origin, LastOrigin) > HeroArmTeleportCm * HeroArmTeleportCm) { Ease.Reset(); }
	LastOrigin = Origin;
	FBSArmEase::FFan Fan = Feel(Origin, DesiredArmLocation);
	// L'axe est déjà sondé par Unreal : sa réponse fait foi
	Fan.FreeM = static_cast<float>(bHitSomething ? FVector::Dist(Origin, TraceHitLocation) : Full) / 100.f;
	const float Long = Ease.Step(Rules, static_cast<float>(Full) / 100.f, Fan, DeltaTime);
	const FVector Lens = Long * 100.f >= static_cast<float>(Full) - 0.01f ? DesiredArmLocation : Origin + Way * (static_cast<double>(Long) * 100.0 / Full);
	return KeepIn(Origin, Lift(GiveRoom(Origin, DesiredArmLocation, StepAside(Origin, Lens, DeltaTime), DeltaTime)), DeltaTime);
}

FVector UBSHeroArmComponent::Lift(const FVector& Lens) const
{
	const float FloorM = FBSPresentationData::Get().CameraLensFloorM;
	const AActor* Hero = GetOwner();
	if (FloorM <= 0.f || !Hero) { return Lens; }
	const double Low = Hero->GetActorLocation().Z - static_cast<double>(Hero->GetSimpleCollisionHalfHeight()) + static_cast<double>(FloorM * 100.f);
	if (Lens.Z >= Low) { return Lens; }
	// Sous un plafond bas, il monte de ce que le décor laisse
	const FVector Up(Lens.X, Lens.Y, Low);
	return Lens + (Up - Lens) * static_cast<double>(Reach(Lens, Up));
}

float UBSHeroArmComponent::RiseWanted(const FVector& Origin, const FVector& Wanted, float ArmM) const
{
	const FBSArmRoom::FConfig& C = FBSPresentationData::Get().CameraRoom;
	if (C.RiseM <= 0.f || ArmM >= C.ShortM) { return 0.f; }
	const float FullM = static_cast<float>(FVector::Dist(Origin, Wanted)) / 100.f;
	TArray<float> Free;
	for (int32 I = 0; I < FBSArmRoom::Steps; ++I)
	{
		const FVector Up(0.0, 0.0, static_cast<double>(FBSArmRoom::RiseAt(C, I) * 100.f));
		// Sous un plafond, l'attache elle-même ne monte pas
		Free.Add(Reach(Origin, Origin + Up) >= 1.f ? FullM * Reach(Origin + Up, Wanted + Up) : 0.f);
	}
	return FBSArmRoom::Rise(C, ArmM, Free);
}

FVector UBSHeroArmComponent::GiveRoom(const FVector& Origin, const FVector& Wanted, const FVector& Lens, float DeltaTime)
{
	const FBSArmRoom::FConfig& C = FBSPresentationData::Get().CameraRoom;
	// Bras sans monter, mesuré au même endroit d'une image à l'autre : la réponse ne court pas après elle-même
	const float BaseM = static_cast<float>(FVector::Dist(Origin, Lens)) / 100.f;
	Room.Up.Step(RiseWanted(Origin, Wanted, BaseM), C.K, C.MaxMS, DeltaTime);
	FVector To = Lens;
	if (Room.Up.Value > 0.01f)
	{
		const FVector Up(0.0, 0.0, static_cast<double>(Room.Up.Value * 100.f));
		const float FullM = static_cast<float>(FVector::Dist(Origin, Wanted)) / 100.f;
		const float OpenM = Reach(Origin, Origin + Up) >= 1.f ? FullM * Reach(Origin + Up, Wanted + Up) : 0.f;
		// L'obstacle passé, le bras se rallonge à sa vitesse : l'objectif ne saute pas en arrière
		HighM = FMath::Min(FMath::Max(HighM, BaseM) + C.MaxMS * DeltaTime, OpenM);
		if (HighM > BaseM) { To = Origin + Up + (Wanted - Origin) * static_cast<double>(HighM / FMath::Max(FullM, 0.01f)); }
	}
	else { HighM = BaseM; }
	if (C.SideM > 0.f)
	{
		const FRotationMatrix Flat(FRotator(0.0, GetTargetRotation().Yaw, 0.0));
		const FVector Right = Flat.GetUnitAxis(EAxis::Y) * static_cast<double>(C.SideM * 100.f);
		const FVector Ahead = Flat.GetUnitAxis(EAxis::X) * static_cast<double>(C.AheadM * 100.f);
		const auto Air = [this, &To, &Ahead, &C](const FVector& Way)
		{
			return C.SideM * FMath::Min(Reach(To, To + Way), Reach(To, To + Way + Ahead));
		};
		Room.Side.Step(FBSArmRoom::Shift(C, Air(-Right), Air(Right)), C.K, C.MaxMS, DeltaTime);
		const FVector Moved = To + Right * static_cast<double>(Room.Side.Value / C.SideM);
		To += (Moved - To) * static_cast<double>(Reach(To, Moved));
	}
	return To;
}

FVector UBSHeroArmComponent::KeepIn(const FVector& Origin, const FVector& Lens, float DeltaTime)
{
	RoomLookS -= DeltaTime;
	if (!bRoomKnown && RoomLookS <= 0.f)
	{
		RoomLookS = 1.f;
		FBSArenaStage Stage;
		for (TActorIterator<AActor> It(GetWorld()); It && !bRoomKnown; ++It) { bRoomKnown = BSArenaStage::Describe(*It, Stage); }
		RoomCenter = Stage.Center;
		RoomHalf = Stage.ViewHalfM > 0.f ? static_cast<double>(Stage.ViewHalfM * 100.f - ProbeSize) : 0.0;
	}
	// Dernier garde-fou : quoi qu'en dise la sonde, l'image ne se prend jamais derrière les balustrades de la Cour
	return FBSArmEase::Within(Origin, Lens, RoomCenter, RoomHalf);
}

float UBSHeroArmComponent::Reach(const FVector& Origin, const FVector& Tip) const
{
	const FCollisionQueryParams Query(FName(TEXT("BSHeroArmAside")), false, GetOwner());
	FHitResult Hit;
	return GetWorld()->SweepSingleByChannel(Hit, Origin, Tip, FQuat::Identity, ProbeChannel, FCollisionShape::MakeSphere(ProbeSize), Query)
		&& !Hit.bStartPenetrating ? Hit.Time : 1.f;
}

FVector UBSHeroArmComponent::StepAside(const FVector& Origin, const FVector& Lens, float DeltaTime)
{
	TArray<float> Free;
	if (AsideCm < HeroArmAsideCm)
	{
		// Rien à décaler : la place est supposée libre, le pas repartira de zéro avec AsideCm
		Aside.Step(0.f, Free, DeltaTime);
		return Lens;
	}
	const FVector Side = FRotationMatrix(FRotator(0.0, GetTargetRotation().Yaw, 0.0)).GetUnitAxis(EAxis::Y) * static_cast<double>(AsideCm);
	for (int32 I = 0; I < FBSArmAside::Feelers; ++I) { Free.Add(Reach(Origin, Lens + Side * static_cast<double>(FBSArmAside::Share(I)))); }
	const FVector To = Lens + Side * static_cast<double>(Aside.Step(1.f, Free, DeltaTime));
	return Origin + (To - Origin) * static_cast<double>(Reach(Origin, To));
}
