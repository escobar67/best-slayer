#include "Match/BSMatchBody.h"

#include "BSMatchShapes.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSCrapaud.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSAaaZoneDecal.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	using BSMatchShapes::EForm;

	// Code couleur du jeu : orange au feu, vert acide aux tirs, acier pour les héros
	const FLinearColor MatchEmber(1.f, 0.30f, 0.05f);
	const FLinearColor MatchAcid(0.30f, 0.90f, 0.06f);
	const FLinearColor MatchSteel(0.32f, 0.36f, 0.40f);
	const FLinearColor MatchDark(0.035f, 0.04f, 0.05f);
	const FLinearColor MatchPale(0.62f, 0.76f, 0.80f);

	/** Le X local du cylindre et du cône d'Unreal est leur rayon, leur axe est Z : rotation qui couche l'axe sur Dir. */
	FRotator MatchAlongZ(const FVector& Dir)
	{
		return FRotationMatrix::MakeFromZ(Dir).Rotator();
	}
}

UBSMatchBody::UBSMatchBody()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

FVector UBSMatchBody::Feet() const
{
	const ACharacter* Body = Cast<ACharacter>(GetOwner());
	return Body ? Body->GetActorLocation() - FVector(0.f, 0.f, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : FVector::ZeroVector;
}

void UBSMatchBody::BeginPlay()
{
	Super::BeginPlay();
	const UBSModelPresenter* Model = GetOwner()->FindComponentByClass<UBSModelPresenter>();
	if (!Model || !Model->HasModel())
	{
		BuildSilhouette();
	}
}

void UBSMatchBody::Vanish()
{
	if (Pivot) { Pivot->SetVisibility(false, true); }
}

void UBSMatchBody::BuildSilhouette()
{
	ACharacter* Body = Cast<ACharacter>(GetOwner());
	if (!Body)
	{
		return;
	}
	Pivot = NewObject<USceneComponent>(Body);
	Pivot->SetMobility(EComponentMobility::Movable);
	Pivot->SetupAttachment(Body->GetRootComponent());
	Pivot->SetRelativeLocation(FVector(0.f, 0.f, -Body->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	Pivot->RegisterComponent();
	const auto Put = [this, Body](EForm Form, const FVector& At, const FVector& Size, const FLinearColor& Color, float Glow = 0.f, const FRotator& Turn = FRotator::ZeroRotator)
	{
		BSMatchShapes::Add(*Body, Pivot, Form, At, Size, Turn, Color, Glow);
	};
	if (BodyId == TEXT("severe"))
	{
		// Haute, fine, en robe : un cône net, un col clair, une braise au cœur
		Put(EForm::Cone, FVector(0, 0, 62), FVector(78, 78, 124), MatchDark);
		Put(EForm::Cylinder, FVector(0, 0, 116), FVector(30, 38, 44), MatchDark);
		Put(EForm::Cone, FVector(-6, 0, 142), FVector(44, 60, 26), MatchPale, 0.f, FRotator(180, 0, 0));
		Put(EForm::Sphere, FVector(2, 0, 160), FVector(23, 21, 27), MatchPale);
		Put(EForm::Sphere, FVector(16, 0, 124), FVector(9, 9, 13), MatchEmber, 14.f);
	}
	else if (BodyId == TEXT("demain_9"))
	{
		// Silhouette asymétrique : un bras lourd à droite, un manteau court, une visière
		Put(EForm::Cylinder, FVector(0, -11, 38), FVector(16, 16, 76), MatchDark);
		Put(EForm::Cylinder, FVector(0, 11, 38), FVector(16, 16, 76), MatchDark);
		Put(EForm::Cone, FVector(-4, 0, 84), FVector(52, 60, 60), MatchSteel);
		Put(EForm::Cube, FVector(0, 0, 118), FVector(26, 42, 34), MatchSteel);
		Put(EForm::Cube, FVector(4, 32, 106), FVector(24, 20, 58), MatchPale, 0.f, FRotator(-12, 0, 0));
		Put(EForm::Sphere, FVector(0, 0, 150), FVector(22, 21, 26), MatchDark);
		Put(EForm::Cube, FVector(10, 0, 152), FVector(5, 17, 4), MatchPale, 10.f);
	}
	else if (BodyId == TEXT("breche"))
	{
		// Large et trapue ; ses deux remparts sont dessinés par DrawKit
		Put(EForm::Cylinder, FVector(0, -17, 36), FVector(24, 24, 72), MatchDark);
		Put(EForm::Cylinder, FVector(0, 17, 36), FVector(24, 24, 72), MatchDark);
		Put(EForm::Cube, FVector(0, 0, 104), FVector(44, 68, 62), MatchSteel);
		Put(EForm::Sphere, FVector(0, -42, 128), FVector(36, 36, 36), MatchSteel);
		Put(EForm::Sphere, FVector(0, 42, 128), FVector(36, 36, 36), MatchSteel);
		Put(EForm::Sphere, FVector(4, 0, 154), FVector(26, 24, 28), MatchPale);
	}
	else if (BodyId == TEXT("mere_crachat"))
	{
		// Masse ronde et basse, gueule large, yeux sur le dessus, poches d'acide
		const FLinearColor Skin(0.05f, 0.09f, 0.04f);
		const FLinearColor Belly(0.16f, 0.19f, 0.08f);
		Put(EForm::Sphere, FVector(-20, 0, 135), FVector(320, 330, 250), Skin);
		Put(EForm::Sphere, FVector(70, 0, 95), FVector(210, 270, 150), Belly);
		Put(EForm::Cube, FVector(158, 0, 150), FVector(40, 190, 12), MatchDark, 0.f, FRotator(-14, 0, 0));
		for (const float Side : {-1.f, 1.f})
		{
			Put(EForm::Sphere, FVector(78, 72 * Side, 246), FVector(66, 62, 66), Skin);
			Put(EForm::Sphere, FVector(102, 76 * Side, 252), FVector(30, 30, 34), MatchAcid, 8.f);
			Put(EForm::Sphere, FVector(-70, 160 * Side, 70), FVector(190, 100, 130), Skin);
			Put(EForm::Sphere, FVector(120, 135 * Side, 34), FVector(110, 70, 64), Skin);
			Put(EForm::Sphere, FVector(-60, 74 * Side, 232), FVector(74, 70, 60), MatchAcid, 2.5f);
		}
	}
	else if (BodyId == TEXT("grand_recycleur"))
	{
		// Bloc carré sur deux jambes, scies d'épaule verticales, cœur de fonderie
		const FLinearColor Rust(0.13f, 0.07f, 0.045f);
		Put(EForm::Cube, FVector(0, 0, 330), FVector(260, 340, 250), Rust);
		Put(EForm::Cube, FVector(0, 0, 190), FVector(180, 220, 70), MatchDark);
		Put(EForm::Cube, FVector(20, 0, 490), FVector(130, 120, 90), MatchDark);
		Put(EForm::Cube, FVector(88, 0, 496), FVector(12, 84, 16), MatchEmber, 12.f);
		Put(EForm::Sphere, FVector(126, 0, 326), FVector(60, 120, 120), MatchEmber, 10.f);
		for (const float Side : {-1.f, 1.f})
		{
			Put(EForm::Cube, FVector(0, 88 * Side, 84), FVector(120, 90, 168), Rust);
			Put(EForm::Cylinder, FVector(-10, 210 * Side, 470), FVector(230, 230, 16), MatchSteel, 0.f, FRotator(0, 0, 90));
			Put(EForm::Cube, FVector(60, 222 * Side, 260), FVector(110, 84, 240), MatchDark, 0.f, FRotator(-16, 0, 0));
		}
	}
	else if (BodyId == TEXT("astrarique"))
	{
		// Longue robe qui flotte, bras ouverts, couronne d'aiguilles et cœur d'astre éteint
		const FLinearColor Night(0.035f, 0.03f, 0.075f);
		const FLinearColor Astral(0.42f, 0.13f, 1.f);
		Put(EForm::Cone, FVector(0, 0, 200), FVector(250, 250, 360), Night);
		Put(EForm::Cylinder, FVector(0, 0, 390), FVector(90, 130, 130), Night);
		Put(EForm::Sphere, FVector(44, 0, 400), FVector(44, 44, 60), Astral, 12.f);
		Put(EForm::Sphere, FVector(6, 0, 494), FVector(58, 54, 74), MatchPale);
		for (const float Side : {-1.f, 1.f})
		{
			Put(EForm::Cube, FVector(16, 130 * Side, 400), FVector(26, 190, 30), Night, 0.f, FRotator(0, 0, 18 * Side));
			Put(EForm::Cone, FVector(-8, 46 * Side, 560), FVector(12, 12, 110), MatchSteel, 0.f, FRotator(0, 0, -24 * Side));
		}
		Put(EForm::Cone, FVector(-8, 0, 580), FVector(14, 14, 140), MatchSteel);
	}
}

UStaticMeshComponent* UBSMatchBody::Next(int32 Form, const FVector& Location, const FRotator& Rotation, const FVector& Size, const FLinearColor& Color, float Glow)
{
	const bool bGlow = Glow > 0.f;
	int32 At = Used;
	while (At < Pool.Num() && !(Pool[At].Mesh.IsValid() && Pool[At].Form == Form && Pool[At].bGlow == bGlow))
	{
		++At;
	}
	if (At >= Pool.Num())
	{
		UStaticMeshComponent* Mesh = BSMatchShapes::Add(*GetOwner(), nullptr, static_cast<EForm>(Form), FVector::ZeroVector, Size, FRotator::ZeroRotator, Color, Glow);
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		FPooled Item;
		Item.Mesh = Mesh;
		Item.Form = Form;
		Item.bGlow = bGlow;
		Pool.Add(Item);
		At = Pool.Num() - 1;
	}
	Pool.Swap(Used, At);
	UStaticMeshComponent* Mesh = Pool[Used].Mesh.Get();
	++Used;
	Mesh->SetVisibility(true);
	Mesh->SetWorldLocationAndRotation(Location, Rotation);
	BSMatchShapes::Resize(Mesh, Size);
	BSMatchShapes::Paint(Mesh, Color, Glow);
	return Mesh;
}

void UBSMatchBody::EndPool()
{
	for (int32 i = Used; i < Pool.Num(); ++i)
	{
		if (UStaticMeshComponent* Mesh = Pool[i].Mesh.Get())
		{
			Mesh->SetVisibility(false);
		}
	}
}

void UBSMatchBody::DrawKit()
{
	const AActor* Body = GetOwner();
	const UBSModelPresenter* Model = Body->FindComponentByClass<UBSModelPresenter>();
	const bool bRealProps = Model && Model->ShowsKitProps();
	if (const UBSSevereKitComponent* Severe = Body->FindComponentByClass<UBSSevereKitComponent>())
	{
		// Le monde d'effets montre déjà les flammes du Sceau, des éclats et des croissants : ces formes ne servent qu'en son absence
		const ABSVfxWorld* Effects = ABSVfxWorld::Find(this);
		const bool bRealFire = Effects && Effects->ShowsFire() && Effects->Follows(Body); // un héros que personne ne suit garde ces formes
		TArray<FBSSevereCrescentView> Crescents;
		Severe->GetCrescents(Crescents);
		for (const FBSSevereCrescentView& C : Crescents)
		{
			// Lame en amande : de profil en vol, dressée autour d'elle à l'arrêt
			const FVector Dir = C.Heading.IsNearlyZero() ? FVector::UpVector : C.Heading;
			if (bRealProps || bRealFire)
			{
				// Le vrai éclat est montré par UBSRosterPresenter, sa flamme par le monde d'effets ; sans lui, il garde un cœur de braise
				if (C.bBurning && !bRealFire)
				{
					Next(static_cast<int32>(EForm::Sphere), C.Location, Dir.Rotation(), FVector(44.f, 5.f, 12.f) * C.Size, MatchEmber, 20.f);
				}
				continue;
			}
			Next(static_cast<int32>(EForm::Sphere), C.Location, Dir.Rotation(), FVector(58.f, 7.f, 20.f) * C.Size,
				C.bBurning ? MatchEmber : FLinearColor::FromSRGBColor(FColor(255, 140, 56)), C.bBurning ? 20.f : 8.f);
		}
		TArray<FBSSevereBoltView> Bolts;
		if (!bRealFire)
		{
			Severe->GetBolts(Bolts);
		}
		for (const FBSSevereBoltView& B : Bolts)
		{
			Next(static_cast<int32>(EForm::Sphere), B.Location, B.Heading.Rotation(), FVector(44.f, 7.f, 10.f), MatchEmber, B.bIgnited ? 22.f : 10.f);
		}
		FVector Center;
		float Radius = 0.f;
		int32 Pulses = 0;
		if (!bRealFire && Severe->GetSeal(Center, Radius, Pulses))
		{
			// Le Sceau se lit à ses éclats dressés, jamais par un cercle au sol
			constexpr int32 Shards = 9;
			for (int32 i = 0; i < Shards; ++i)
			{
				const float A = 2.f * PI * (static_cast<float>(i) / Shards) + Clock * 0.35f;
				const float High = 46.f + 22.f * FMath::Sin(Clock * 3.f + 2.1f * i);
				const FVector At = Center + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Radius + FVector(0.f, 0.f, High * 0.5f);
				Next(static_cast<int32>(EForm::Cone), At, FRotator(0.f, FMath::RadiansToDegrees(A), 0.f), FVector(13.f, 13.f, High), MatchEmber, 7.f);
			}
		}
	}
	else if (const UBSDemain9KitComponent* Demain = Body->FindComponentByClass<UBSDemain9KitComponent>())
	{
		FVector At;
		float Left = 0.f;
		// ABSVfxWorld montre l'ancre et son temps restant pour le héros qu'il suit ; le sablier ne sert qu'aux autres, ou sans matériau
		const ABSVfxWorld* Fx = ABSVfxWorld::Find(Body);
		if (!(Fx && Fx->ShowsFire() && Fx->Follows(Body)) && Demain->GetAnchor(At, Left))
		{
			// Sablier dressé : la moitié haute se vide avec le temps qui reste
			const float K = FMath::Clamp(Left, 0.05f, 1.f);
			const FRotator Turn(0.f, Clock * 70.f, 0.f);
			Next(static_cast<int32>(EForm::Cone), At + FVector(0, 0, 30), Turn, FVector(34, 34, 56), MatchPale, 6.f);
			Next(static_cast<int32>(EForm::Cone), At + FVector(0, 0, 58.f + 28.f * K), Turn + FRotator(180, 0, 0), FVector(34.f * K, 34.f * K, 56.f * K), MatchPale, 12.f);
		}
	}
	else if (const UBSBrecheComponent* Breche = Body->FindComponentByClass<UBSBrecheComponent>())
	{
		for (int32 Side = 0; Side < 2 && !bRealProps; ++Side)
		{
			float Spin = 0.f;
			bool bFlying = false;
			const FVector At = Breche->GetRempartPose(Side, Spin, bFlying);
			const FRotator Turn(0.f, Body->GetActorRotation().Yaw + Spin, 0.f);
			Next(static_cast<int32>(EForm::Cube), At, Turn, FVector(12.f, 62.f, 112.f), MatchSteel, 0.f);
			Next(static_cast<int32>(EForm::Cube), At + Turn.Vector() * 7.f, Turn, FVector(3.f, 8.f, 92.f), MatchPale, bFlying ? 14.f : 4.f);
		}
	}
}

void UBSMatchBody::TickSilhouette(float Dt)
{
	if (!Pivot)
	{
		return;
	}
	bool bDead = false;
	float Pitch = 0.f;
	float Lift = 0.f;
	FVector Squash(1.f);
	if (const ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner()))
	{
		bDead = Boss->IsDead();
		// Le corps se ramasse pendant la préparation et se détend au coup : l'attaque se voit venir de loin
		const float Wind = Boss->GetBossState() == EBSBossState::Windup ? Boss->GetWindupAmount() : 0.f;
		const float Breath = 0.015f * FMath::Sin(Clock * 1.8f);
		Squash = FVector(1.f + 0.07f * Wind - Breath, 1.f + 0.07f * Wind - Breath, 1.f - 0.13f * Wind + Breath * 2.f);
		Pitch = Boss->GetBossState() == EBSBossState::Active ? -7.f : 7.f * Wind;
		if (Boss->GetBossState() == EBSBossState::Stunned)
		{
			Pitch = 5.f * FMath::Sin(Clock * 6.f);
		}
	}
	else
	{
		const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
		bDead = Rig && Rig->IsDead();
		const float Speed = GetOwner()->GetVelocity().Size2D();
		const float Forward = FVector::DotProduct(GetOwner()->GetVelocity(), GetOwner()->GetActorForwardVector());
		Pitch = -FMath::Clamp(Forward / 90.f, -12.f, 14.f);
		Lift = Speed > 40.f ? 3.f * FMath::Abs(FMath::Sin(Clock * 9.f)) : 1.2f * FMath::Sin(Clock * 2.f);
		if (const UBSSevereKitComponent* Severe = GetOwner()->FindComponentByClass<UBSSevereKitComponent>())
		{
			Lift = Severe->GetHoverHeightCm();
		}
	}
	Fallen = FMath::FInterpConstantTo(Fallen, bDead ? 1.f : 0.f, Dt, bDead ? 2.2f : 20.f);
	const ACharacter* Body = Cast<ACharacter>(GetOwner());
	const float Half = Body ? Body->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 90.f;
	Pivot->SetRelativeLocation(FVector(0.f, 0.f, -Half + FMath::Lerp(Lift, 14.f, Fallen)));
	const float Lean = FMath::Lerp(Pitch, Cast<ABSBossBase>(GetOwner()) ? 0.f : 84.f, Fallen * Fallen);
	Pivot->SetRelativeRotation(FMath::RInterpTo(Pivot->GetRelativeRotation(), FRotator(Lean, 0.f, 0.f), Dt, 14.f));
	if (Cast<ABSBossBase>(GetOwner()))
	{
		// Un boss vaincu s'affaisse sur place
		Pivot->SetRelativeScale3D(FMath::Lerp(Squash, FVector(1.18f, 1.18f, 0.34f), Fallen * Fallen));
	}
}

void UBSMatchBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Clock += DeltaTime;
	TickSilhouette(DeltaTime);
	BeginPool();
	DrawKit();
	EndPool();
}

// --- Mère-Crachat ---------------------------------------------------------------------------------------------------

UBSMatchCrapaudFx::UBSMatchCrapaudFx()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UBSMatchCrapaudFx::BeginPlay()
{
	Super::BeginPlay();
	const FString& Path = FBSPresentationData::Get().ZoneMaterial;
	ZoneMaterial = Path.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Path);
	Beam = BSMatchShapes::Add(*GetOwner(), nullptr, EForm::Cylinder, FVector::ZeroVector, FVector(1.f), FRotator::ZeroRotator, MatchAcid, 14.f);
	BeamCore = BSMatchShapes::Add(*GetOwner(), nullptr, EForm::Cylinder, FVector::ZeroVector, FVector(1.f), FRotator::ZeroRotator, FLinearColor(0.85f, 1.f, 0.6f), 30.f);
	for (UStaticMeshComponent* Mesh : {Beam.Get(), BeamCore.Get()})
	{
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		Mesh->SetVisibility(false);
	}
}

void UBSMatchCrapaudFx::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Marks.Reset();
	Super::EndPlay(EndPlayReason);
}

UBSMatchCrapaudFx::FMark& UBSMatchCrapaudFx::MarkOf(int32 Key)
{
	for (FMark& M : Marks)
	{
		if (M.Key == Key)
		{
			M.bSeen = true;
			return M;
		}
	}
	FMark M;
	M.Key = Key;
	M.bSeen = true;
	if (ZoneMaterial)
	{
		UDecalComponent* Decal = NewObject<UDecalComponent>(GetOwner());
		Decal->SetUsingAbsoluteLocation(true);
		Decal->SetUsingAbsoluteRotation(true);
		Decal->SetUsingAbsoluteScale(true);
		Decal->SetFadeScreenSize(0.f);
		Decal->RegisterComponent();
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(ZoneMaterial, Decal);
		Decal->SetDecalMaterial(Mid);
		M.Decal = Decal;
	}
	Marks.Add(M);
	return Marks[Marks.Num() - 1];
}

void UBSMatchCrapaudFx::Place(FMark& Mark, FBSAaaZoneMark Zone)
{
	Zone.Seed = (Mark.Key * 37) % 1000;
	if (UDecalComponent* Decal = Mark.Decal.Get())
	{
		BSAaaZoneDecal::Apply(*Decal, Cast<UMaterialInstanceDynamic>(Decal->GetDecalMaterial()), Zone, FBSPresentationData::Get().DecalDepthM * 50.f,
			GetWorld()->GetTimeSeconds());
	}
	if (Zone.Flash > 0.f)
	{
		ABSAaaWorld::FeedZone(GetOwner(), Mark.Key, Zone); // une flaque sèche sans rideau ni éclat
	}
}

void UBSMatchCrapaudFx::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ABSCrapaud* Toad = Cast<ABSCrapaud>(GetOwner());
	if (!Toad)
	{
		return;
	}
	constexpr int32 MortarKey = 100000;
	constexpr int32 PuddleKey = 200000;
	constexpr int32 JetKey = 300000;
	// Les effets AAA dessinent laser, crachats en vol et chaîne : les formes simples ne servent que sans eux
	const bool bRich = ABSAaaWorld::Find(this) != nullptr;
	const bool bRichBeam = ABSAaaWorld::DrawsBeam(this);
	const FVector Mouth = Toad->GetActorLocation() + Toad->GetActorForwardVector() * 150.f;
	for (FMark& M : Marks)
	{
		M.bSeen = false;
	}
	for (const FBSCrapaudGroundMark& Spit : Toad->GetMortarMarks())
	{
		FMark& M = MarkOf(MortarKey + Spit.Id);
		FBSAaaZoneMark Fall;
		Fall.Center = Spit.Center;
		Fall.HalfAcross = Fall.HalfAlong = Spit.RadiusCm;
		Fall.Color = MatchAcid;
		Fall.Progress = Spit.Progress;
		Place(M, Fall);
		if (Spit.bInFlight && !bRich)
		{
			if (M.FlightFrom < 0.f)
			{
				M.FlightFrom = Spit.Progress;
				UStaticMeshComponent* Drop = BSMatchShapes::Add(*GetOwner(), nullptr, EForm::Sphere, FVector::ZeroVector, FVector(54.f, 54.f, 78.f), FRotator::ZeroRotator, MatchAcid, 9.f);
				Drop->SetUsingAbsoluteLocation(true);
				Drop->SetUsingAbsoluteRotation(true);
				Drop->SetUsingAbsoluteScale(true);
				M.Drop = Drop;
			}
			const float T = FMath::Clamp((Spit.Progress - M.FlightFrom) / FMath::Max(1.f - M.FlightFrom, 0.01f), 0.f, 1.f);
			if (UStaticMeshComponent* Drop = M.Drop.Get())
			{
				Drop->SetWorldLocation(FMath::Lerp(Mouth, Spit.Center, T) + FVector(0.f, 0.f, 4.f * 700.f * T * (1.f - T)));
			}
		}
	}
	for (const FBSCrapaudGroundMark& Pool : Toad->GetPuddles())
	{
		// Flaque : même vert, plus sombre que l'annonce, qui pâlit en séchant
		FBSAaaZoneMark Acid;
		Acid.Center = Pool.Center;
		Acid.HalfAcross = Acid.HalfAlong = Pool.RadiusCm;
		Acid.Color = FLinearColor(0.11f, 0.34f, 0.03f);
		// Installée, elle ne bat pas comme une annonce ; elle garde toute sa matière jusqu'à son dernier dégât
		Acid.bPersistent = true;
		Acid.Progress = 0.95f;
		Acid.Flash = 0.f;
		FMark& M = MarkOf(PuddleKey + Pool.Id);
		M.DryS = 0.f;
		M.Last = Acid;
		Place(M, Acid);
	}
	const EBSCrapaudJetStep Step = Toad->GetJetStep();
	const FVector Dir = Toad->GetJetDirection().GetSafeNormal();
	const float Length = Toad->GetJetLengthCm();
	const bool bLine = Step != EBSCrapaudJetStep::None && !Dir.IsNearlyZero() && Length > 1.f;
	if (bLine && Step != EBSCrapaudJetStep::Aim)
	{
		const FVector Foot(Toad->GetActorLocation().X, Toad->GetActorLocation().Y, Toad->GetLockPoint().Z);
		// Couloir à la largeur exacte du coup, depuis le front du boss (BSLaserLock::Hits)
		const FVector Flat = Dir.GetSafeNormal2D();
		const float Front = FMath::Min(Toad->GetJetFrontCm(), Length * 0.5f);
		FBSAaaZoneMark Lane;
		Lane.Shape = 1;
		Lane.Dir = Flat;
		Lane.Center = Foot + Flat * ((Length + Front) * 0.5f);
		Lane.HalfAcross = Toad->GetJetWidthCm() * 0.5f;
		Lane.HalfAlong = (Length - Front) * 0.5f;
		Lane.Color = MatchAcid;
		// L'éclat tombe quand le tir part ; pendant le tir, le couloir est un danger installé et se retire sans éclat
		const bool bFire = Step == EBSCrapaudJetStep::Fire;
		Lane.Progress = bFire ? 1.f : Toad->GetCorridorProgress();
		Lane.bPersistent = bFire;
		if (bFire) { Lane.Flash = 0.f; }
		Place(MarkOf(JetKey), Lane);
	}
	Beam->SetVisibility(bLine && !bRichBeam);
	BeamCore->SetVisibility(bLine && !bRichBeam && Step == EBSCrapaudJetStep::Fire);
	if (bLine && !bRichBeam)
	{
		// Trait fin qui s'épaissit avec la chauffe, puis colonne de laser
		const float Width = Step == EBSCrapaudJetStep::Fire ? 95.f * FMath::Max(Toad->GetJetFire(), 0.08f) : 5.f + 11.f * Toad->GetJetCharge();
		const FVector Along = Step == EBSCrapaudJetStep::Aim ? (Toad->GetReticleCenter() - Mouth).GetSafeNormal() : Dir;
		const float Reach = FMath::Max(Length - 150.f, 10.f);
		for (UStaticMeshComponent* Mesh : {Beam.Get(), BeamCore.Get()})
		{
			const float W = Mesh == Beam ? Width : Width * 0.4f;
			Mesh->SetWorldLocationAndRotation(Mouth + Along * Reach * 0.5f, MatchAlongZ(Along));
			BSMatchShapes::Resize(Mesh, FVector(W, W, Reach));
		}
	}
	for (int32 i = Marks.Num() - 1; i >= 0; --i)
	{
		if (Marks[i].bSeen)
		{
			continue;
		}
		if (Marks[i].DryS >= 0.f && Marks[i].DryS < DryingS)
		{
			// Elle ne blesse plus : alors seulement elle se retire par plaques
			Marks[i].DryS += DeltaTime;
			FBSAaaZoneMark Dry = Marks[i].Last;
			Dry.Release = FMath::Clamp(Marks[i].DryS / DryingS, 0.02f, 1.f);
			Place(Marks[i], Dry);
			continue;
		}
		if (UDecalComponent* Decal = Marks[i].Decal.Get()) { Decal->DestroyComponent(); }
		if (UStaticMeshComponent* Drop = Marks[i].Drop.Get()) { Drop->DestroyComponent(); }
		Marks.RemoveAt(i);
	}
}
