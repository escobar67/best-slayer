#include "Presentation/BSRecyclerScraps.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSAssetPaths.h"
#include "Engine/CollisionProfile.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Presentation/BSArrivalFx.h"
#include "Presentation/BSBossStage.h"
#include "Vfx/BSVfxWorld.h"

namespace BSRecyclerScrapsDetail
{
	constexpr double ScrapCm = 100.0;

	/** Muret invisible du bord de l'arène : rien ne s'y pose, le morceau flotterait au milieu des arches. */
	bool IsUnseenWall(const FHitResult& Hit)
	{
		const UPrimitiveComponent* Wall = Hit.GetComponent();
		return Wall && Wall->GetName().StartsWith(TEXT("Muret"));
	}

	const TCHAR* const ScrapCube = TEXT("/Engine/BasicShapes/Cube.Cube");
}

ABSRecyclerScraps::ABSRecyclerScraps()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Racine")));
}

ABSRecyclerScraps* ABSRecyclerScraps::Find(UWorld& InWorld)
{
	for (TActorIterator<ABSRecyclerScraps> It(&InWorld); It; ++It)
	{
		if (IsValid(*It))
		{
			return *It;
		}
	}
	return nullptr;
}

ABSRecyclerScraps* ABSRecyclerScraps::Ensure(UWorld& InWorld, uint64 Seed, const FVector& CenterCm, float EdgeM)
{
	if (ABSRecyclerScraps* Placed = Find(InWorld))
	{
		return Placed;
	}
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), Json, Errors);
	if (Json.ArrayNum(TEXT("grand_recycleur.scraps.big")) == 0 || !Json.BoolOr(TEXT("grand_recycleur.scraps.enabled"), true))
	{
		return nullptr;
	}
	ABSRecyclerScraps* Scraps = InWorld.SpawnActor<ABSRecyclerScraps>(CenterCm, FRotator::ZeroRotator);
	if (Scraps)
	{
		Scraps->Cfg.Take(Json, TEXT("grand_recycleur.scraps"), TEXT("grand_recycleur.scraps"));
		Scraps->Build(Seed, EdgeM);
	}
	return Scraps;
}

// --- Pose dans l'arène ------------------------------------------------------------------------------------------------

void ABSRecyclerScraps::Build(uint64 Seed, float EdgeM)
{
	PlanSeed = BSScrapPlan::SeedOf(Seed);
	ArenaEdgeM = EdgeM;
	const auto Free = [this](const FVector2D& Pos, const FVector& SizeM, float YawRad) { return IsFree(Pos, SizeM, YawRad); };
	const auto Top = [this](const FVector2D& Pos, float& OutM) { return TopAt(Pos, OutM); };
	BSScrapPlan::FAround Around;
	Around.ClearM = Cfg.N(TEXT("center_clear_m"), 0.f);
	// Toutes les places d'abord : une épave déjà posée fausserait les contrôles des suivantes
	TArray<FBSScrapSpot> Spots = BSScrapPlan::PlanBig(PlanSeed, Cfg, Around, Free);
	TArray<FVector2D> Avoid;
	for (const FBSScrapSpot& Spot : Spots)
	{
		Avoid.Add(FVector2D(Spot.AtM.X, Spot.AtM.Y));
	}
	Spots.Append(BSScrapPlan::PlanFloor(PlanSeed, Cfg, Avoid, Free));
	Spots.Append(BSScrapPlan::PlanDecor(PlanSeed, Cfg, EdgeM, Top));
	for (const FBSScrapSpot& Spot : Spots)
	{
		AddPiece(Spot);
	}
	UE_LOG(LogBestSlayer, Log, TEXT("Grand Recycleur : %d morceaux posés dans l'arène"), Pieces.Num());
}

FTransform ABSRecyclerScraps::PlaceOf(const FBSScrapSpot& Spot) const
{
	using namespace BSRecyclerScrapsDetail;
	const bool bPerched = Spot.AtM.Z > 0.0;
	const double Z = bPerched ? Spot.AtM.Z : static_cast<double>(FloorM(FVector2D(Spot.AtM.X, Spot.AtM.Y)));
	const FQuat Turn = FQuat(FVector::UpVector, static_cast<double>(Spot.YawRad)) * FQuat(FVector::ForwardVector, static_cast<double>(Spot.TiltRad));
	return FTransform(Turn, GetActorLocation() + FVector(Spot.AtM.X, Spot.AtM.Y, Z) * ScrapCm, FVector(static_cast<double>(Spot.Scale)));
}

void ABSRecyclerScraps::AddPiece(const FBSScrapSpot& Spot)
{
	using namespace BSRecyclerScrapsDetail;
	FPiece Piece;
	Piece.Rest = PlaceOf(Spot);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *BSAssetPaths::PropMesh(FString::Printf(TEXT("res://assets/models/bosses/props/bos_prop_%s.glb"), *Spot.Model)),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		// Modèle pas encore importé : bloc de 1,6 × 1 × 0,8 m posé au sol
		Mesh = LoadObject<UStaticMesh>(nullptr, ScrapCube);
		Piece.Local = FTransform(FQuat::Identity, FVector(0, 0, 40), FVector(1.6, 1.0, 0.8));
	}
	Meshes.AddUnique(Mesh);
	UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(this);
	Visual->SetMobility(EComponentMobility::Movable);
	Visual->SetupAttachment(GetRootComponent());
	Visual->SetStaticMesh(Mesh);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetLightingChannels(true, true, false); // éclairé comme les corps
	Visual->RegisterComponent();
	Piece.Visual = Visual;
	if (Spot.bBig)
	{
		UBoxComponent* Solid = NewObject<UBoxComponent>(this);
		Solid->SetMobility(EComponentMobility::Movable);
		Solid->SetupAttachment(GetRootComponent());
		Solid->SetBoxExtent(Spot.SizeM * (ScrapCm * 0.5));
		// Comme un mur : les ennemis projetés contre l'épave sont étourdis, et on peut monter dessus
		Solid->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Solid->SetCanEverAffectNavigation(true);
		Solid->RegisterComponent();
		Piece.Solid = Solid;
	}
	SetPose(Piece, Piece.Rest);
	SetSolid(Piece, true);
	Pieces.Add(Piece);
}

void ABSRecyclerScraps::SetPose(const FPiece& Piece, const FTransform& Pose) const
{
	if (UStaticMeshComponent* Visual = Piece.Visual.Get())
	{
		Visual->SetWorldTransform(Piece.Local * Pose);
	}
}

void ABSRecyclerScraps::SetSolid(const FPiece& Piece, bool bOn) const
{
	UBoxComponent* Solid = Piece.Solid.Get();
	if (!Solid)
	{
		return;
	}
	if (bOn)
	{
		Solid->SetWorldLocationAndRotation(Piece.Rest.GetLocation() + FVector(0, 0, Solid->GetUnscaledBoxExtent().Z), Piece.Rest.GetRotation());
	}
	const ECollisionEnabled::Type Wanted = bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
	if (Solid->GetCollisionEnabled() != Wanted)
	{
		Solid->SetCollisionEnabled(Wanted);
	}
}

bool ABSRecyclerScraps::IsSolid() const
{
	for (const FPiece& Piece : Pieces)
	{
		if (const UBoxComponent* Solid = Piece.Solid.Get(); Solid && Solid->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		{
			return true;
		}
	}
	return false;
}

// --- Assemblage -------------------------------------------------------------------------------------------------------

TArray<FBSScrapHome> ABSRecyclerScraps::GetHomes() const
{
	TArray<FBSScrapHome> Homes;
	for (const FPiece& Piece : Pieces)
	{
		FBSScrapHome Home;
		Home.At = Piece.Rest.GetLocation();
		Home.bBig = Piece.Solid.IsValid();
		Homes.Add(Home);
	}
	return Homes;
}

void ABSRecyclerScraps::Hold(int32 Index, const FBSScrapPose& Pose)
{
	if (!Pieces.IsValidIndex(Index))
	{
		return;
	}
	if (Flights.Num() > 0)
	{
		// Un second Recycleur pendant une retombée : l'assemblage prend la main
		Flights.Reset();
		SetActorTickEnabled(false);
	}
	const FPiece& Piece = Pieces[Index];
	SetSolid(Piece, false);
	const FQuat Turn = FQuat(Pose.Axis, static_cast<double>(Pose.TurnRad)) * Piece.Rest.GetRotation();
	SetPose(Piece, FTransform(Turn, Pose.At, Piece.Rest.GetScale3D() * static_cast<double>(Pose.Scale)));
	if (UStaticMeshComponent* Visual = Piece.Visual.Get(); Visual && Visual->IsVisible() != Pose.bVisible)
	{
		Visual->SetVisibility(Pose.bVisible);
	}
}

void ABSRecyclerScraps::Swallow()
{
	Flights.Reset();
	SetActorTickEnabled(false);
	for (const FPiece& Piece : Pieces)
	{
		SetSolid(Piece, false);
		if (UStaticMeshComponent* Visual = Piece.Visual.Get())
		{
			Visual->SetVisibility(false);
		}
	}
}

// --- Retombée ---------------------------------------------------------------------------------------------------------

void ABSRecyclerScraps::Scatter(const FVector& Center)
{
	using namespace BSRecyclerScrapsDetail;
	++Scatters;
	BSScrapPlan::FAround Around;
	const FVector Local = (Center - GetActorLocation()) / ScrapCm;
	Around.CenterM = FVector2D(Local.X, Local.Y);
	Around.R0 = Cfg.N(TEXT("scatter_radius.0"), 6.f);
	Around.R1 = Cfg.N(TEXT("scatter_radius.1"), 18.f);
	Around.AvoidM = Cfg.N(TEXT("hero_clearance_m"), 3.f);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* Hero = It->IsValid() ? (*It)->GetPawn() : nullptr)
		{
			const FVector At = (Hero->GetActorLocation() - GetActorLocation()) / ScrapCm;
			Around.Avoid.Add(FVector2D(At.X, At.Y));
		}
	}
	// Jamais collée aux murs
	const double Half = static_cast<double>(ArenaEdgeM) - 3.0;
	const TArray<FBSScrapSpot> Spots = BSScrapPlan::PlanBig(PlanSeed + 7919ull * static_cast<uint64>(Scatters), Cfg, Around,
		[this, Half](const FVector2D& Pos, const FVector& SizeM, float YawRad)
		{
			return FMath::Abs(Pos.X) < Half && FMath::Abs(Pos.Y) < Half && IsFree(Pos, SizeM, YawRad);
		});
	const float DurationS = Cfg.N(TEXT("scatter_flight_s"), 1.2f);
	const float ApexCm = Cfg.N(TEXT("scatter_apex_m"), 6.f) * 100.f;
	Flights.Reset();
	int32 Big = 0;
	for (int32 I = 0; I < Pieces.Num(); ++I)
	{
		FPiece& Piece = Pieces[I];
		FFlight Flight;
		Flight.Index = I;
		Flight.From = FTransform(Piece.Rest.GetRotation(), Center + FVector(0, 0, 220), Piece.Rest.GetScale3D() * 0.6);
		Flight.Turns = 1.f + static_cast<float>(I % 3);
		if (Piece.Solid.IsValid())
		{
			// La place est cherchée par modèle, dans l'ordre des épaves ; sans place libre, elle revient où elle était
			for (const FBSScrapSpot& Spot : Spots)
			{
				if (Spot.Model == Cfg.Json.TextOr(FBSFlatJson::Key(FString(TEXT("big")), Big) + TEXT(".model"), FString()))
				{
					Piece.Rest = PlaceOf(Spot);
				}
			}
			Flight.DurationS = DurationS + 0.15f * static_cast<float>(Big);
			Flight.ApexCm = ApexCm;
			++Big;
		}
		else
		{
			Flight.DurationS = DurationS * 1.3f + 0.08f * static_cast<float>(I);
			Flight.ApexCm = ApexCm * 1.4f;
		}
		Flight.To = Piece.Rest;
		Flights.Add(Flight);
		SetPose(Piece, Flight.From);
		if (UStaticMeshComponent* Visual = Piece.Visual.Get())
		{
			Visual->SetVisibility(true);
		}
	}
	SetActorTickEnabled(true);
}

void ABSRecyclerScraps::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 I = Flights.Num() - 1; I >= 0; --I)
	{
		FFlight& Flight = Flights[I];
		Flight.Age += DeltaSeconds;
		const double U = FMath::Clamp(static_cast<double>(Flight.Age / FMath::Max(Flight.DurationS, 0.05f)), 0.0, 1.0);
		if (U >= 1.0)
		{
			const FFlight Done = Flight;
			Flights.RemoveAt(I);
			Land(Done);
			continue;
		}
		const FQuat Tumble(FVector(1.0, 0.35 * static_cast<double>(Flight.Turns), 0.0).GetSafeNormal(), UE_DOUBLE_TWO_PI * static_cast<double>(Flight.Turns) * (1.0 - U));
		const FVector At = FMath::Lerp(Flight.From.GetLocation(), Flight.To.GetLocation(), U) + FVector(0, 0, 4.0 * static_cast<double>(Flight.ApexCm) * U * (1.0 - U));
		const FQuat Turn = Tumble * FQuat::Slerp(Flight.From.GetRotation(), Flight.To.GetRotation(), U);
		SetPose(Pieces[Flight.Index], FTransform(Turn, At, FMath::Lerp(Flight.From.GetScale3D(), Flight.To.GetScale3D(), FMath::Min(U * 3.0, 1.0))));
	}
	if (Flights.Num() == 0)
	{
		SetActorTickEnabled(false);
	}
}

void ABSRecyclerScraps::Land(const FFlight& Flight)
{
	const FPiece& Piece = Pieces[Flight.Index];
	SetPose(Piece, Flight.To);
	const FVector At = Flight.To.GetLocation();
	if (!Piece.Solid.IsValid())
	{
		if (ABSVfxWorld* Dusty = ABSVfxWorld::Find(this))
		{
			Dusty->Play(At, 0.8f, [this, &At](FBSVfxSim& Sim, const FBSVfxConfig& Fx) { BSArrivalFx::ScrapLand(Sim, Fx, Cfg, At); });
		}
		return;
	}
	SetSolid(Piece, true);
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
	{
		Audio->PlayEvent(Cfg.S(TEXT("land_sound")), At);
	}
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>())
	{
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const bool bNear = PC && PC->GetPawn() && FVector::Dist(PC->GetPawn()->GetActorLocation(), At) < 1400.0;
		Stage->AddShake(Cfg.N(TEXT("land_shake"), 0.3f) * (bNear ? 1.f : 0.4f));
	}
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->Play(At, 1.5f, [this, &At](FBSVfxSim& Sim, const FBSVfxConfig& Fx) { BSArrivalFx::ScrapLand(Sim, Fx, Cfg, At); });
	}
}

// --- Lecture du décor -------------------------------------------------------------------------------------------------

bool ABSRecyclerScraps::IsFree(const FVector2D& Pos, const FVector& SizeM, float YawRad) const
{
	using namespace BSRecyclerScrapsDetail;
	const UWorld* W = GetWorld();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSRecyclerFree), false, this);
	const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	const double Pad = static_cast<double>(Cfg.N(TEXT("passage_m"), 3.f)) * 0.5;
	const FQuat Turn(FVector::UpVector, static_cast<double>(YawRad));
	const FVector Base = GetActorLocation() + FVector(Pos.X, Pos.Y, 0.0) * ScrapCm;
	if (W->OverlapAnyTestByObjectType(Base + FVector(0, 0, 115), Turn, Walls,
			FCollisionShape::MakeBox(FVector(SizeM.X * 0.5 + Pad, SizeM.Y * 0.5 + Pad, 1.0) * ScrapCm), Params))
	{
		return false;
	}
	const double Tolerance = static_cast<double>(Cfg.N(TEXT("ground_tolerance_m"), 0.15f)) * ScrapCm;
	const FVector2D Corners[] = {FVector2D(0, 0), FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)};
	for (const FVector2D& Corner : Corners)
	{
		const FVector At = Base + Turn.RotateVector(FVector(Corner.X * SizeM.X, Corner.Y * SizeM.Y, 0.0) * (ScrapCm * 0.5));
		FHitResult Hit;
		if (!W->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 60), At - FVector(0, 0, 200), Walls, Params)
			|| FMath::Abs(Hit.ImpactPoint.Z - GetActorLocation().Z) > Tolerance || Hit.ImpactNormal.Z < 0.98)
		{
			return false;
		}
	}
	return true;
}

float ABSRecyclerScraps::FloorM(const FVector2D& Pos) const
{
	using namespace BSRecyclerScrapsDetail;
	const FVector At = GetActorLocation() + FVector(Pos.X, Pos.Y, 0.0) * ScrapCm;
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 60), At - FVector(0, 0, 200), FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionQueryParams(SCENE_QUERY_STAT(BSRecyclerFloor), false, this));
	return bHit ? static_cast<float>((Hit.ImpactPoint.Z - GetActorLocation().Z) / ScrapCm) : 0.f;
}

bool ABSRecyclerScraps::TopAt(const FVector2D& Pos, float& OutM) const
{
	using namespace BSRecyclerScrapsDetail;
	const FVector At = GetActorLocation() + FVector(Pos.X, Pos.Y, 0.0) * ScrapCm;
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, static_cast<double>(Cfg.N(TEXT("decor_probe_m"), 40.f)) * ScrapCm), At - FVector(0, 0, 400),
			FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(BSRecyclerTop), false, this))
		|| Hit.ImpactNormal.Z < 0.85 || IsUnseenWall(Hit))
	{
		return false;
	}
	OutM = FMath::Max(static_cast<float>((Hit.ImpactPoint.Z - GetActorLocation().Z) / ScrapCm), 0.01f);
	return true;
}
