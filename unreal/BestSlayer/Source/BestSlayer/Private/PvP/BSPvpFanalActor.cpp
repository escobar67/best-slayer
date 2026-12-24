#include "PvP/BSPvpFanalActor.h"

#include "Arena/BSArenaActor.h"
#include "Arena/BSArenaLayout.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSPvpEffects.h"
#include "PvP/BSPvpHeroes.h"
#include "PvP/BSPvpMatchState.h"

namespace BSPvpFanalImpl
{
	const TCHAR* const RiftColor = TEXT("#9B4DFF");
	const TCHAR* const FillColor = TEXT("#8A96A8");
	const TCHAR* const RimColor = TEXT("#9FB4D8");

	/** Impact d'un coup : hauteur de lame au-dessus du centre du héros, plancher, écart au mur (cm). */
	constexpr double BladeUpCm = 25.0;
	constexpr double LowestCm = 40.0;
	constexpr double OffWallCm = 12.0;
	/** Coup au-delà du plafond : un choc de masse, sans la claque de wall_slam. */
	const TCHAR* const DullSound = TEXT("imp_tank_masse");

	/** Matière du modèle → matière de la Fonderie. */
	const TCHAR* MaterialFor(const FString& Name)
	{
		if (Name == TEXT("acier")) { return TEXT("MI_Fonderie_Acier"); }
		if (Name == TEXT("cuivre")) { return TEXT("MI_Fonderie_Rouille"); }
		if (Name == TEXT("fonte") || Name == TEXT("jauge")) { return TEXT("MI_Fonderie_PierreSombre"); }
		return TEXT("MI_Fonderie_Pierre");
	}

	/** Collision solide que les coups des héros trouvent : ils cherchent les corps de type WorldDynamic. */
	void Solidify(UPrimitiveComponent& Body)
	{
		Body.SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Body.SetCollisionObjectType(ECC_WorldDynamic);
		Body.SetCollisionResponseToAllChannels(ECR_Block);
		Body.SetCanEverAffectNavigation(true);
		Body.SetHiddenInGame(true);
	}
}

ABSPvpFanal::ABSPvpFanal()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void ABSPvpFanal::Raise(EBSPvpTeam InTeam, const FBSDebordementLayout& Layout, const FBSFanalLookConfig& InLook)
{
	Team = InTeam;
	Look = InLook;
	Animator = FBSFanalAnimator(Look);
	AddColliders(Layout);

	TArray<uint8> Bytes;
	TArray<FBSPvpModelPart> Parts;
	FString Error;
	const FString Path = FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("../models/pvp/prp_fanal.glb"));
	if (!FFileHelper::LoadFileToArray(Bytes, *Path))
	{
		Error = TEXT("fichier absent");
	}
	if (Error.IsEmpty() && BSPvpModel::Read(Bytes, Parts, Error))
	{
		Model.Build(Parts, Look);
		AddMeshes();
	}
	else
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Fanal : modèle %s illisible (%s)"), *Path, *Error);
	}

	const float Up = static_cast<float>(Look.LookScale.Z) * 100.f;
	FlameLamp = ABSPvpEffects::AddLamp(*this, ABSPvpEffects::Tint(Look.FlameLightColor), Look.FlameLightRangeM, true);
	RiftLamp = ABSPvpEffects::AddLamp(*this, ABSPvpEffects::Tint(BSPvpFanalImpl::RiftColor), Look.RiftLightRangeM);
	PoolLamp = ABSPvpEffects::AddLamp(*this, ABSPvpEffects::Tint(BSPvpFanalImpl::RiftColor), 8.f);
	PoolLamp->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	// Appoint froid côté arène et liseré de lune derrière : la tour garde son modelé quand sa flamme baisse
	FillLamp = ABSPvpEffects::AddLamp(*this, ABSPvpEffects::Tint(BSPvpFanalImpl::FillColor), 16.f);
	FillLamp->SetRelativeLocation(FVector(-450.f, 0.f, 350.f));
	RimLamp = ABSPvpEffects::AddLamp(*this, ABSPvpEffects::Tint(BSPvpFanalImpl::RimColor), 15.f);
	RimLamp->SetRelativeLocation(FVector(550.f, 0.f, 8.f * Up + 250.f));

	Effects = ABSPvpEffects::Ensure(*GetWorld());
	if (ABSPvpEffects* Fx = Effects.Get())
	{
		Fx->SetLayer(this, [this](const FVector& Eye, float Now, FBSVfxMesh& Solid, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
		{
			const FBSPvpFrame Foot = FBSPvpFrame::Upright(GetActorLocation(), GetActorRotation().Yaw);
			BSPvpFx::Fanal(Glow, Dust, Eye, Foot, Animator.GetPose(), Look, Model.Veins, Now);
			Model.Rubble(Solid, Foot, Animator.GetPose());
		});
	}
	ApplyPose();
}

void ABSPvpFanal::AddColliders(const FBSDebordementLayout& Layout)
{
	const int32 Side = BSPvpTeams::Index(Team);
	FVector Foot = FVector::ZeroVector;
	for (const FBSPvpCollider& C : Layout.Colliders)
	{
		if (C.Fanal == Side && C.Radius > 0.f)
		{
			Foot = BSArenaSpace::ToUnreal(FVector(C.Center.X, 0.0, C.Center.Z));
			DrumCm = C.Radius * 100.f;
		}
	}
	// L'axe −X du modèle regarde le centre de l'arène
	SetActorLocationAndRotation(Foot, FRotator(0.f, static_cast<float>(Foot.Rotation().Yaw), 0.f));
	int32 Count = 0;
	for (const FBSPvpCollider& C : Layout.Colliders)
	{
		if (C.Fanal != Side)
		{
			continue;
		}
		const FVector At = BSArenaSpace::ToUnreal(C.Center);
		const FName Name(*FString::Printf(TEXT("Corps%d"), Count++));
		if (C.Radius > 0.f)
		{
			// Prisme à 16 pans circonscrit, comme les socles de l'arène
			UProceduralMeshComponent* Drum = NewObject<UProceduralMeshComponent>(this, Name);
			Drum->bUseComplexAsSimpleCollision = false;
			Drum->SetupAttachment(RootComponent);
			Drum->RegisterComponent();
			Drum->SetWorldLocationAndRotation(At, FRotator::ZeroRotator);
			const float Reach = C.Radius * 100.f / FMath::Cos(PI / 16.f);
			const float HalfUp = static_cast<float>(C.Size.Y) * 50.f;
			TArray<FVector> Hull;
			for (int32 K = 0; K < 16; ++K)
			{
				const float Angle = 2.f * PI * K / 16.f;
				Hull.Add(FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, -HalfUp));
				Hull.Add(FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, HalfUp));
			}
			Drum->AddCollisionConvexMesh(Hull);
			BSPvpFanalImpl::Solidify(*Drum);
		}
		else
		{
			UBoxComponent* Box = NewObject<UBoxComponent>(this, Name);
			Box->SetupAttachment(RootComponent);
			Box->SetBoxExtent(FVector(C.Size.Z, C.Size.X, C.Size.Y) * 50.0, false);
			Box->RegisterComponent();
			Box->SetWorldLocationAndRotation(At, FRotator(0.f, BSArenaSpace::YawToUnreal(C.YawDeg), 0.f));
			BSPvpFanalImpl::Solidify(*Box);
		}
	}
}

bool ABSPvpFanal::CanReceiveHitFrom(const AActor& Attacker) const
{
	const UBSPvpHeroTag* By = UBSPvpHeroTag::Of(&Attacker);
	return By && By->Team != Team && CanReceiveHeroHit();
}

bool ABSPvpFanal::GetStrikePoint(const FVector& From, FVector& OutAt) const
{
	const FVector Axis = GetActorLocation();
	const FVector ToHero = (From - Axis).GetSafeNormal2D();
	const double Z = FMath::Max(From.Z + BSPvpFanalImpl::BladeUpCm, Axis.Z + BSPvpFanalImpl::LowestCm);
	// Contreforts et socle dépassent du fût : la surface vraiment touchée d'abord, le fût sinon (héros collé au mur)
	FHitResult Hit;
	const bool bWall = ActorLineTraceSingle(Hit, FVector(From.X, From.Y, Z), FVector(Axis.X, Axis.Y, Z), ECC_WorldDynamic, FCollisionQueryParams());
	OutAt = bWall && !Hit.bStartPenetrating ? FVector(Hit.ImpactPoint) : FVector(Axis.X, Axis.Y, Z) + ToHero * DrumCm;
	OutAt += ToHero * BSPvpFanalImpl::OffWallCm;
	return true;
}

void ABSPvpFanal::AddMeshes()
{
	Groups.Reset();
	for (int32 G = 0; G < static_cast<int32>(EBSFanalGroup::Count); ++G)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, FName(*FString::Printf(TEXT("Tour%d"), G)));
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->RegisterComponent();
		Groups.Add(Mesh);
	}
	for (const FBSFanalPiece& Piece : Model.Pieces)
	{
		UProceduralMeshComponent* Mesh = Groups[static_cast<int32>(Piece.Group)];
		// Ordre des sommets inversé : Unreal montre la face dont le tour va à l'opposé de (B − A) × (C − A)
		TArray<int32> Turned;
		Turned.Reserve(Piece.Triangles.Num());
		for (int32 I = 0; I + 2 < Piece.Triangles.Num(); I += 3)
		{
			Turned.Add(Piece.Triangles[I]);
			Turned.Add(Piece.Triangles[I + 2]);
			Turned.Add(Piece.Triangles[I + 1]);
		}
		// Tangente le long de U : les matières de la Fonderie portent un relief
		TArray<FProcMeshTangent> Tangents;
		Tangents.Reserve(Piece.Normals.Num());
		for (const FVector& N : Piece.Normals)
		{
			const FVector Along = FMath::Abs(N.Z) > 0.9 ? FVector::RightVector : FVector::CrossProduct(FVector::UpVector, N).GetSafeNormal();
			Tangents.Add(FProcMeshTangent(Along, false));
		}
		const int32 Section = Mesh->GetNumSections();
		Mesh->CreateMeshSection(Section, Piece.Points, Turned, Piece.Normals, Piece.UVs, TArray<FColor>(), Tangents, false);
		const FString Path = ABSArenaActor::MaterialPath(BSPvpFanalImpl::MaterialFor(Piece.Material));
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Mesh->SetMaterial(Section, Material);
		}
	}
}

FVector ABSPvpFanal::GetFlamePoint() const
{
	return FlameLamp ? FlameLamp->GetComponentLocation() : GetActorLocation();
}

void ABSPvpFanal::SetState(float HealthRatio, float Pressure)
{
	LastPressure = Pressure;
	Animator.SetHealthRatio(HealthRatio);
	Animator.SetPressure(Pressure);
}

void ABSPvpFanal::Fall()
{
	bFallen = true;
	Animator.SetHealthRatio(0.f);
	Animator.Collapse();
}

int32 ABSPvpFanal::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	AActor* Attacker = Packet.Source.Get();
	if (!CanReceiveHeroHit() || !Attacker || !OnStruck.IsBound())
	{
		return 0;
	}
	// Un coup vaut le même prix quel que soit le build (F-P10) : le chiffre affiché reste 1
	if (OnStruck.Execute(Team, Attacker) > 0.f)
	{
		return 1;
	}
	// Au-delà du plafond de coups par seconde (F-P10) : rien n'est perdu, mais la pierre répond quand même, en plus sourd
	FVector At;
	if (CanReceiveHitFrom(*Attacker) && GetStrikePoint(Attacker->GetActorLocation(), At))
	{
		if (ABSPvpEffects* Fx = Effects.Get()) { Fx->PlayCapped(At, Attacker->GetActorLocation() - At); }
		if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(BSPvpFanalImpl::DullSound, At); }
	}
	return 0;
}

void ABSPvpFanal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Animator.Tick(DeltaSeconds);
	ApplyPose();
}

void ABSPvpFanal::ApplyPose()
{
	const FBSFanalPose& Pose = Animator.GetPose();
	for (int32 G = 0; G < Groups.Num(); ++G)
	{
		const EBSFanalGroup Group = static_cast<EBSFanalGroup>(G);
		const bool bShown = Model.IsShown(Group, Pose);
		Groups[G]->SetVisibility(bShown);
		if (bShown)
		{
			const FBSPvpFrame F = Model.Place(Group, Pose);
			Groups[G]->SetRelativeLocationAndRotation(F.At, FRotationMatrix::MakeFromXZ(F.X, F.Z).Rotator());
		}
	}
	const ABSPvpEffects* Fx = Effects.Get();
	if (!Fx)
	{
		return;
	}
	const float Up = static_cast<float>(Look.LookScale.Z) * 100.f;
	const float Alive = 1.f - Pose.Collapse;
	const float Keep = 1.f - 0.6f * Pose.Collapse;
	const float Load = FMath::Clamp(LastPressure, 0.f, 1.f);
	FlameLamp->SetRelativeLocation(FVector(0.f, 0.f, (Pose.FlameY + 0.45f) * Up));
	Fx->Glow(FlameLamp, Pose.FlameLight);
	RiftLamp->SetRelativeLocation(FVector(0.f, 0.f, FMath::Max(Pose.RiftY - 0.8f, 0.6f) * Up));
	Fx->Glow(RiftLamp, Pose.RiftLight * Alive);
	Fx->Glow(PoolLamp, 4.f * Load * Keep);
	Fx->Glow(FillLamp, 5.f * FMath::Lerp(1.f, 0.45f, Pose.Collapse));
	Fx->Glow(RimLamp, 3.4f * FMath::Lerp(1.f, 0.35f, Pose.Collapse));
	if (bFallen && !bCrumbled && Model.IsShown(EBSFanalGroup::Stump, Pose))
	{
		bCrumbled = true;
		if (ABSPvpEffects* Burst = Effects.Get()) { Burst->PlayDust(GetActorLocation(), 750.f, 2.6f); }
	}
}
