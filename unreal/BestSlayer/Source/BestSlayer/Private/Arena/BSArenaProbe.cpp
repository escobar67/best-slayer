#include "Arena/BSArenaProbe.h"

#include "AIController.h"
#include "Arena/BSArenaActor.h"
#include "BestSlayer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealClient.h"

namespace
{
	/** Position d'Unreal (cm) → point au sol de Godot (x, z en m). */
	FVector2D ToGodotXZ(const FVector& P)
	{
		return FVector2D(P.Y / 100.0, -P.X / 100.0);
	}

	TSharedPtr<FJsonValue> Vec(const FVector& V)
	{
		TArray<TSharedPtr<FJsonValue>> A;
		A.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(V.X)));
		A.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(V.Y)));
		A.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(V.Z)));
		return MakeShared<FJsonValueArray>(A);
	}

	constexpr float AgentTimeout = 30.f;
	constexpr float ReachRadiusCm = 260.f;
	constexpr float ShotSettle = 3.f;
	/** Hors de la cour : le héros y attend quand on mesure la navigation. */
	const FVector HeroParking(0.f, 0.f, -5000.f);

	/**
	 * Seule l'arène compte pour la navigation mesurée. Captures du 2026-12-21 : les traversées passant par le centre
	 * allongeaient de 3 cm (4503 au lieu de 4500) et les 13 trajets vers le centre échouaient, soit un corps de 40 à 50 cm
	 * posé au départ (héros, spectateur ou PlayerStart) qui y perçait la navigation.
	 */
	int32 MuteNavigation(AActor* Actor)
	{
		int32 Muted = 0;
		Actor->ForEachComponent<UPrimitiveComponent>(false, [Actor, &Muted](UPrimitiveComponent* C)
		{
			if (UShapeComponent* Shape = Cast<UShapeComponent>(C))
			{
				Shape->bDynamicObstacle = false;
			}
			if (C->CanEverAffectNavigation())
			{
				UE_LOG(LogBestSlayer, Log, TEXT("Validation : %s.%s ne compte plus pour la navigation"), *Actor->GetName(), *C->GetName());
				C->SetCanEverAffectNavigation(false);
				++Muted;
			}
		});
		return Muted;
	}
}

ABSArenaProbeGameMode::ABSArenaProbeGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
}

void ABSArenaProbeGameMode::StartPlay()
{
	Super::StartPlay();
	GetWorld()->SpawnActor<ABSArenaProbeRunner>();
}

ABSArenaProbeRunner::ABSArenaProbeRunner()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

FString ABSArenaProbeRunner::OutDir() const
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("ArenaProbe"));
}

void ABSArenaProbeRunner::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	for (TActorIterator<ABSArenaActor> It(World); It; ++It)
	{
		Arena = *It;
		break;
	}
	if (!Arena)
	{
		Arena = World->SpawnActor<ABSArenaActor>();
	}

	// Mesures de la partie courte : capsule du héros et de l'ennemi de Godot (player.tscn, enemy.tscn), vitesses des JSON
	if (const UBSGameDataSubsystem* Data = GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>())
	{
		if (const FBSHeroData* H = Data->FindHero(TEXT("fantassin")))
		{
			HeroSpeed = H->MoveSpeed * 100.f;
		}
		if (const FBSEnemyData* E = Data->FindEnemy(TEXT("faucheur")))
		{
			EnemySpeed = E->Speed * 100.f;
		}
		const FBSCameraData& C = Data->GetData().Camera;
		if (C.Distance > 0.f)
		{
			CamDistance = C.Distance * 100.f;
			CamPivot = C.PivotHeight * 100.f;
			CamPitch = C.PitchDeg;
			CamShoulder = C.ShoulderOffset * 100.f;
		}
	}

	Report = MakeShared<FJsonObject>();
	Report->SetStringField(TEXT("map"), Arena->MapId.ToString());
	Report->SetNumberField(TEXT("hero_speed_cm_s"), HeroSpeed);
	Report->SetNumberField(TEXT("enemy_speed_cm_s"), EnemySpeed);
	TArray<TSharedPtr<FJsonValue>> Errors;
	for (const FString& E : Arena->GetBuildErrors())
	{
		Errors.Add(MakeShared<FJsonValueString>(E));
	}
	Report->SetArrayField(TEXT("build_errors"), Errors);

	const FBSArenaLayout& L = Arena->GetLayout();
	if (L.Plinths.Num() > 0)
	{
		const FVector2D P = L.Plinths[0].Pos;
		Runs.Add(FRun{TEXT("socle_sans_saut"), P + FVector2D(0, 4.f), FVector2D(0, -1), 1.6f});
		Runs.Add(FRun{TEXT("socle_saut"), P + FVector2D(0, 4.f), FVector2D(0, -1), 0.75f, 0.1f, 1.2f});
	}
	Runs.Insert(FRun{TEXT("muret_nord"), FVector2D(0, 0), FVector2D(0, -1), 4.5f}, 0);
	Runs.Insert(FRun{TEXT("muret_est"), FVector2D(0, 0), FVector2D(1, 0), 4.5f}, 1);
	if (L.Islands.Num() > 0)
	{
		const FVector2D I = L.Islands[0].Pos;
		const FVector2D Start = I + FVector2D(-4.f, -3.f);
		Runs.Add(FRun{TEXT("ilot_glisse"), Start, (I - Start).GetSafeNormal(), 1.8f});
	}

	Shots = {
		{TEXT("camera-centre-nord"), FVector2D(0, 0), 0.f},
		{TEXT("camera-centre-est"), FVector2D(0, 0), 90.f},
		{TEXT("camera-socle"), L.Plinths.Num() > 0 ? L.Plinths[0].Pos + FVector2D(0, 5.f) : FVector2D(0, 5), 0.f},
		{TEXT("camera-ilot"), L.Islands.Num() > 0 ? L.Islands[0].Pos + FVector2D(-5.f, -1.f) : FVector2D(0, 0), 90.f},
		{TEXT("camera-porte-boss"), FVector2D(Arena->GetBossDoor().GetLocation().Y / 100.0, -10.f), 0.f},
		{TEXT("camera-diagonale"), FVector2D(-15.f, 15.f), 45.f},
		{TEXT("vue-large"), FVector2D(0, 0), 0.f, true},
	};

	Hero = SpawnBody(Arena->GetHeroStart().GetLocation(), HeroRadius, HeroHalfHeight, HeroSpeed, FLinearColor(0.35f, 0.36f, 0.4f));
	if (Hero)
	{
		Hero->GetCharacterMovement()->JumpZVelocity = JumpVelocity;
		Hero->GetCharacterMovement()->GravityScale = GravityScale;
		Hero->GetCharacterMovement()->MaxAcceleration = 6000.f;   // hero_controller.json > movement > acceleration (60 m/s²)
		Hero->GetCharacterMovement()->BrakingDecelerationWalking = 6000.f;
		// pas au départ : la navigation se construit là, et les 13 trajets des portes y mènent
		Hero->GetCharacterMovement()->DisableMovement();
		Hero->TeleportTo(HeroParking, FRotator::ZeroRotator, false, true);
	}
	int32 Muted = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (*It != Arena && !It->GetClass()->GetName().Contains(TEXT("Volume")))   // le volume de navigation garde son rôle
		{
			Muted += MuteNavigation(*It);
		}
	}
	Report->SetNumberField(TEXT("nav_muted_components"), Muted);
	Camera = World->SpawnActor<ACameraActor>();
	Camera->GetCameraComponent()->SetFieldOfView(102.f);   // 70° vertical de Godot en 16:9
	Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetViewTarget(Camera);
	}
	PlaceCamera(FShot{TEXT("depart"), FVector2D(0, 0), 0.f, true});
	IFileManager::Get().MakeDirectory(*OutDir(), true);
	StartPhase(EPhase::WaitNav);
}

ACharacter* ABSArenaProbeRunner::SpawnBody(const FVector& Ground, float Radius, float HalfHeight, float Speed, const FLinearColor& Tint)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ACharacter* C = GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(), Ground + FVector(0, 0, HalfHeight + 2.f), FRotator::ZeroRotator, Params);
	if (!C)
	{
		return nullptr;
	}
	C->GetCapsuleComponent()->SetCapsuleSize(Radius, HalfHeight);
	UCharacterMovementComponent* Move = C->GetCharacterMovement();
	Move->MaxWalkSpeed = Speed;
	Move->bOrientRotationToMovement = true;
	Move->bUseRVOAvoidance = false;
	C->bUseControllerRotationYaw = false;
	// silhouette grise à l'échelle (le vrai modèle vient d'une autre étape) : visible sur les captures
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(C);
		Body->SetStaticMesh(Cyl);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetupAttachment(C->GetCapsuleComponent());
		Body->SetRelativeScale3D(FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, HalfHeight * 2.f / 100.f));
		Body->RegisterComponent();
		if (UMaterialInstanceDynamic* Mid = Body->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Tint);
		}
	}
	MuteNavigation(C);
	AAIController* Ctrl = GetWorld()->SpawnActor<AAIController>();
	Ctrl->Possess(C);
	return C;
}

void ABSArenaProbeRunner::StartPhase(EPhase Next)
{
	Phase = Next;
	PhaseTime = 0.f;
	Index = 0;
	bStepStarted = false;
	UE_LOG(LogBestSlayer, Log, TEXT("Validation de l'arène : phase %d"), static_cast<int32>(Next));
}

void ABSArenaProbeRunner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	PhaseTime += DeltaSeconds;
	switch (Phase)
	{
	case EPhase::WaitNav: TickWaitNav(DeltaSeconds); break;
	case EPhase::PlayerRuns: TickRuns(DeltaSeconds); break;
	case EPhase::Agents: TickAgents(DeltaSeconds, false); break;
	case EPhase::Crossings: TickAgents(DeltaSeconds, true); break;
	case EPhase::Shots: TickShots(DeltaSeconds); break;
	default: break;
	}
}

void ABSArenaProbeRunner::TickWaitNav(float Dt)
{
	// Navigation construite autour de l'invocateur de l'arène : « plus de construction en cours » ne suffit pas (PC du
	// 2026-12-21, lot bcaf4c1d : 13 trajets porte → centre refusés, les tuiles n'étaient pas encore toutes là alors que
	// les traversées, lancées plus tard, passaient). On attend donc que TOUS les trajets mesurés existent en entier
	// (chemin complet, pas partiel), vérifiés deux fois de suite à 0,5 s d'écart ; au plus 60 s.
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const bool bBuilding = Nav && Nav->IsNavigationBuildInProgress();
	int32 Ready = 0, Total = 0;
	if (Nav && PhaseTime > 3.f && !bBuilding && PhaseTime - LastNavCheck >= 0.5f)
	{
		LastNavCheck = PhaseTime;
		const FBSArenaLayout& L = Arena->GetLayout();
		TArray<TPair<FVector2D, FVector2D>> Trips;
		for (const FVector2D& Gate : L.GatePoints)
		{
			Trips.Add({Gate, L.HeroStart});
		}
		const float G = L.GameplayHalf, D = G * 0.71f;
		Trips.Append({{FVector2D(0, -G), FVector2D(0, G)}, {FVector2D(G, 0), FVector2D(-G, 0)},
		              {FVector2D(D, D), FVector2D(-D, -D)}, {FVector2D(-D, D), FVector2D(D, -D)}});
		for (const TPair<FVector2D, FVector2D>& T : Trips)
		{
			++Total;
			const FVector A = BSArenaSpace::GroundToUnreal(T.Key) + FVector(0, 0, 50.f);
			const FVector B = BSArenaSpace::GroundToUnreal(T.Value) + FVector(0, 0, 50.f);
			const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), A, B);
			if (Path && Path->IsValid() && !Path->IsPartial())
			{
				++Ready;
			}
		}
		NavReadyStreak = (Ready == Total) ? NavReadyStreak + 1 : 0;
		LastNavReady = Ready;
		LastNavTotal = Total;
	}
	if (NavReadyStreak >= 2 || PhaseTime > 60.f)
	{
		Report->SetNumberField(TEXT("nav_wait_s"), PhaseTime);
		Report->SetBoolField(TEXT("nav_present"), Nav && Nav->GetDefaultNavDataInstance() != nullptr);
		Report->SetNumberField(TEXT("nav_paths_ready"), LastNavReady);
		Report->SetNumberField(TEXT("nav_paths_total"), LastNavTotal);
		if (NavReadyStreak < 2)
		{
			bAllOk = false;   // la navigation n'a jamais couvert toute la cour : échec, même si la suite passe
			UE_LOG(LogBestSlayer, Error, TEXT("Validation : navigation incomplète après 60 s (%d / %d trajets)"), LastNavReady, LastNavTotal);
			// Qui troue la navigation au départ du héros (tous les trajets refusés y mènent) : composants proches qui comptent
			const FBox Near = FBox::BuildAABB(BSArenaSpace::GroundToUnreal(Arena->GetLayout().HeroStart), FVector(200.f, 200.f, 250.f));
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				It->ForEachComponent<UPrimitiveComponent>(false, [&Near, &It](const UPrimitiveComponent* C)
				{
					if (C->IsRegistered() && C->CanEverAffectNavigation() && C->Bounds.GetBox().Intersect(Near))
					{
						UE_LOG(LogBestSlayer, Warning, TEXT("Validation : près du départ, %s.%s (%s) compte pour la navigation, collision %d, boîte %s"),
							*It->GetName(), *C->GetName(), *C->GetClass()->GetName(), static_cast<int32>(C->GetCollisionEnabled()),
							*C->Bounds.GetBox().ToString());
					}
				});
			}
		}
		if (Hero)
		{
			Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		StartPhase(EPhase::PlayerRuns);
	}
}

void ABSArenaProbeRunner::TickRuns(float Dt)
{
	if (!Hero || Index >= Runs.Num())
	{
		Report->SetArrayField(TEXT("hero_moves"), RunResults);
		StartPhase(EPhase::Agents);
		StartAgents(false);
		return;
	}
	const FRun& Run = Runs[Index];
	const FBSArenaLayout& L = Arena->GetLayout();
	if (!bStepStarted)
	{
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->TeleportTo(BSArenaSpace::GroundToUnreal(Run.StartG) + FVector(0, 0, HeroHalfHeight + 2.f),
			FVector(BSArenaSpace::GroundToUnreal(Run.DirG)).Rotation(), false, true);
		bStepStarted = true;
		bJumped = false;
		PhaseTime = 0.f;
		return;
	}
	const FVector Dir = BSArenaSpace::GroundToUnreal(Run.DirG).GetSafeNormal();
	if (PhaseTime <= Run.Duration)
	{
		Hero->AddMovementInput(Dir, 1.f);
		if (Run.JumpAt >= 0.f && !bJumped && PhaseTime >= Run.JumpAt)
		{
			Hero->Jump();
			bJumped = true;
		}
		return;
	}
	Hero->StopJumping();
	if (PhaseTime <= Run.Duration + Run.Settle)
	{
		return;
	}

	// Mesure
	const FVector P = Hero->GetActorLocation();
	const FBSArenaNavigation Nav(L);
	const float Clear = Nav.Clearance(ToGodotXZ(P)) * 100.f;
	const FVector Start = BSArenaSpace::GroundToUnreal(Run.StartG);
	bool bOk = true;
	FString Note;
	const float FootZ = P.Z - HeroHalfHeight;
	if (Run.Name.StartsWith(TEXT("muret")))
	{
		const float Expect = (L.Half * 100.f) - HeroRadius;
		const float Along = FVector::DotProduct(P, Dir);
		bOk = FMath::Abs(Along - Expect) <= 6.f && FMath::Abs(FootZ) < 8.f;
		Note = FString::Printf(TEXT("arrêt à %.1f cm de la face du muret (attendu : contact, rayon %.0f cm)"), L.Half * 100.f - Along, HeroRadius);
	}
	else if (Run.Name == TEXT("socle_sans_saut"))
	{
		bOk = FootZ < 8.f && Clear >= HeroRadius - 3.f;
		Note = FString::Printf(TEXT("pied à %.1f cm du sol, %.1f cm du bord du socle"), FootZ, Clear);
	}
	else if (Run.Name == TEXT("socle_saut"))
	{
		const float Top = L.Plinths[0].Height * 100.f;
		bOk = FMath::Abs(FootZ - Top) < 8.f;
		Note = FString::Printf(TEXT("pied à %.1f cm (dessus du socle : %.0f cm)"), FootZ, Top);
	}
	else
	{
		const float Moved = FVector::Dist2D(P, Start);
		bOk = Clear >= HeroRadius - 3.f && Moved >= 150.f;
		Note = FString::Printf(TEXT("parcouru %.0f cm, distance à l'obstacle %.1f cm (rayon %.0f)"), Moved, Clear, HeroRadius);
	}
	bAllOk &= bOk;
	TSharedPtr<FJsonObject> R = MakeShared<FJsonObject>();
	R->SetStringField(TEXT("name"), Run.Name);
	R->SetBoolField(TEXT("ok"), bOk);
	R->SetStringField(TEXT("note"), Note);
	R->SetField(TEXT("end_cm"), Vec(P));
	RunResults.Add(MakeShared<FJsonValueObject>(R));
	UE_LOG(LogBestSlayer, Log, TEXT("Validation : %s %s (%s)"), *Run.Name, bOk ? TEXT("OK") : TEXT("ÉCHEC"), *Note);
	++Index;
	bStepStarted = false;
}

void ABSArenaProbeRunner::StartAgents(bool bCrossings)
{
	const FBSArenaLayout& L = Arena->GetLayout();
	const FBSArenaNavigation Grid(L);
	Agents.Reset();
	if (Hero)
	{
		// hors du passage : l'arène se mesure seule, sans corps à contourner au but des trajets
		Hero->GetCharacterMovement()->DisableMovement();
		Hero->TeleportTo(HeroParking, FRotator::ZeroRotator, false, true);
	}
	TArray<TPair<FVector2D, FVector2D>> Trips;
	if (bCrossings)
	{
		const float G = L.GameplayHalf;
		const float D = G * 0.71f;
		Trips = {{FVector2D(0, -G), FVector2D(0, G)}, {FVector2D(G, 0), FVector2D(-G, 0)},
		         {FVector2D(D, D), FVector2D(-D, -D)}, {FVector2D(-D, D), FVector2D(D, -D)}};
	}
	else
	{
		for (const FVector2D& Gate : L.GatePoints)
		{
			Trips.Add({Gate, L.HeroStart});
		}
	}
	for (int32 i = 0; i < Trips.Num(); ++i)
	{
		FAgent A;
		A.Name = FString::Printf(TEXT("%s (%.1f, %.1f) → (%.1f, %.1f)"), bCrossings ? TEXT("traversée") : TEXT("porte"),
			Trips[i].Key.X, Trips[i].Key.Y, Trips[i].Value.X, Trips[i].Value.Y);
		A.Goal = BSArenaSpace::GroundToUnreal(Trips[i].Value);
		A.Body = SpawnBody(BSArenaSpace::GroundToUnreal(Trips[i].Key), EnemyRadius, EnemyHalfHeight, EnemySpeed, FLinearColor(0.6f, 0.08f, 0.06f));
		float GridLen = 0.f;
		Grid.IsReachable(Trips[i].Key, Trips[i].Value, EnemyRadius / 100.f, &GridLen);
		A.GridPathLength = GridLen * 100.f;
		if (A.Body.IsValid())
		{
			if (bCrossings)
			{
				// les 4 traversées, de même longueur et lancées ensemble, se croisent au centre au même instant ;
				// sans évitement (désactivé pour rester déterministe) elles s'y bloqueraient l'une l'autre.
				// Chaque traversée mesure l'arène seule : les agents s'ignorent, l'arène les bloque toujours.
				A.Body->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			}
			A.Last = A.Body->GetActorLocation();
			if (AAIController* Ctrl = Cast<AAIController>(A.Body->GetController()))
			{
				const EPathFollowingRequestResult::Type Res = Ctrl->MoveToLocation(A.Goal, bCrossings ? 50.f : 120.f, false, true, true, false);
				A.bRequestOk = Res != EPathFollowingRequestResult::Failed;
				if (const UPathFollowingComponent* PF = Ctrl->GetPathFollowingComponent())
				{
					if (PF->GetPath().IsValid())
					{
						A.NavPathLength = PF->GetPath()->GetLength();
					}
				}
			}
		}
		Agents.Add(A);
	}
}

void ABSArenaProbeRunner::TickAgents(float Dt, bool bCrossings)
{
	bool bAllDone = true;
	for (FAgent& A : Agents)
	{
		if (!A.Body.IsValid() || A.ReachedAt >= 0.f)
		{
			continue;
		}
		const FVector P = A.Body->GetActorLocation();
		A.Travelled += FVector::Dist2D(P, A.Last);
		const float Speed = FVector::Dist2D(P, A.Last) / FMath::Max(Dt, 1e-3f);
		A.Last = P;
		if (FVector::Dist2D(P, A.Goal) <= ReachRadiusCm)
		{
			A.ReachedAt = PhaseTime;
			continue;
		}
		A.StuckFor = (PhaseTime > 1.f && Speed < 30.f) ? A.StuckFor + Dt : 0.f;
		A.MaxStuck = FMath::Max(A.MaxStuck, A.StuckFor);
		bAllDone = false;
	}
	if (!bAllDone && PhaseTime < AgentTimeout)
	{
		return;
	}
	const FBSArenaNavigation Nav(Arena->GetLayout());
	for (FAgent& A : Agents)
	{
		const bool bOk = A.bRequestOk && A.ReachedAt >= 0.f && A.MaxStuck < 1.5f;
		bAllOk &= bOk;
		TSharedPtr<FJsonObject> R = MakeShared<FJsonObject>();
		R->SetStringField(TEXT("name"), A.Name);
		R->SetBoolField(TEXT("ok"), bOk);
		R->SetBoolField(TEXT("path_request_ok"), A.bRequestOk);
		R->SetNumberField(TEXT("reached_s"), A.ReachedAt);
		R->SetNumberField(TEXT("travelled_cm"), FMath::RoundToFloat(A.Travelled));
		R->SetNumberField(TEXT("nav_path_cm"), FMath::RoundToFloat(A.NavPathLength));
		R->SetNumberField(TEXT("grid_path_cm"), FMath::RoundToFloat(A.GridPathLength));
		R->SetNumberField(TEXT("max_stuck_s"), A.MaxStuck);
		if (A.Body.IsValid())
		{
			R->SetNumberField(TEXT("end_clearance_cm"), FMath::RoundToFloat(Nav.Clearance(ToGodotXZ(A.Body->GetActorLocation())) * 100.f));
			A.Body->Destroy();
		}
		AgentResults.Add(MakeShared<FJsonValueObject>(R));
		UE_LOG(LogBestSlayer, Log, TEXT("Validation : %s %s (%.1f s, %.0f cm parcourus)"), *A.Name, bOk ? TEXT("OK") : TEXT("ÉCHEC"), A.ReachedAt, A.Travelled);
	}
	Agents.Reset();
	if (!bCrossings)
	{
		StartPhase(EPhase::Crossings);
		StartAgents(true);
	}
	else
	{
		Report->SetArrayField(TEXT("enemy_paths"), AgentResults);
		if (Hero)
		{
			Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		StartPhase(EPhase::Shots);
	}
}

void ABSArenaProbeRunner::PlaceCamera(const FShot& Shot)
{
	if (!Camera)
	{
		return;
	}
	if (Shot.bWide)
	{
		// vue d'ensemble : du sud, haut, vers le centre (lisibilité de la cour et des passages)
		const float H = Arena->GetHalfCm();
		const FVector Loc(-H * 1.25f, 0.f, H * 0.95f);
		Camera->SetActorLocationAndRotation(Loc, (FVector(H * 0.1f, 0, 0) - Loc).Rotation());
		Camera->GetCameraComponent()->SetFieldOfView(80.f);
		return;
	}
	const FVector Ground = BSArenaSpace::GroundToUnreal(Shot.HeroG);
	if (Hero)
	{
		Hero->TeleportTo(Ground + FVector(0, 0, HeroHalfHeight + 2.f), FRotator(0, Shot.YawDeg, 0), false, true);
	}
	const FRotator Rot(CamPitch, Shot.YawDeg, 0.f);
	const FVector Pivot = Ground + FVector(0, 0, CamPivot);
	const FVector Right = FRotationMatrix(Rot).GetScaledAxis(EAxis::Y);
	Camera->SetActorLocationAndRotation(Pivot - Rot.Vector() * CamDistance + Right * CamShoulder, Rot);
	Camera->GetCameraComponent()->SetFieldOfView(102.f);
}

void ABSArenaProbeRunner::TickShots(float Dt)
{
	if (Index >= Shots.Num())
	{
		Finish();
		return;
	}
	if (!bStepStarted)
	{
		PlaceCamera(Shots[Index]);
		bStepStarted = true;
		PhaseTime = 0.f;
		return;
	}
	if (PhaseTime >= ShotSettle)
	{
		const FString File = OutDir() / (Arena->MapId.ToString() + TEXT("-") + Shots[Index].Name + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(File, false, false);
		ShotFiles.Add(File);
		++Index;
		bStepStarted = false;
	}
}

void ABSArenaProbeRunner::Finish()
{
	if (Phase == EPhase::Done)
	{
		return;
	}
	Phase = EPhase::Done;
	TArray<TSharedPtr<FJsonValue>> Files;
	for (const FString& F : ShotFiles)
	{
		Files.Add(MakeShared<FJsonValueString>(F));
	}
	Report->SetArrayField(TEXT("screenshots"), Files);
	Report->SetBoolField(TEXT("all_ok"), bAllOk);
	FString Text;
	FJsonSerializer::Serialize(Report.ToSharedRef(), TJsonWriterFactory<>::Create(&Text));
	const FString Path = OutDir() / (Arena->MapId.ToString() + TEXT("-probe.json"));
	FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogBestSlayer, Display, TEXT("BS_ARENA_PROBE %s : %s"), bAllOk ? TEXT("OK") : TEXT("ECHEC"), *Path);
	if (bQuitWhenDone)
	{
		FTimerHandle T;
		GetWorldTimerManager().SetTimer(T, [this]()
		{
			UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
		}, 2.f, false);
	}
}
