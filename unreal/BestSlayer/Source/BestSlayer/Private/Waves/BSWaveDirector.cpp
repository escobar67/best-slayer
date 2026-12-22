// Boucle de la partie courte : reprise allégée de src/gameplay/waves/wave_manager.gd (solo, sans Élites ni Faille).

#include "Waves/BSWaveDirector.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSEnemyHit.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Waves/BSWaveRules.h"
#include "Waves/BSMatchFeed.h"

namespace
{
	float WaveDirM(float Meters) { return BSUnits::Meters(Meters); }

	float HalfHeightOf(TSubclassOf<ACharacter> Class)
	{
		const ACharacter* Cdo = Class ? Class->GetDefaultObject<ACharacter>() : nullptr;
		return Cdo && Cdo->GetCapsuleComponent() ? Cdo->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	}
}

ABSWaveDirector::ABSWaveDirector()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ABSWaveDirector::BeginPlay()
{
	Super::BeginPlay();
	const UBSGameDataSubsystem* GameData = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	if (!GameData || !GameData->IsLoaded())
	{
		UE_LOG(LogBestSlayer, Error, TEXT("%s : données absentes, pas de vagues"), *GetName());
		SetActorTickEnabled(false);
		return;
	}
	Waves = GameData->GetData().Waves;
	Slice = GameData->GetData().Slice;
	for (const TPair<FName, FBSEnemyData>& Pair : GameData->GetData().Enemies)
	{
		Costs.Add(Pair.Key, Pair.Value.GetNumber(TEXT("cost"), 1.f));
	}
	// Deux flux séparés (R14) : la composition ne dépend pas des essais de placement.
	WaveRng.Initialize(HashCombine(GetTypeHash(Seed), GetTypeHash(FName(TEXT("waves")))));
	SpawnRng.Initialize(HashCombine(GetTypeHash(Seed), GetTypeHash(FName(TEXT("spawns")))));
	if (bAutoStart)
	{
		StartMatch();
	}
}

void ABSWaveDirector::StartMatch()
{
	if (bStarted)
	{
		return;
	}
	bStarted = true;
	CurrentWave = 0;
	MatchTime = 0.f;
	Enter(EBSMatchPhase::Prep);
	OpenGates();
}

void ABSWaveDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepMatch(DeltaSeconds);
	if (UBSMatchFeed* Feed = bStarted ? UBSMatchFeed::Of(this) : nullptr)
	{
		Feed->SetCounts(GetAliveCount(), GetFinalWave(), GetCountdown());
	}
}

void ABSWaveDirector::Enter(EBSMatchPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.f;
	if (NewPhase == EBSMatchPhase::Victory || NewPhase == EBSMatchPhase::Defeat)
	{
		CancelPending();
		FreezeCombat();
	}
	OnMatchPhaseChanged.Broadcast(Phase, CurrentWave);
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		Feed->SetPhase(Phase, CurrentWave);
	}
}

void ABSWaveDirector::StepMatch(float Dt)
{
	if (!bStarted || Phase == EBSMatchPhase::Victory || Phase == EBSMatchPhase::Defeat)
	{
		return;
	}
	PhaseTime += Dt;
	MatchTime += Dt;
	bStepHeroesValid = false;
	Alive.RemoveAll([](const FTracked& T) { return !T.Enemy.IsValid() || T.Enemy->IsDead(); });
	RecoverEscaped(Dt);

	if (!AnyHeroAlive())
	{
		Enter(EBSMatchPhase::Defeat);
		return;
	}

	switch (Phase)
	{
	case EBSMatchPhase::Prep:
		if (PhaseTime >= Num(TEXT("prep_time"), 5.f))
		{
			StartNextWave();
		}
		break;
	case EBSMatchPhase::Wave:
	{
		AdvanceAnnounced(Dt);
		// Seuls les ennemis de CETTE vague la retiennent (wave_manager.gd > _wave_alive_count).
		const bool bCleared = Queue.IsEmpty() && Announced.IsEmpty()
			&& !Alive.ContainsByPredicate([this](const FTracked& T) { return T.Wave == CurrentWave; });
		// Vagues intermédiaires à l'horloge ; la dernière se gagne en tuant tout (avant le boss).
		if (bCleared || (CurrentWave < Slice.FinalWave && PhaseTime >= Num(TEXT("wave_duration"), 65.f)))
		{
			EndWave();
			break;
		}
		ProcessSpawning(Dt);
		if (Queue.IsEmpty() && !GateIds.IsEmpty())
		{
			// Tout est sorti : les portes se referment.
			PreviousGates = GateIds;
			GateIds.Reset();
			BP_OnGatesClosed();
		}
		break;
	}
	case EBSMatchPhase::Break:
		AdvanceAnnounced(Dt);
		if (PhaseTime >= Num(TEXT("break_time"), 8.f))
		{
			if (CurrentWave >= Slice.FinalWave)
			{
				StartBoss();
			}
			else
			{
				StartNextWave();
			}
		}
		break;
	case EBSMatchPhase::Boss:
		AdvanceAnnounced(Dt);
		if (!Boss.IsValid() || Boss->IsDead())
		{
			Enter(EBSMatchPhase::Victory);
		}
		break;
	default:
		break;
	}
}

float ABSWaveDirector::GetCountdown() const
{
	if (Phase == EBSMatchPhase::Prep)
	{
		return FMath::Max(Num(TEXT("prep_time"), 5.f) - PhaseTime, 0.f);
	}
	if (Phase == EBSMatchPhase::Break)
	{
		return FMath::Max(Num(TEXT("break_time"), 8.f) - PhaseTime, 0.f);
	}
	return -1.f;
}

int32 ABSWaveDirector::GetAliveCount() const
{
	int32 Count = 0;
	for (const FTracked& T : Alive)
	{
		Count += T.Enemy.IsValid() && !T.Enemy->IsDead() ? 1 : 0;
	}
	return Count;
}

// --- Vagues ---------------------------------------------------------------------------------------------------------

void ABSWaveDirector::StartNextWave()
{
	++CurrentWave;
	Queue = BSWaveRules::Compose(CurrentWave, Waves, Slice.TypeUnlockWave, Costs, WaveRng);
	if (GateIds.IsEmpty())
	{
		OpenGates();
	}
	GroupTimer = 0.f;
	Enter(EBSMatchPhase::Wave);
	UE_LOG(LogBestSlayer, Log, TEXT("Vague %d : %d ennemis"), CurrentWave, Queue.Num());
}

void ABSWaveDirector::EndWave()
{
	// Vague finie à l'horloge : ce qui n'est pas encore sorti est annulé (wave_manager.gd > _cancel_spawns).
	CancelPending();
	if (!GateIds.IsEmpty())
	{
		PreviousGates = GateIds;
		GateIds.Reset();
		BP_OnGatesClosed();
	}
	Enter(EBSMatchPhase::Break);
	if (CurrentWave < Slice.FinalWave)
	{
		OpenGates(); // les portes de la vague suivante s'annoncent pendant la pause
	}
}

void ABSWaveDirector::OpenGates()
{
	if (Waves.GatePoints.IsEmpty())
	{
		return;
	}
	// Une porte ne s'annonce pas sous les pieds d'un héros (pick_hero_clearance).
	const TArray<FVector> Heroes = HeroLocations();
	const float Clearance = WaveDirM(Waves.GetGate(TEXT("pick_hero_clearance"), 0.f));
	TArray<int32> Usable;
	for (int32 i = 0; i < Waves.GatePoints.Num(); ++i)
	{
		const FVector P = GatePointWorld(i);
		if (!Heroes.ContainsByPredicate([&](const FVector& H) { return FVector::Dist2D(H, P) < Clearance; }))
		{
			Usable.Add(i);
		}
	}
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Waves.GetGate(TEXT("count"), 1.f)), 1,
		FMath::Max(FMath::RoundToInt(Waves.GetGate(TEXT("max_count"), 4.f)), 1));
	GateIds = BSWaveRules::PickGates(Waves.GatePoints, Count, PreviousGates, Waves, SpawnRng, Usable);
	GateCursor = 0;
	TArray<FVector> Points;
	for (int32 Id : GateIds)
	{
		FVector Feet;
		Points.Add(GroundAt(GatePointWorld(Id), Feet) ? Feet : GatePointWorld(Id));
	}
	BP_OnGatesOpened(Points);
}

void ABSWaveDirector::ProcessSpawning(float Dt)
{
	if (Queue.IsEmpty())
	{
		return;
	}
	GroupTimer -= Dt;
	if (GroupTimer > 0.f)
	{
		return;
	}
	int32 Announcing = 0;
	for (const FPendingGroup& G : Announced)
	{
		Announcing += G.Types.Num();
	}
	const int32 Room = BSWaveRules::SpawnRoom(BSWaveRules::MaxAlive(MatchTime / 60.f, Waves), Alive.Num(), Announcing);
	if (Room <= 0)
	{
		return;
	}
	GroupTimer = Num(TEXT("group_interval"), 0.7f);
	FVector Center;
	if (!PickSpawnPoint(Center))
	{
		return; // tout est occupé par les héros : nouvel essai au prochain groupe
	}
	// Un groupe = un seul type (le premier de la file), coupé au changement de type.
	int32 SameType = 0;
	while (SameType < Queue.Num() && Queue[SameType] == Queue[0])
	{
		++SameType;
	}
	const int32 Size = FMath::Min(SameType, FMath::Min3(SpawnRng.RandRange(1, FMath::Max(FMath::RoundToInt(Num(TEXT("group_size_max"), 4.f)), 1)), Room, Queue.Num()));
	FPendingGroup Group;
	Group.Wave = CurrentWave;
	Group.TimeLeft = Num(TEXT("marker_time"), 0.6f);
	const float GroupRadius = WaveDirM(Num(TEXT("group_radius"), 1.4f));
	const int32 Attempts = FMath::Max(FMath::RoundToInt(Num(TEXT("group_attempts"), 6.f)), 1);
	for (int32 i = 0; i < Size; ++i)
	{
		FVector Point = Center;
		if (i > 0)
		{
			for (int32 A = 0; A < Attempts; ++A)
			{
				const float Angle = SpawnRng.FRandRange(0.f, UE_TWO_PI);
				const float R = SpawnRng.FRandRange(0.f, GroupRadius);
				FVector Feet;
				if (GroundAt(Center + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 0.f), Feet) && IsValidSpawn(Feet))
				{
					Point = Feet;
					break;
				}
			}
		}
		Group.Types.Add(Queue[0]);
		Group.Points.Add(Point);
		Queue.RemoveAt(0);
	}
	Announce(MoveTemp(Group));
}

void ABSWaveDirector::AdvanceAnnounced(float Dt)
{
	for (int32 i = Announced.Num() - 1; i >= 0; --i)
	{
		FPendingGroup& G = Announced[i];
		G.TimeLeft -= Dt;
		if (G.TimeLeft > 0.f)
		{
			continue;
		}
		const FPendingGroup Ready = G;
		Announced.RemoveAt(i);
		for (int32 k = 0; k < Ready.Types.Num(); ++k)
		{
			SpawnEnemy(Ready.Types[k], Ready.Points[k], Ready.Wave, Ready.bBossAdd);
		}
		BP_OnGroupSpawned(Ready.Id);
	}
}

void ABSWaveDirector::SpawnEnemy(FName Type, const FVector& Feet, int32 Wave, bool bBossAdd)
{
	const TSubclassOf<ABSEnemyBase>* Class = EnemyClasses.Find(Type);
	if (!Class || !*Class)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : pas de classe pour « %s » (EnemyClasses)"), *GetName(), *Type.ToString());
		return;
	}
	// Face au héros le plus proche : il voit l'ennemi arriver.
	FVector Look = GetActorLocation() - Feet;
	float Best = TNumericLimits<float>::Max();
	for (const FVector& H : HeroLocations())
	{
		const float D = FVector::DistSquared2D(H, Feet);
		if (D < Best)
		{
			Best = D;
			Look = H - Feet;
		}
	}
	const FTransform Xf(FRotator(0.f, Look.Rotation().Yaw, 0.f), Feet + FVector(0.f, 0.f, HalfHeightOf(*Class)));
	ABSEnemyBase* Enemy = GetWorld()->SpawnActorDeferred<ABSEnemyBase>(*Class, Xf, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return;
	}
	Enemy->AISeed = SpawnRng.RandHelper(MAX_int32);
	Enemy->HealthScale = BSWaveRules::HealthMultiplier(Wave, Waves);
	Enemy->DamageScale = BSWaveRules::DamageMultiplier(Wave, Waves);
	Enemy->FinishSpawning(Xf);
	Alive.Add({Enemy, bBossAdd ? 0 : Wave, 0.f});
}

// --- Boss -----------------------------------------------------------------------------------------------------------

void ABSWaveDirector::StartBoss()
{
	if (!BossClass)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("%s : BossClass non renseignée"), *GetName());
		Enter(EBSMatchPhase::Victory);
		return;
	}
	FVector Feet = GetActorLocation();
	if (BossSpawnPoint)
	{
		// Ramené au sol : le point du niveau peut flotter un peu.
		const FVector Wanted = BossSpawnPoint->GetActorLocation();
		if (!GroundAt(Wanted, Feet))
		{
			Feet = FVector(Wanted.X, Wanted.Y, GetActorLocation().Z);
		}
	}
	else
	{
		// La porte la plus loin des héros : il entre dans le champ, pas dans le dos.
		float Far = -1.f;
		const TArray<FVector> Heroes = HeroLocations();
		for (int32 i = 0; i < Waves.GatePoints.Num(); ++i)
		{
			const FVector P = GatePointWorld(i);
			float Nearest = TNumericLimits<float>::Max();
			for (const FVector& H : Heroes)
			{
				Nearest = FMath::Min(Nearest, FVector::Dist2D(H, P));
			}
			FVector Ground;
			if (Nearest > Far && GroundAt(P, Ground))
			{
				Far = Nearest;
				Feet = Ground;
			}
		}
	}
	const TArray<FVector> Heroes = HeroLocations();
	const FVector Look = Heroes.IsEmpty() ? GetActorLocation() - Feet : Heroes[0] - Feet;
	const FTransform Xf(FRotator(0.f, Look.Rotation().Yaw, 0.f), Feet + FVector(0.f, 0.f, HalfHeightOf(BossClass)));
	ABSBossBase* Spawned = GetWorld()->SpawnActorDeferred<ABSBossBase>(BossClass, Xf, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Spawned)
	{
		Enter(EBSMatchPhase::Victory);
		return;
	}
	Spawned->AISeed = SpawnRng.RandHelper(MAX_int32);
	Spawned->ArenaCenter = GetActorLocation();
	// Carré des boss : boss_arena_edge, sinon arena_half_size + 3 (wave_manager.gd > boss_arena_edge).
	Spawned->ArenaHalfSizeM = Num(TEXT("boss_arena_edge"), Num(TEXT("arena_half_size"), 27.f) + 3.f);
	Spawned->IntroTimeOverride = Slice.BossIntroTime;
	Spawned->bFinalBoss = Slice.bBossIsFinal;
	Spawned->bAllowPhaseTimer = Slice.bBossPhaseTimer;
	Spawned->OnRequestAdds.AddDynamic(this, &ABSWaveDirector::HandleBossAdds);
	Spawned->FinishSpawning(Xf);
	Boss = Spawned;
	Enter(EBSMatchPhase::Boss);
	OnBossSpawned.Broadcast(Spawned);
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		Feed->NotifyBoss(Spawned);
	}
}

// --- Placement ------------------------------------------------------------------------------------------------------

bool ABSWaveDirector::PickSpawnPoint(FVector& OutFeet)
{
	const float Spread = WaveDirM(Waves.GetGate(TEXT("spread"), 3.f));
	const int32 Attempts = FMath::Max(FMath::RoundToInt(Waves.GetGate(TEXT("attempts"), 10.f)), 1);
	// Aux portes de la vague, chacune son tour ; une porte où campe un héros passe la main à la suivante.
	for (int32 g = 0; g < GateIds.Num(); ++g)
	{
		const FVector Gate = GatePointWorld(GateIds[(GateCursor + g) % GateIds.Num()]);
		for (int32 A = 0; A < Attempts; ++A)
		{
			const float Angle = SpawnRng.FRandRange(0.f, UE_TWO_PI);
			const float R = SpawnRng.FRandRange(0.f, Spread);
			FVector Feet;
			if (GroundAt(Gate + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 0.f), Feet) && IsValidSpawn(Feet))
			{
				GateCursor = (GateCursor + g + 1) % GateIds.Num();
				OutFeet = Feet;
				return true;
			}
		}
	}
	// Repli (F6) : anneau autour d'un héros, entre spawn_ring_min et spawn_ring_max.
	const TArray<FVector> Heroes = HeroLocations();
	if (Heroes.IsEmpty())
	{
		return false;
	}
	const FVector Anchor = Heroes[SpawnRng.RandRange(0, Heroes.Num() - 1)];
	const int32 RingAttempts = FMath::Max(FMath::RoundToInt(Num(TEXT("spawn_attempts"), 25.f)), 1);
	for (int32 A = 0; A < RingAttempts; ++A)
	{
		const float Angle = SpawnRng.FRandRange(0.f, UE_TWO_PI);
		const float R = WaveDirM(SpawnRng.FRandRange(Num(TEXT("spawn_ring_min"), 9.f), Num(TEXT("spawn_ring_max"), 22.f)));
		FVector Feet;
		if (GroundAt(Anchor + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 0.f), Feet) && IsValidSpawn(Feet))
		{
			OutFeet = Feet;
			return true;
		}
	}
	return false;
}

bool ABSWaveDirector::IsValidSpawn(const FVector& FeetCm) const
{
	// R9 : dans l'arène, à spawn_min_distance m au moins de chaque héros.
	const float Half = WaveDirM(Num(TEXT("arena_half_size"), 27.f));
	const FVector Rel = FeetCm - GetActorLocation();
	if (FMath::Abs(Rel.X) > Half || FMath::Abs(Rel.Y) > Half)
	{
		return false;
	}
	const float MinD = WaveDirM(Num(TEXT("spawn_min_distance"), 8.f));
	for (const FVector& H : HeroLocations())
	{
		if (FVector::Dist2D(H, FeetCm) < MinD)
		{
			return false;
		}
	}
	return HasClearance(FeetCm);
}

bool ABSWaveDirector::HasClearance(const FVector& FeetCm) const
{
	// spawn_clearance_radius × spawn_clearance_height, soulevée de spawn_free_probe_height : rien du décor dedans.
	const float Radius = WaveDirM(Num(TEXT("spawn_clearance_radius"), 0.5f));
	const float Height = WaveDirM(Num(TEXT("spawn_clearance_height"), 1.8f));
	const float Lift = WaveDirM(Num(TEXT("spawn_free_probe_height"), 0.5f));
	const float HalfHeight = FMath::Max(Height * 0.5f, Radius);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSWaveClearance), false, this);
	return GetWorld() && !GetWorld()->OverlapAnyTestByObjectType(FeetCm + FVector(0.f, 0.f, Lift + HalfHeight), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeCapsule(Radius, HalfHeight), Params);
}

void ABSWaveDirector::Announce(FPendingGroup&& Group)
{
	Group.Id = NextGroupId++;
	BP_OnGroupAnnounced(Group.Id, Group.Points, Group.Types, Group.TimeLeft, Group.bBossAdd);
	Announced.Add(MoveTemp(Group));
}

void ABSWaveDirector::CancelPending()
{
	Queue.Reset();
	if (!Announced.IsEmpty())
	{
		Announced.Reset();
		BP_OnGroupsCancelled();
	}
}

void ABSWaveDirector::FreezeCombat()
{
	for (const FTracked& T : Alive)
	{
		if (ABSEnemyBase* Enemy = T.Enemy.Get())
		{
			Enemy->SetActorTickEnabled(false);
			Enemy->GetCharacterMovement()->StopMovementImmediately();
			Enemy->GetCharacterMovement()->DisableMovement();
		}
	}
	if (ABSBossBase* B = Boss.Get(); B && !B->IsDead())
	{
		B->SetActorTickEnabled(false);
		B->GetCharacterMovement()->StopMovementImmediately();
		B->GetCharacterMovement()->DisableMovement();
	}
}

bool ABSWaveDirector::GroundAt(const FVector& XY, FVector& OutFeet) const
{
	// Sol libre : un rayon vers le bas trouve le sol (décor statique) près de la hauteur de l'arène.
	const FVector Top(XY.X, XY.Y, GetActorLocation().Z + WaveDirM(5.f));
	const FVector Bottom(XY.X, XY.Y, GetActorLocation().Z - WaveDirM(5.f));
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSWaveGround), false, this);
	if (!GetWorld() || !GetWorld()->LineTraceSingleByObjectType(Hit, Top, Bottom, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return false;
	}
	if (Hit.ImpactNormal.Z < Num(TEXT("spawn_ground_min_normal_y"), 0.98f))
	{
		return false; // pente ou marche
	}
	if (FMath::Abs(Hit.ImpactPoint.Z - GetActorLocation().Z) > WaveDirM(Num(TEXT("spawn_ground_tolerance"), 0.15f)))
	{
		return false; // dessus plat d'une caisse ou d'un obstacle : pas le sol de l'arène
	}
	OutFeet = Hit.ImpactPoint;
	return true;
}

FVector ABSWaveDirector::GatePointWorld(int32 Index) const
{
	const FVector2D P = Waves.GatePoints.IsValidIndex(Index) ? Waves.GatePoints[Index] : FVector2D::ZeroVector;
	return GetActorLocation() + BSUnits::GodotXZToUE(P.X, P.Y);
}

TArray<FVector> ABSWaveDirector::HeroLocations() const
{
	if (bStepHeroesValid)
	{
		return StepHeroes;
	}
	TArray<FVector>& Out = StepHeroes;
	Out.Reset();
	bStepHeroesValid = true;
	const int32 Players = UGameplayStatics::GetNumPlayerControllers(this);
	for (int32 i = 0; i < Players; ++i)
	{
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, i);
		if (!Pawn)
		{
			continue;
		}
		if (const IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Pawn); Hero && !Hero->IsTargetable())
		{
			continue;
		}
		Out.Add(Pawn->GetActorLocation());
	}
	return Out;
}

bool ABSWaveDirector::AnyHeroAlive() const
{
	return !HeroLocations().IsEmpty();
}

// --- Renforts du boss et ennemis égarés -----------------------------------------------------------------------------

void ABSWaveDirector::HandleBossAdds(ABSBossBase* InBoss, FName Type, const TArray<FVector>& Points)
{
	// Comme spawn_boss_add (wave_manager.gd) : dans l'arène, au sol, à boss_add_min_distance des héros, annoncés.
	const float Half = WaveDirM(Num(TEXT("arena_half_size"), 27.f) - 1.f);
	const float MinD = WaveDirM(Num(TEXT("boss_add_min_distance"), 4.f));
	FPendingGroup Group;
	Group.Wave = FMath::Max(CurrentWave, 1);
	Group.bBossAdd = true;
	Group.TimeLeft = Num(TEXT("marker_time"), 0.6f);
	for (const FVector& Wanted : Points)
	{
		const FVector Rel = Wanted - GetActorLocation();
		const FVector Clamped = GetActorLocation() + FVector(FMath::Clamp(Rel.X, -Half, Half), FMath::Clamp(Rel.Y, -Half, Half), 0.f);
		FVector Feet;
		bool bFound = false;
		for (int32 A = 0; A < 8 && !bFound; ++A)
		{
			// Premier essai au point voulu, puis autour, de plus en plus loin.
			const float Angle = SpawnRng.FRandRange(0.f, UE_TWO_PI);
			const float R = A == 0 ? 0.f : WaveDirM(1.f) * A;
			if (GroundAt(Clamped + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 0.f), Feet) && HasClearance(Feet))
			{
				bFound = !HeroLocations().ContainsByPredicate([&](const FVector& H) { return FVector::Dist2D(H, Feet) < MinD; });
			}
		}
		if (bFound)
		{
			Group.Types.Add(Type);
			Group.Points.Add(Feet);
		}
	}
	if (!Group.Types.IsEmpty())
	{
		Announce(MoveTemp(Group));
	}
}

void ABSWaveDirector::RecoverEscaped(float Dt)
{
	const float Limit = WaveDirM(Num(TEXT("arena_half_size"), 27.f) + Num(TEXT("escape_margin"), 4.f));
	const float Floor = GetActorLocation().Z - WaveDirM(5.f);
	const float Delay = Num(TEXT("escape_delay"), 2.f);
	for (FTracked& T : Alive)
	{
		ABSEnemyBase* E = T.Enemy.Get();
		if (!E)
		{
			continue;
		}
		const FVector Rel = E->GetActorLocation() - GetActorLocation();
		const bool bOut = FMath::Abs(Rel.X) > Limit || FMath::Abs(Rel.Y) > Limit || E->GetActorLocation().Z < Floor;
		T.OutTime = bOut ? T.OutTime + Dt : 0.f;
		FVector Feet;
		if (T.OutTime >= Delay && PickSpawnPoint(Feet))
		{
			T.OutTime = 0.f;
			const float HalfHeight = E->GetCapsuleComponent() ? E->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
			E->TeleportTo(Feet + FVector(0.f, 0.f, HalfHeight), E->GetActorRotation());
		}
	}
}
