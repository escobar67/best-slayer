#include "Hero/Breche/BSBrecheCharacter.h"

#include "Hero/Breche/BSBrecheComponent.h"

ABSBrecheCharacter::ABSBrecheCharacter()
{
	Breche = CreateDefaultSubobject<UBSBrecheComponent>(TEXT("Breche"));
	Tags.Add(TEXT("Hero"));
}

float ABSBrecheCharacter::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	return Breche ? Breche->ReceiveEnemyHit(Packet) : 0.f;
}

bool ABSBrecheCharacter::IsTargetable() const
{
	return Breche && Breche->IsConfigured() && !Breche->IsDead();
}

bool ABSBrecheCharacter::IsHoldingGuard() const
{
	return Breche && Breche->IsGuarding();
}

float ABSBrecheCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	FBSEnemyHitPacket Packet;
	Packet.Damage = DamageAmount;
	Packet.From = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation();
	Packet.Source = DamageCauser;
	const float Taken = ReceiveEnemyHit(Packet);
	if (Taken >= 1.f)
	{
		// Garde les abonnés génériques du moteur (OnTakeAnyDamage) informés du coup (dégâts après l'armure, même pris par un bouclier)
		Super::TakeDamage(Taken, DamageEvent, EventInstigator, DamageCauser);
	}
	return Taken;
}
