#include "Enemies/Elites/BSEliteEnemies.h"

#include "Enemies/Elites/BSEliteComponent.h"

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
	// Seule la fin du bond mène à la récupération : la préparation d'un Élite ne s'interrompt pas
	if (NewPhase == EBSEnemyPhase::Recover)
	{
		Elite->NotifyAttack(GetActorLocation(), DamageScale);
	}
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
