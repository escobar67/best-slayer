#include "Audio/BSWorldSoundSubsystem.h"

#include "Arena/BSArenaLayout.h"
#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetReplicaActors.h"
#include "UI/Menus/BSMenuHubActor.h"

namespace BSWorldSoundActors
{
	constexpr float CmPerMeter = 100.f;
	/** Un coup reçu éteint les tirs plus proches que tant de fois la distance du frôlement. */
	constexpr float StruckReach = 2.f;
	/** Un corps qui change de place plus vite se téléporte (m/s) : ni pas ni chute. */
	constexpr float JumpCutMs = 60.f;
	/** Recherche de nouveaux corps (s). */
	constexpr float FindEveryS = 0.5f;
	/** Marge de touche d'un orbe sur un héros (cm, BSEnemyProjectile.h > VisualRadiusCm). */
	constexpr float OrbMarginCm = 10.f;

	/** Os du pied, avec ou sans l'étiquette de Mixamo ; NAME_None : le modèle n'en a pas. */
	FName FootBone(const USkeletalMeshComponent* Mesh, const TCHAR* Plain)
	{
		for (const TCHAR* Prefix : {TEXT(""), TEXT("mixamorig_"), TEXT("mixamorig:")})
		{
			const FName Bone(*(FString(Prefix) + Plain));
			if (Mesh != nullptr && Mesh->GetBoneIndex(Bone) != INDEX_NONE) { return Bone; }
		}
		return NAME_None;
	}
}

bool UBSWorldSoundSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBSWorldSoundSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSWorldSoundSubsystem, STATGROUP_Tickables);
}

ACharacter* UBSWorldSoundSubsystem::MyHero() const
{
	const UWorld* World = GetWorld();
	const APlayerController* Player = World != nullptr ? World->GetFirstPlayerController() : nullptr;
	return Player != nullptr ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
}

void UBSWorldSoundSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	UBSAudioSubsystem* Audio = World != nullptr && World->GetNetMode() != NM_DedicatedServer ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio == nullptr || World->IsPaused() || DeltaTime <= 0.f)
	{
		return;
	}
	TickPlaces(*Audio, DeltaTime);
	FindLeftS -= DeltaTime;
	if (FindLeftS <= 0.f)
	{
		FindLeftS = BSWorldSoundActors::FindEveryS;
		FindBodies(*Audio);
	}
	for (int32 I = Bodies.Num() - 1; I >= 0; --I)
	{
		if (!Bodies[I].Who.IsValid())
		{
			Bodies.RemoveAt(I);
			continue;
		}
		if (!Bodies[I].Rig.IsValid() && FindLeftS >= BSWorldSoundActors::FindEveryS)
		{
			Bodies[I].Rig = UBSMatchHeroRig::Of(Bodies[I].Who.Get());   // posé après nous
			Bodies[I].bHero = Bodies[I].Rig.IsValid();
		}
		if (Bodies[I].bHero) { TickHero(*Audio, Bodies[I], DeltaTime); }
		if (Bodies[I].Walker != INDEX_NONE) { TickBody(*Audio, Bodies[I], DeltaTime); }
	}
	if (const ACharacter* Hero = MyHero())
	{
		if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero); Rig != Mine.Get())
		{
			if (Mine.IsValid()) { Mine->OnStruck.RemoveAll(this); }
			Mine = Rig;
			if (Rig != nullptr) { Rig->OnStruck.AddUObject(this, &UBSWorldSoundSubsystem::HandleStruck); }
		}
		TickStrikes(*Audio, *Hero, DeltaTime);
		TickShots(*Audio, *Hero, DeltaTime);
	}
}

void UBSWorldSoundSubsystem::FindBodies(const UBSAudioSubsystem& Audio)
{
	const FBSBodyRules& Rules = Audio.GetConfig().Bodies;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* Found = *It;
		if (!IsValid(Found) || Bodies.ContainsByPredicate([Found](const FHeardBody& B) { return B.Who.Get() == Found; })) { continue; }
		FHeardBody Body;
		Body.Who = Found;
		Body.Rig = UBSMatchHeroRig::Of(Found);
		if (Body.Rig.IsValid())
		{
			Body.Id = Body.Rig->HeroId.ToString();
			Body.bHero = true;
		}
		else if (const UBSHeroCombatComponent* Combat = Found->FindComponentByClass<UBSHeroCombatComponent>()) { Body.Id = Combat->HeroId.ToString(); }
		else if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Found)) { Body.Id = Enemy->EnemyId.ToString(); }
		if (Body.Id.IsEmpty()) { continue; }   // pas encore préparé : on y revient
		Body.Walker = Rules.bOn ? Rules.Walkers.IndexOfByPredicate([&Body](const FBSWalkerDef& W) { return W.Id == Body.Id; }) : INDEX_NONE;
		if (Cast<ABSEnemyBase>(Found) == nullptr)
		{
			// Un ennemi garde la distance pour horloge : ses pieds ne valent pas deux os lus par image et par corps
			Body.Foot[0] = BSWorldSoundActors::FootBone(Found->GetMesh(), TEXT("LeftFoot"));
			Body.Foot[1] = BSWorldSoundActors::FootBone(Found->GetMesh(), TEXT("RightFoot"));
		}
		Bodies.Add(Body);
	}
}

bool UBSWorldSoundSubsystem::Seen(const FVector& At) const
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	return Camera != nullptr && FVector::DotProduct(At - Camera->GetCameraLocation(), Camera->GetCameraRotation().Vector()) > 0.0;
}

int32 UBSWorldSoundSubsystem::CloserFoes(const FVector& At) const
{
	const ACharacter* Me = MyHero();
	if (Me == nullptr) { return 0; }
	const double Far = FVector::DistSquared(At, Me->GetActorLocation());
	int32 Closer = 0;
	for (const FHeardBody& Body : Bodies)
	{
		const ABSEnemyBase* Foe = Body.Walker != INDEX_NONE ? Cast<ABSEnemyBase>(Body.Who.Get()) : nullptr;
		Closer += Foe != nullptr && !Foe->IsDead() && FVector::DistSquared(Foe->GetActorLocation(), Me->GetActorLocation()) < Far ? 1 : 0;
	}
	return Closer;
}

void UBSWorldSoundSubsystem::TickBody(UBSAudioSubsystem& Audio, FHeardBody& Body, float Dt)
{
	using namespace BSWorldSoundActors;
	const ACharacter* Who = Body.Who.Get();
	const FVector At = Who->GetActorLocation();
	const FVector Moved = (At - Body.Last) / CmPerMeter;
	const bool bCut = !Body.bSeen || Moved.Size() > JumpCutMs * Dt;
	Body.Last = At;
	Body.bSeen = true;
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Who);
	if (bCut || Body.bDead || Who->IsHidden() || (Enemy != nullptr && Enemy->IsDead())) { return; }

	const FBSAudioConfig& Cfg = Audio.GetConfig();
	const FBSWalkerDef& Walker = Cfg.Bodies.Walkers[Body.Walker];
	const float HalfCm = Who->GetCapsuleComponent() != nullptr ? Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector Ground = At - FVector(0.0, 0.0, HalfCm);
	FBSBodyFrame In;
	In.Dt = Dt;
	In.SpeedMs = static_cast<float>(FVector2D(Moved.X, Moved.Y).Size()) / Dt;
	In.RiseMs = static_cast<float>(Moved.Z) / Dt;
	In.HeadingDeg = static_cast<float>(Moved.Rotation().Yaw);
	// « tombe » plutôt que « marche » : la copie d'un allié n'a pas de sol sous elle, son mouvement est rejoué
	const UCharacterMovementComponent* Move = Who->GetCharacterMovement();
	In.bGrounded = Enemy != nullptr || !(Move != nullptr && Move->IsFalling());
	const USkeletalMeshComponent* Mesh = Who->GetMesh();
	In.bFeet = Mesh != nullptr && !Body.Foot[0].IsNone() && !Body.Foot[1].IsNone();
	for (int32 F = 0; In.bFeet && F < 2; ++F)
	{
		In.FootM[F] = static_cast<float>(Mesh->GetSocketLocation(Body.Foot[F]).Z - Ground.Z) / CmPerMeter;
	}
	const FBSBodySounds Heard = Body.Tracker.Tick(In, Walker.StrideM, Cfg.Bodies.HardLandMs, Cfg.Bodies.DashMs);

	// Un ennemi devant la caméra se voit : ses pas s'effacent un peu ; dans le dos, ils sont le seul avertissement
	const float AsideDb = Enemy != nullptr ? (Seen(At) ? Cfg.Bodies.SeenDb : 0.f) : (Body.Rig.IsValid() ? Body.Rig->GetAsideDb() : 0.f);
	const UBSAudioSubsystem::FAside Low(&Audio, AsideDb, Enemy == nullptr);
	// Une réception sonne aussi la dalle ou le fer sous le pied, sous le choc du corps
	if ((Heard.bStep || (Heard.bLand && Enemy == nullptr)) && (Enemy == nullptr || FBSWorldSoundRules::FoeHeard(Cfg.Bodies, CloserFoes(At))))
	{
		// Le pied qui vient de se poser, le plus bas des deux : une plaque de fer peut n'en porter qu'un
		FVector Sole = Ground;
		if (In.bFeet)
		{
			const FVector Toe = Mesh->GetSocketLocation(Body.Foot[In.FootM[0] <= In.FootM[1] ? 0 : 1]);
			Sole = FVector(Toe.X, Toe.Y, Ground.Z);
		}
		const FString Step = FBSWorldSoundRules::StepEvent(Cfg.Bodies, Audio.GetSoundMap(), Walker, (Sole - Audio.GetStageCenter()) / CmPerMeter);
		if (!Step.IsEmpty()) { Audio.PlayEvent(Step, Ground); }
		if (Heard.bStep && !Walker.Gear.IsEmpty()) { Audio.PlayEvent(Walker.Gear, At); }
	}
	if (Heard.bRustle && !Walker.Rustle.IsEmpty()) { Audio.PlayEvent(Walker.Rustle, At); }
	if (Heard.bJump && !Walker.Jump.IsEmpty()) { Audio.PlayEvent(Walker.Jump, Ground); }
	if (Heard.bLand)
	{
		const FString& Land = Heard.bHardLand && !Walker.LandHard.IsEmpty() ? Walker.LandHard : Walker.Land;
		if (!Land.IsEmpty()) { Audio.PlayEvent(Land, Ground); }
	}
}

void UBSWorldSoundSubsystem::TickHero(UBSAudioSubsystem& Audio, FHeardBody& Body, float Dt)
{
	const UBSMatchHeroRig* Rig = Body.Rig.Get();
	if (Rig == nullptr || !Rig->IsReady()) { return; }
	const FVector At = Body.Who->GetActorLocation();
	const UBSAudioSubsystem::FAside Low(&Audio, Rig->GetAsideDb());
	const bool bDead = Rig->IsDead();
	if (Body.bLifeKnown && bDead && !Body.bDead) { Audio.PlayCue(TEXT("hero.death"), At, Body.Id, false); }
	Body.bDead = bDead;
	Body.bLifeKnown = true;

	const bool bBreath = Body.Effort.Tick(Rig->SinceAttack(), Dt, Audio.GetConfig().HeroVoices);
	const float Gauge = Rig->GetUltimate();
	const bool bUltimate = Body.Ultimate >= 1.f && Gauge >= 0.f && Gauge < 0.5f;
	Body.Ultimate = Gauge;
	const EBSReadyTell Ready = Body.Skill.Tick(Rig->GetSkillCooldown(), Rig->SinceAttack(), Dt, Audio.GetConfig().Ready);
	if (bDead) { return; }
	if (bUltimate) { Audio.PlayCue(TEXT("hero.ultimate_voice"), At, Body.Id, false); }
	else if (bBreath) { Audio.PlayCue(TEXT("hero.effort"), At, Body.Id, false); }
	if (Ready != EBSReadyTell::None && Body.Who.Get() == MyHero())
	{
		const UBSAudioSubsystem::FAside Softly(&Audio, Ready == EBSReadyTell::Soft ? Audio.GetConfig().Ready.SoftDb : Rig->GetAsideDb());
		Audio.PlayCue(TEXT("hero.skill_ready"), At, Body.Id, false, false);
	}
}

void UBSWorldSoundSubsystem::NoteStrike(const ABSEnemyBase& Enemy)
{
	const UBSAudioSubsystem* Audio = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	const ACharacter* Hero = MyHero();
	if (Audio == nullptr || Hero == nullptr || !Audio->GetConfig().NearMiss.Reach.Has(Enemy.EnemyId.ToString())) { return; }
	const FVector To = Hero->GetActorLocation() - Enemy.GetActorLocation();
	const FVector Flat = FVector(To.X, To.Y, 0.0).GetSafeNormal();
	FHeardStrike* Known = Strikes.FindByPredicate([&Enemy](const FHeardStrike& S) { return S.Enemy.Get() == &Enemy; });
	if (Known == nullptr)
	{
		Known = &Strikes.AddDefaulted_GetRef();
		Known->Enemy = &Enemy;
	}
	Known->Watch.Strike(static_cast<float>(To.Size()) / BSWorldSoundActors::CmPerMeter,
		static_cast<float>(FVector::DotProduct(Enemy.GetActorForwardVector(), Flat)), Audio->GetConfig().NearMiss);
}

void UBSWorldSoundSubsystem::HandleStruck(const FVector& From)
{
	for (FHeardStrike& S : Strikes) { S.Watch.Cancel(); }
	// Un tir encore loin n'est pas celui qui m'a touché : il pourra me frôler
	const ACharacter* Hero = MyHero();
	const UBSAudioSubsystem* Audio = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Hero == nullptr || Audio == nullptr) { return; }
	const double NearCm = static_cast<double>(Audio->GetConfig().NearMiss.ShotM * BSWorldSoundActors::StruckReach * BSWorldSoundActors::CmPerMeter);
	for (FHeardShot& S : Shots)
	{
		if (S.Shot.IsValid() && FVector::Dist(S.Shot->GetActorLocation(), Hero->GetActorLocation()) <= NearCm) { S.Pass.Cancel(); }
	}
}

void UBSWorldSoundSubsystem::TickStrikes(UBSAudioSubsystem& Audio, const ACharacter& Hero, float Dt)
{
	for (int32 I = Strikes.Num() - 1; I >= 0; --I)
	{
		const ABSEnemyBase* Enemy = Strikes[I].Enemy.Get();
		if (Enemy == nullptr || Enemy->IsDead() || !Strikes[I].Watch.IsArmed())
		{
			Strikes.RemoveAt(I);   // tué en plein bond : on ne rate pas un mort
			continue;
		}
		const FVector At = Enemy->GetActorLocation();
		const float DistanceM = static_cast<float>(FVector::Dist(At, Hero.GetActorLocation())) / BSWorldSoundActors::CmPerMeter;
		const float ReachM = Audio.GetConfig().NearMiss.Reach.Get(Enemy->EnemyId.ToString(), 0.f);
		if (Strikes[I].Watch.Tick(DistanceM, Enemy->GetPhase() == EBSEnemyPhase::Active, Dt, ReachM))
		{
			Audio.PlayCue(TEXT("enemy.near_miss"), At, FString(), false);
		}
	}
}

void UBSWorldSoundSubsystem::TickShots(UBSAudioSubsystem& Audio, const ACharacter& Hero, float Dt)
{
	const FBSNearMissRules& Rules = Audio.GetConfig().NearMiss;
	if (!Rules.bOn) { return; }
	for (int32 I = Shots.Num() - 1; I >= 0; --I)
	{
		if (!Shots[I].Shot.IsValid()) { Shots.RemoveAt(I); }
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		ABSEnemyProjectile* Orb = *It;
		FHeardShot* Known = Shots.FindByPredicate([Orb](const FHeardShot& S) { return S.Shot.Get() == Orb; });
		if (Known == nullptr)
		{
			Known = &Shots.AddDefaulted_GetRef();
			Known->Shot = Orb;
		}
		const float DistanceM = static_cast<float>(FVector::Dist(Orb->GetActorLocation(), Hero.GetActorLocation())) / BSWorldSoundActors::CmPerMeter;
		// Chez un invité l'hôte juge la touche : un tir passé à travers moi ne se dit pas « raté » avant sa réponse
		const float TouchM = Cast<ABSNetOrb>(Orb) != nullptr
			? (Orb->VisualRadiusCm + BSWorldSoundActors::OrbMarginCm + Hero.GetSimpleCollisionRadius()) / BSWorldSoundActors::CmPerMeter : 0.f;
		// « peut encore être frappé » = en vol : ni éclaté sur moi ou sur un mur, ni renvoyé
		if (Known->Pass.Tick(DistanceM, Orb->CanReceiveHeroHit(), Dt, Rules.ShotM, TouchM)) { Audio.PlayCue(TEXT("enemy.near_miss"), Orb->GetActorLocation(), FString(), false); }
	}
}

void UBSWorldSoundSubsystem::TickPlaces(UBSAudioSubsystem& Audio, float Dt)
{
	const FString Map = Audio.PlacesSound() ? Audio.GetSoundMap() : FString();
	const TArray<FBSPlacePoint>* Points = Audio.GetConfig().Places.Find(Map);
	FVector Center = Audio.GetStageCenter();
	if (Points != nullptr && Map == TEXT("hub"))
	{
		const TActorIterator<ABSMenuHubActor> Hub(GetWorld());
		if (!Hub) { return; }   // décor pas encore posé
		Center = Hub->GetActorLocation();
	}
	if (Map != PlacesMap)
	{
		PlacesMap = Map;
		RareLeftS.Reset();
		RareCount.Reset();
		for (int32 I = 0; Points != nullptr && I < Points->Num(); ++I)
		{
			const FBSPlacePoint& P = (*Points)[I];
			RareLeftS.Add(FBSWorldSoundRules::RareDelay(P, I, 0));
			RareCount.Add(0);
			if (!P.IsRare()) { Audio.HumAt(Center + BSArenaSpace::ToUnreal(P.At), P.Event); }
		}
	}
	for (int32 I = 0; Points != nullptr && I < Points->Num() && I < RareLeftS.Num(); ++I)
	{
		const FBSPlacePoint& P = (*Points)[I];
		if (!P.IsRare()) { continue; }
		RareLeftS[I] -= Dt;
		if (RareLeftS[I] > 0.f) { continue; }
		RareLeftS[I] = FBSWorldSoundRules::RareDelay(P, I, ++RareCount[I]);
		Audio.PlayEvent(P.Event, Center + BSArenaSpace::ToUnreal(P.At));
	}
}
