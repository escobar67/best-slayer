#include "Enemies/BSEnemyProjectile.h"

#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSEnemyHit.h"
#include "Components/SphereComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyFx.h"
#include "Match/BSMatchHeroRig.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	constexpr float ProjectileStepSeconds = 1.f / BSEnemyRules::TicksPerSecond;
	constexpr int32 ProjectileMaxStepsPerFrame = 8;
	/** Ligne d'une orbe de garde : aussi loin que le regard porte, coupée au premier mur. */
	constexpr float GuardSightCm = 1400.f;
}

ABSEnemyProjectile::ABSEnemyProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("EnemyProjectile"));

	Hurtbox = CreateDefaultSubobject<USphereComponent>(TEXT("Hurtbox"));
	// Zone que l'épée du héros doit toucher pour renvoyer (projectile.gd : taille + 0,25 m).
	Hurtbox->InitSphereRadius(VisualRadiusCm + 25.f);
	Hurtbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Hurtbox->SetCollisionObjectType(ECC_WorldDynamic);
	Hurtbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	Hurtbox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Hurtbox->SetGenerateOverlapEvents(false);
	Hurtbox->SetCanEverAffectNavigation(false);
	RootComponent = Hurtbox;
}

void ABSEnemyProjectile::Launch(const FBSOrbState& InOrb, FName InDamageType, AActor* InShooter)
{
	Orb = InOrb;
	Orb.bReflected = false;
	DamageType = InDamageType;
	Shooter = InShooter;
	ShooterId = BSEnemyWorld::IdOf(InShooter);
}

void ABSEnemyProjectile::BeginPlay()
{
	Super::BeginPlay();
	Hurtbox->SetSphereRadius(VisualRadiusCm + 25.f);
	FLinearColor Body(0.06f, 0.87f, 0.02f);
	FLinearColor Core(0.58f, 1.f, 0.39f);
	const UBSGameDataSubsystem* GameData = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	if (GameData)
	{
		const TMap<FName, FLinearColor>& Colors = GameData->GetData().Feedback.OrbColors;
		if (const FLinearColor* C = Colors.Find(TEXT("body_color"))) { Body = *C; }
		if (const FLinearColor* C = Colors.Find(TEXT("core_color"))) { Core = *C; }
		if (const FLinearColor* C = Colors.Find(TEXT("reflected_color"))) { ReflectedColor = *C; }
	}
	BP_OnLaunched(Body, Core);
}

void ABSEnemyProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepAccumulator += DeltaSeconds;
	int32 Steps = 0;
	while (!bPopped && StepAccumulator >= ProjectileStepSeconds && Steps < ProjectileMaxStepsPerFrame)
	{
		StepAccumulator -= ProjectileStepSeconds;
		StepOrb(ProjectileStepSeconds);
		++Steps;
	}
	if (Steps == ProjectileMaxStepsPerFrame)
	{
		StepAccumulator = 0.f;
	}
}

void ABSEnemyProjectile::StepOrb(float Dt)
{
	if (bPopped)
	{
		return;
	}
	bool bAlive = true;
	const FVector From = GetActorLocation();
	const FVector Move = Orb.Advance(Dt, bAlive);
	GuardAge += Dt;
	if (!bAlive)
	{
		Pop(false);
		return;
	}
	const FVector To = From + Move;
	// Le décor arrête l'orbe (projectile.gd : rayon sur le calque du décor), portes et destructibles compris.
	FHitResult Wall;
	if (BSEnemyWorld::DecorBlocks(GetWorld(), From, To, this, &Wall))
	{
		SetActorLocation(Wall.ImpactPoint);
		TellImpact();
		Pop(false);
		return;
	}
	SetActorLocation(To);
	if (Orb.bStopped)
	{
		// Dans le dos du héros : elle vise le plus proche, une seule fois ; la ligne annoncée est celle qu'elle suivra
		FVector Aim = Orb.Direction * -1.0;
		TArray<AActor*> Heroes;
		TArray<FBSTargetCandidate> Found;
		BSEnemyWorld::GatherTargets(*this, Heroes, Found);
		float Best = 0.f;
		for (int32 I = 0; I < Found.Num(); ++I)
		{
			if (I == 0 || Found[I].DistanceM < Best)
			{
				Best = Found[I].DistanceM;
				Aim = Heroes[I]->GetActorLocation() - To;
			}
		}
		Orb.AimBack(Aim);
		SetActorRotation(Orb.Direction.Rotation());
		ShowGuard(Orb.GuardHold);
	}
	else if (Orb.bReleased)
	{
		HideGuard();
		UBSAudioSubsystem::Cue(this, TEXT("late.guard_release"), To);
	}
	if (Orb.bReflected)
	{
		HitEnemies(From, To);
	}
	else
	{
		HitHeroes(From, To);
	}
}

void ABSEnemyProjectile::ShowGuard(float HoldS)
{
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	GuardAge = 0.f;
	GuardTotal = FMath::Max(HoldS, 0.05f);
	GuardReachCm = GuardSightCm;
	const FVector From = GetActorLocation();
	FHitResult Wall;
	if (BSEnemyWorld::DecorBlocks(GetWorld(), From, From + Orb.Direction * GuardSightCm, this, &Wall))
	{
		GuardReachCm = static_cast<float>(FVector::Dist(From, Wall.ImpactPoint));
	}
	UBSAudioSubsystem::Cue(this, TEXT("late.guard_aim"), From);
	if (!Vfx)
	{
		return;
	}
	bGuardShown = true;
	FLinearColor Acid(0.15f, 1.f, 0.08f);
	const UBSGameDataSubsystem* GameData = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	if (const FLinearColor* Known = GameData ? GameData->GetData().Feedback.TelegraphColors.Find(TEXT("tireur")) : nullptr) { Acid = *Known; }
	Acid = BSVfxDanger::Seen(Acid);
	Vfx->SetOverlay(GuardKey(), [WeakThis = TWeakObjectPtr<ABSEnemyProjectile>(this), Acid, EnergyRef = Vfx->GetEnergyRef()](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		if (const ABSEnemyProjectile* Shot = WeakThis.Get())
		{
			BSEnemyFx::FDiveLook Look;
			Look.LineRadius = Shot->VisualRadiusCm * 0.5f;
			Look.TipRadius = Shot->VisualRadiusCm * 0.3f;
			const BSEnemyFx::FView View{Camera, Shot->GetGameTimeSinceCreation(), EnergyRef};
			const FVector At = Shot->GetActorLocation();
			BSEnemyFx::DiveLine(Glow, At, At + Shot->GetDirection() * Shot->GuardReachCm, FMath::Clamp(Shot->GuardAge / Shot->GuardTotal, 0.f, 1.f), View, Acid, Look);
		}
	});
}

void ABSEnemyProjectile::HideGuard()
{
	ABSVfxWorld* Vfx = bGuardShown ? ABSVfxWorld::Find(this) : nullptr;
	bGuardShown = false;
	if (Vfx)
	{
		Vfx->SetOverlay(GuardKey(), nullptr);
	}
}

FName ABSEnemyProjectile::GuardKey() const
{
	return FName(*FString::Printf(TEXT("OrbGuard_%u"), GetUniqueID()));
}

void ABSEnemyProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HideGuard();
	Super::EndPlay(EndPlayReason);
}

void ABSEnemyProjectile::HitHeroes(const FVector& From, const FVector& To)
{
	// Capsule balayée : un dash bien placé traverse l'orbe (le héros invulnérable renvoie 0).
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSOrbHero), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(VisualRadiusCm + 10.f), Params);
	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Actor);
		if (!Hero || Actor->ActorHasTag(TEXT("Enemy")))
		{
			continue;
		}
		FBSEnemyHitPacket Packet;
		Packet.Damage = Orb.Damage;
		Packet.Knockback = HeroKnockbackMS * BSUnits::CmPerMeter;
		Packet.From = GetActorLocation();
		Packet.DamageType = DamageType;
		Packet.Tag = TEXT("projectile");
		Packet.Source = Shooter;
		Packet.SourceId = ShooterId;
		if (Hero->ReceiveEnemyHit(Packet) > 0.f)
		{
			TellImpact();
			Pop(true);
			return;
		}
	}
}

void ABSEnemyProjectile::HitEnemies(const FVector& From, const FVector& To)
{
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSOrbEnemy), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(VisualRadiusCm + 20.f), Params);
	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		IBSHittable* Target = Cast<IBSHittable>(Actor);
		if (!Target || Actor == Reflector.Get() || !Actor->ActorHasTag(TEXT("Enemy")) || !Target->CanReceiveHeroHit())
		{
			continue;
		}
		if (Target->ReceiveHeroHit(ReflectedHit()) > 0)
		{
			TellImpact();
			Pop(true);
			return;
		}
	}
}

FBSHitPacket ABSEnemyProjectile::ReflectedHit() const
{
	FBSHitPacket Packet;
	Packet.BaseDamage = Orb.Damage;
	Packet.Knockback = FBSOrbState::EnemyKnockback;
	Packet.From = GetActorLocation() / BSUnits::CmPerMeter; // les coups du héros sont en mètres (FBSHitPacket)
	Packet.Direction = Orb.Direction;
	Packet.DamageStat = ReflectorDamageStat;
	Packet.bCrit = false; // F8 : pas de critique sur un renvoi
	Packet.TagName = TEXT("reflect"); // projectile.gd > _check_enemies : un orbe renvoyé remplit la jauge des boss (gain_reflect)
	Packet.DamageType = DamageType; // la résistance ou la faiblesse de la cible compte
	Packet.bPhysical = DamageType.IsNone() || DamageType == TEXT("physique");
	Packet.Source = Reflector;
	return Packet;
}

int32 ABSEnemyProjectile::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	if (!CanReceiveHeroHit())
	{
		return 0;
	}
	Reflector = Packet.Source;
	ReflectorDamageStat = Packet.DamageStat;
	// Renvoyé là où le héros frappe (hero_attack.gd : _attack_dir) : le corps du héros est tourné vers son coup
	// pendant la frappe. Packet.Direction (pieds du héros → orbe) ne sert que de repli.
	FVector Aim = Packet.Direction;
	if (const AActor* Hero = Packet.Source.Get())
	{
		const FVector Facing = Hero->GetActorForwardVector().GetSafeNormal2D();
		if (!Facing.IsNearlyZero())
		{
			Aim = Facing;
		}
	}
	Orb.Reflect(Aim);
	HideGuard();
	SetActorRotation(Orb.Direction.Rotation());
	BP_OnReflected(ReflectedColor, Reflector.Get());
	// Son de renvoi joué par l'orbe, à sa place (`projectile.gd:169`) : deux orbes, deux sons, chacun où il est (S28).
	// Les héros ne jouent plus de son de renvoi groupé (BSMatchHeroRig, UBSAudioSubsystem::HandleOrbsReflected).
	const UBSMatchHeroRig* By = UBSMatchHeroRig::Of(Packet.Source.Get());
	const UBSAudioSubsystem::FAside Theirs(this, By ? By->GetAsideDb() : 0.f);   // le renvoi est à celui qui renvoie
	UBSAudioSubsystem::Cue(this, TEXT("hero.reflect"), GetActorLocation());
	// Aucun dégât sur l'orbe : rien à compter côté héros (pas de chiffre de dégâts).
	return 0;
}

void ABSEnemyProjectile::TellImpact()
{
	// L'orbe d'un boss éclate contre un mur ou un corps : le même nom part chez l'invité (BSNetSounds::IsBossAlert)
	if (const ABSBossBase* From = Cast<ABSBossBase>(Shooter.Get()))
	{
		UBSAudioSubsystem::Cue(this, TEXT("boss.orb_impact"), GetActorLocation(), From->BossId.ToString(), true);
	}
}

void ABSEnemyProjectile::Pop(bool bHit)
{
	if (bPopped)
	{
		return;
	}
	bPopped = true;
	HideGuard();
	Hurtbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorTickEnabled(false);
	BP_OnPop(GetActorLocation(), bHit);
	SetLifeSpan(FMath::Max(PopLingerSeconds, 0.01f));
}
