#include "Enemies/Elites/BSEliteEnemies.h"

#include "Enemies/BSEnemyFx.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Vfx/BSVfxDanger.h"

namespace
{
	/** Flaque de l'Incendiaire devant le corps (tank.gd : 1,5 m ; enemy_ranged.gd : 2 m dans le sens du tir), en cm. */
	constexpr float EliteTankPoolReach = 150.f;
	constexpr float EliteTireurPoolReach = 200.f;
}

// Les valeurs de base (PV, dégâts) portent déjà la montée des vagues quand SetupFromData est appelé (ABSEnemyBase::BeginPlay).

ABSEliteFaucheur::ABSEliteFaucheur() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteFaucheur::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteFaucheur::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	Super::OnPhaseEntered(NewPhase);
	FollowLunge(NewPhase);
	// Seule la fin du bond mène à la récupération : la préparation d'un Élite ne s'interrompt pas
	if (NewPhase == EBSEnemyPhase::Recover)
	{
		Elite->NotifyAttack(GetActorLocation(), DamageScale);
	}
}

bool ABSEliteFaucheur::IsLunging() const
{
	return Elite->IsPromoted() && !IsDead() && !IsLateAttacking() && BSDangerRules::IsLive(Phase);
}

void ABSEliteFaucheur::FollowLunge(EBSEnemyPhase NewPhase)
{
	if (!IsLunging())
	{
		HideOmen();
		return;
	}
	if (NewPhase == EBSEnemyPhase::Active)
	{
		LungeFrom = GetFeet();
		// Chez l'invité, le cerveau ne tourne pas : l'axe du corps reçu de l'hôte
		LungeAlong = HasTarget() ? Brain.GetLungeDir() : Forward();
	}
	else
	{
		LungeFloor.Close();
	}
	ShowOmen();
}

FBSAttackZone ABSEliteFaucheur::LungeZone() const
{
	if (Phase == EBSEnemyPhase::Active) { return BSDangerRules::OfLunge(LungeFrom, LungeAlong, Brain.T); }
	// Il vise jusqu'au départ du bond : la bande suit la cible comme lui
	const FVector To = HasTarget() ? TargetOffset() : FVector::ZeroVector;
	return BSDangerRules::OfLunge(GetFeet(), To.Size() > 10.0 ? To : Forward(), Brain.T);
}

TArray<FBSAttackZone> ABSEliteFaucheur::DangerZones() const
{
	TArray<FBSAttackZone> Out = Super::DangerZones();
	if (IsLunging()) { Out.Add(LungeZone()); }
	return Out;
}

void ABSEliteFaucheur::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	if (!IsLunging()) { return; }
	const FBSAttackZone Zone = LungeZone();
	if (!LungeFloor.IsAround(Zone.Origin))
	{
		LungeFloor.Open(Zone.Origin, Zone.FarCm + 60.f, FloorProbe());
	}
	const float Share = Phase == EBSEnemyPhase::Active ? 1.f : FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f);
	BSEnemyFx::AttackZone(Glow, Zone, LungeFloor, Share, EBSLateKind::Gust, BSEnemyFx::FView{Camera, AIClock(), EnergyRef}, BSVfxDanger::Seen(TelegraphColor));
}

void ABSEliteFaucheur::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteTireur::ABSEliteTireur() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteTireur::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
		MuzzleHeightCm *= Elite->GetBodyScale(); // l'orbe part de la bouche du grand corps
	}
}

void ABSEliteTireur::PerformAction(const FBSEnemyIntent& Intent)
{
	Super::PerformAction(Intent);
	if (Intent.Action == EBSEnemyAction::Fire)
	{
		Elite->NotifyAttack(GetActorLocation() + Intent.ActionDir.GetSafeNormal2D() * EliteTireurPoolReach, DamageScale);
	}
}

void ABSEliteTireur::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteTank::ABSEliteTank() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteTank::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteTank::PerformAction(const FBSEnemyIntent& Intent)
{
	Super::PerformAction(Intent);
	if (Intent.Action == EBSEnemyAction::Slam)
	{
		Elite->NotifyAttack(GetActorLocation() + Forward() * EliteTankPoolReach, DamageScale);
	}
}

void ABSEliteTank::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSElitePetard::ABSElitePetard() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSElitePetard::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSElitePetard::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteFissureur::ABSEliteFissureur() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteFissureur::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteFissureur::OnEmerged()
{
	Super::OnEmerged();
	Elite->NotifyAttack(GetActorLocation(), DamageScale);
}

void ABSEliteFissureur::OnBuried(bool bBuried)
{
	Super::OnBuried(bBuried);
	Elite->SetLabelShown(!bBuried);
}

void ABSEliteFissureur::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteSoigneur::ABSEliteSoigneur() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteSoigneur::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteSoigneur::OnPulse()
{
	Super::OnPulse();
	Elite->NotifyAttack(GetActorLocation(), DamageScale);
}

void ABSEliteSoigneur::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteVolant::ABSEliteVolant() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteVolant::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteVolant::OnDiveLanded()
{
	Super::OnDiveLanded();
	Elite->NotifyAttack(GetActorLocation(), DamageScale);
}

void ABSEliteVolant::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteArpenteur::ABSEliteArpenteur() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteArpenteur::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteArpenteur::OnStruckOut(const FVector& At)
{
	Elite->NotifyAttack(FVector(At.X, At.Y, GetActorLocation().Z), DamageScale);
}

void ABSEliteArpenteur::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteBourdon::ABSEliteBourdon() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteBourdon::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteBourdon::OnStruckOut(const FVector& At)
{
	Elite->NotifyAttack(FVector(At.X, At.Y, GetActorLocation().Z), DamageScale);
}

void ABSEliteBourdon::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}

ABSEliteGlaneur::ABSEliteGlaneur() { Elite = CreateDefaultSubobject<UBSEliteComponent>(TEXT("Elite")); }

void ABSEliteGlaneur::SetupFromData(const FBSEnemyData& InData)
{
	Super::SetupFromData(InData);
	if (Elite->Promote(EnemyId, AISeed, Data, AI, Health, MaxHealth, MoveSpeedCm))
	{
		Elite->TuneBrain(Brain.T);
	}
}

void ABSEliteGlaneur::OnStruckOut(const FVector& At)
{
	Elite->NotifyAttack(FVector(At.X, At.Y, GetActorLocation().Z), DamageScale);
}

void ABSEliteGlaneur::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	Elite->NotifyDeath(GetActorLocation(), DamageScale);
}
