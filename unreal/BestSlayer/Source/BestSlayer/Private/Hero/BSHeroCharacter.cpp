#include "Hero/BSHeroCharacter.h"

#include "Combat/BSHeroCombatComponent.h"

ABSHeroCharacter::ABSHeroCharacter()
{
	Combat = CreateDefaultSubobject<UBSHeroCombatComponent>(TEXT("Combat"));
	Tags.Add(TEXT("Hero"));
}

float ABSHeroCharacter::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	return Combat ? Combat->ReceiveEnemyHit(Packet) : 0.f;
}

bool ABSHeroCharacter::IsTargetable() const
{
	return Combat && Combat->IsConfigured() && !Combat->IsDead();
}

float ABSHeroCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	FBSEnemyHitPacket Packet;
	Packet.Damage = DamageAmount;
	Packet.From = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation();
	Packet.Source = DamageCauser;
	const float Taken = ReceiveEnemyHit(Packet);
	if (Taken > 0.f)
	{
		// Garde les abonnés génériques du moteur (OnTakeAnyDamage) informés des PV réellement retirés
		Super::TakeDamage(Taken, DamageEvent, EventInstigator, DamageCauser);
	}
	return Taken;
}
