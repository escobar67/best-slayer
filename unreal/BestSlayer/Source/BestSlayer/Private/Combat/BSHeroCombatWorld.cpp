// Le monde vu par le kit du Fantassin (IBSHeroWorld) : requêtes de collision, coups et orbes, en mètres.
// Mêmes règles que UBSRosterKitComponent (héros du roster).

#include "Combat/BSHeroCombatComponent.h"

#include "Bosses/BSBossBase.h"
#include "Combat/BSHitGeometry.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/BSKitHitPacket.h"

namespace BSHeroCombatWorldDetail
{
	constexpr double WorldCm = 100.0;
	/** Pas fixe de la simulation (60 Hz), celui de UBSHeroCombatComponent. */
	constexpr double WorldStepS = 1.0 / 60.0;
	/** `_clip_path` : arrêt 8 cm avant le mur ; `_floor_point` : de +0,5 m à −6 m. */
	constexpr double WallGapM = 0.08;
	constexpr double FloorUpM = 0.5;
	constexpr double FloorDownM = 6.0;
	/** `enemy_base.gd` : l'élan d'un recul perd 30 m/s par seconde. */
	constexpr float PullDecay = 30.f;

	bool FirstWallOn(const UWorld& World, const FVector& From, const FVector& To, const AActor* Ignored, FVector& OutPoint)
	{
		TArray<FHitResult> Hits;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSHeroCombatWall), false, Ignored);
		World.LineTraceMultiByObjectType(Hits, From * WorldCm, To * WorldCm, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		const FHitResult* First = nullptr;
		for (const FHitResult& Hit : Hits)
		{
			if (!Hit.bStartPenetrating && (First == nullptr || Hit.Time < First->Time))
			{
				First = &Hit;
			}
		}
		if (First == nullptr)
		{
			return false;
		}
		OutPoint = First->ImpactPoint / WorldCm;
		return true;
	}

	/** Pieds et hauteur (m) : capsule, sinon bornes. */
	void BodyOf(const AActor& Target, FVector& OutFeet, float& OutHeight)
	{
		const ACharacter* TargetCharacter = Cast<ACharacter>(&Target);
		if (const UCapsuleComponent* Capsule = TargetCharacter ? TargetCharacter->GetCapsuleComponent() : nullptr)
		{
			const double Half = Capsule->GetScaledCapsuleHalfHeight();
			OutFeet = (Target.GetActorLocation() - FVector(0.0, 0.0, Half)) / WorldCm;
			OutHeight = static_cast<float>(2.0 * Half / WorldCm);
			return;
		}
		FVector Origin;
		FVector Extent;
		Target.GetActorBounds(true, Origin, Extent);
		OutFeet = (Origin - FVector(0.0, 0.0, Extent.Z)) / WorldCm;
		OutHeight = static_cast<float>(2.0 * Extent.Z / WorldCm);
	}
}

AActor* UBSHeroCombatComponent::KnownActor(uint64 Id) const
{
	const TWeakObjectPtr<AActor>* Found = KnownTargets.Find(Id);
	return Found ? Found->Get() : nullptr;
}

template <typename TTest>
void UBSHeroCombatComponent::CollectTargets(const FVector& Ref, float RadiusMeters, bool bProjectiles, TTest Test, TArray<uint64>& Out) const
{
	struct FFound
	{
		uint64 Key = 0;
		double Dist = 0.0;
	};
	TArray<FFound> Found;
	for (const FCandidate& C : GatherCandidates(Ref, RadiusMeters))
	{
		const AActor* A = C.Actor.Get();
		if (A && A->ActorHasTag(EnemyProjectileTag) == bProjectiles && Test(C))
		{
			FFound& F = Found.AddDefaulted_GetRef();
			F.Key = static_cast<uint64>(A->GetUniqueID());
			F.Dist = (C.Feet - Ref).SizeSquared();
		}
	}
	// Contrat de IBSHeroWorld : distance croissante, puis identifiant (parties déterministes)
	Found.Sort([](const FFound& A, const FFound& B) { return A.Dist != B.Dist ? A.Dist < B.Dist : A.Key < B.Key; });
	Out.Reset();
	for (const FFound& F : Found)
	{
		Out.Add(F.Key);
	}
}

FVector UBSHeroCombatComponent::ClipPath(const FVector& From, const FVector& To) const
{
	FVector Wall;
	const UWorld* World = GetWorld();
	if (!World || !BSHeroCombatWorldDetail::FirstWallOn(*World, From, To, GetOwner(), Wall))
	{
		return To;
	}
	return Wall - (To - From).GetSafeNormal() * BSHeroCombatWorldDetail::WallGapM;
}

FVector UBSHeroCombatComponent::FloorPoint(const FVector& P) const
{
	FVector Floor;
	const UWorld* World = GetWorld();
	const bool bFound = World && BSHeroCombatWorldDetail::FirstWallOn(*World, P + FVector(0.0, 0.0, BSHeroCombatWorldDetail::FloorUpM),
		P - FVector(0.0, 0.0, BSHeroCombatWorldDetail::FloorDownM), GetOwner(), Floor);
	return bFound ? Floor : P;
}

void UBSHeroCombatComponent::QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const
{
	CollectTargets(CenterFeet, Radius, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::DiscHits(CenterFeet, Radius, FBSHeroCombat::DiscHeight, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSHeroCombatComponent::QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	CollectTargets(From, static_cast<float>((To - From).Size()) + Radius, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSHeroCombatComponent::QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const
{
	CollectTargets(OriginFeet, Reach, false, [&](const FCandidate& T)
	{
		return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, FBSHeroCombat::SwingMinZ, FBSHeroCombat::SwingMaxZ,
			T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSHeroCombatComponent::QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const
{
	const FVector Forward = Dir.GetSafeNormal2D();
	CollectTargets(OriginFeet, Length + HalfWidth, false, [&](const FCandidate& T)
	{
		const FVector Rel = T.Feet - OriginFeet;
		const double Along = Rel.X * Forward.X + Rel.Y * Forward.Y;
		const double Side = FMath::Abs(Rel.Y * Forward.X - Rel.X * Forward.Y);
		return Along >= -T.Radius && Along <= Length + T.Radius && Side <= HalfWidth + T.Radius
			&& BSHitGeometry::InVerticalBand(OriginFeet, FBSHeroCombat::SwingMinZ, FBSHeroCombat::SwingMaxZ, T.Feet, T.Height);
	}, Out);
}

bool UBSHeroCombatComponent::TargetFeet(uint64 Id, FVector& OutFeet) const
{
	const AActor* A = KnownActor(Id);
	if (!A)
	{
		return false;
	}
	float Height = 0.f;
	BSHeroCombatWorldDetail::BodyOf(*A, OutFeet, Height);
	return true;
}

bool UBSHeroCombatComponent::TargetCenter(uint64 Id, FVector& OutCenter) const
{
	const AActor* A = KnownActor(Id);
	if (!A)
	{
		return false;
	}
	float Height = 0.f;
	BSHeroCombatWorldDetail::BodyOf(*A, OutCenter, Height);
	OutCenter.Z += 0.5 * Height;
	return true;
}

bool UBSHeroCombatComponent::IsAlive(uint64 Id) const
{
	const AActor* A = KnownActor(Id);
	if (!A)
	{
		return false;
	}
	if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(A))
	{
		return !Enemy->IsDead();
	}
	if (const ABSBossBase* Boss = Cast<ABSBossBase>(A))
	{
		return !Boss->IsDead(); // un boss invulnérable un instant garde ses marques
	}
	const IBSHittable* Hittable = Cast<IBSHittable>(A);
	return Hittable ? Hittable->CanReceiveHeroHit() : A->ActorHasTag(EnemyTag);
}

bool UBSHeroCombatComponent::IsWindingUp(uint64 Id) const
{
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(KnownActor(Id));
	return Enemy && Enemy->IsWindingUp();
}

bool UBSHeroCombatComponent::InterruptWindup(uint64 Id)
{
	ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(KnownActor(Id));
	return Enemy && Enemy->InterruptWindup(GetOwner());
}

bool UBSHeroCombatComponent::HasClearShot(const AActor& Target, const FVector& TargetFeetMeters, const FBSKitHit& Hit) const
{
	if (!Cover.bEnabled || Cover.ExemptTags.Contains(Hit.Tag)
		|| (TargetFeetMeters - Hit.From).SizeSquared2D() < static_cast<double>(Cover.MinDistance) * Cover.MinDistance)
	{
		return true;
	}
	const float TopLift = Target.ActorHasTag(TEXT("Boss")) ? Cover.BossTargetLift : Cover.TargetLift;
	return HasClearLine(Hit.From + FVector(0.0, 0.0, Cover.OriginLift), TargetFeetMeters + FVector(0.0, 0.0, TopLift));
}

FBSKitHitResult UBSHeroCombatComponent::ApplyHit(uint64 Id, const FBSKitHit& Hit)
{
	FBSKitHitResult Result;
	AActor* A = KnownActor(Id);
	IBSHittable* Hittable = Cast<IBSHittable>(A);
	FVector Feet;
	if (!Hittable || !Hittable->CanReceiveHeroHit() || !TargetFeet(Id, Feet) || (Hit.bArea && !HasClearShot(*A, Feet, Hit)))
	{
		return Result;
	}
	const bool bRolledCrit = Hit.bCanCrit && Config.CritChance > 0.f && CritStream.FRand() < Config.CritChance;
	const bool bEmpowered = Combat.IsEmpowered();
	const bool bFirstEmpowered = Combat.IsEmpoweredUnspent();
	FBSHitPacket Packet = BSKitHitPacket::Make(Hit, Feet, bRolledCrit, Config.CritDamage, Config.DamageMult * Combat.EmpoweredDamageFactor(),
		ChainFree, ChainSoftCap, GetOwner());
	Packet.Tag = BSHeroTags::FromName(Hit.Tag);
	const bool bWasWindingUp = IsWindingUp(Id);
	Result.Final = Hittable->ReceiveHeroHit(Packet);
	if (Result.Final <= 0)
	{
		return Result;
	}
	Result.bCrit = Packet.bCrit;
	Result.bKilled = !IsAlive(Id);
	Result.bInterrupted = bWasWindingUp && !Result.bKilled && !IsWindingUp(Id);
	if (bEmpowered)
	{
		Combat.SpendEmpowered();
	}
	FKitLanded& Landed = KitLanded.AddDefaulted_GetRef();
	Landed.Target = A;
	Landed.Packet = Packet;
	Landed.Final = Result.Final;
	Landed.bFirstEmpowered = bFirstEmpowered;
	return Result;
}

void UBSHeroCombatComponent::CreditItemHit(const FString& Tag, bool bKilled)
{
	if (bKitReady)
	{
		FBSKitHitResult Result;
		Result.Final = 1;
		Result.bKilled = bKilled;
		Kit.NoteHit(Tag, Result);
	}
}

void UBSHeroCombatComponent::GetMarkedTargets(TArray<AActor*>& OutTargets, TArray<int32>& OutMarks) const
{
	OutTargets.Reset();
	OutMarks.Reset();
	TArray<uint64> Ids;
	Kit.MarkedTargets(Ids);
	for (const uint64 Id : Ids)
	{
		if (AActor* A = KnownActor(Id))
		{
			OutTargets.Add(A);
			OutMarks.Add(Kit.MarksOn(Id));
		}
	}
}

void UBSHeroCombatComponent::GetBladeViews(TArray<FBSBladeView>& Out) const
{
	Out.Reset();
	for (const FBSBlade& Blade : Kit.GetBlades())
	{
		FBSBladeView& View = Out.AddDefaulted_GetRef();
		View.Id = Blade.Id;
		View.Location = (Blade.Position + Blade.Velocity * Accumulator) * BSHeroCombatWorldDetail::WorldCm;
		View.Heading = Blade.Velocity.GetSafeNormal(UE_SMALL_NUMBER, Blade.Direction);
		View.Course = Blade.Direction.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		View.bEnergy = Blade.bFromUlt;
	}
}

void UBSHeroCombatComponent::Stun(uint64 Id, float Seconds)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(KnownActor(Id)))
	{
		Enemy->Stun(Seconds);
	}
}

void UBSHeroCombatComponent::PullToward(uint64 Id, const FVector& Center, float Strength)
{
	// `enemy_base.gd > pull_toward` : seuls les monstres sont tirés, jamais un boss, un héros adverse ni un Fanal ;
	// élan vers le centre × (1 − résistance au recul)
	ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(KnownActor(Id));
	FVector Feet;
	if (!Enemy || Enemy->ActorHasTag(TEXT("Boss")) || !TargetFeet(Id, Feet))
	{
		return;
	}
	const FVector Flat(Center.X - Feet.X, Center.Y - Feet.Y, 0.0);
	if (Flat.SizeSquared() < 1e-4)
	{
		return;
	}
	const UGameInstance* Game = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UBSGameDataSubsystem* GameData = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	const FBSEnemyData* EnemyData = GameData ? GameData->FindEnemy(Enemy->EnemyId) : nullptr;
	const float Resist = EnemyData ? EnemyData->KnockbackResist : 0.f;
	KitPulls.RemoveAll([Id](const FKitPull& Existing) { return Existing.Id == Id; });
	FKitPull& Pull = KitPulls.AddDefaulted_GetRef();
	Pull.Id = Id;
	Pull.Direction = Flat.GetSafeNormal();
	Pull.Speed = Strength * (1.f - FMath::Clamp(Resist, 0.f, 1.f));
}

void UBSHeroCombatComponent::StepKitPulls()
{
	for (int32 I = KitPulls.Num() - 1; I >= 0; --I)
	{
		FKitPull& Pull = KitPulls[I];
		AActor* A = KnownActor(Pull.Id);
		if (!A || Pull.Speed <= 0.f || !IsAlive(Pull.Id))
		{
			KitPulls.RemoveAt(I);
			continue;
		}
		A->AddActorWorldOffset(Pull.Direction * (Pull.Speed * BSHeroCombatWorldDetail::WorldStepS * BSHeroCombatWorldDetail::WorldCm), true);
		Pull.Speed -= BSHeroCombatWorldDetail::PullDecay * static_cast<float>(BSHeroCombatWorldDetail::WorldStepS);
	}
}

void UBSHeroCombatComponent::QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	CollectTargets(From, static_cast<float>((To - From).Size()) + Radius, true, [&](const FCandidate& T)
	{
		return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height);
	}, Out);
}

bool UBSHeroCombatComponent::ReflectProjectile(uint64 Id, const FVector& Dir)
{
	ABSEnemyProjectile* Orb = Cast<ABSEnemyProjectile>(KnownActor(Id));
	AActor* Hero = GetOwner();
	if (!Orb || !Hero || !Orb->CanReceiveHeroHit())
	{
		return false;
	}
	// L'orbe repart dans l'axe du corps du héros : on l'aligne le temps du renvoi (la lame vole loin de lui)
	const FRotator Before = Hero->GetActorRotation();
	Hero->SetActorRotation(FRotator(0.0, BSHitGeometry::YawFromDir(Dir), 0.0));
	FBSHitPacket Packet;
	Packet.From = FeetMeters();
	Packet.Direction = Dir;
	Packet.DamageStat = Config.DamageMult;
	Packet.Source = Hero;
	Orb->ReceiveHeroHit(Packet);
	Hero->SetActorRotation(Before);
	return Orb->IsReflected();
}

int32 UBSHeroCombatComponent::BlockProjectilesInBox(const FVector& /*OriginFeet*/, const FVector& /*Dir*/, float /*Width*/, float /*HalfThickness*/)
{
	return 0; // le Fantassin n'a pas de mur
}

FVector UBSHeroCombatComponent::MoveHero(const FVector& /*Delta*/)
{
	return TickFeet; // ses déplacements passent par FBSHeroCombat
}

float UBSHeroCombatComponent::RandomUnit()
{
	return CritStream.FRand();
}
