#include "Hero/Breche/BSBrecheCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Hero/Breche/BSBrecheComponent.h"

ABSBrecheCharacter::ABSBrecheCharacter()
{
	Breche = CreateDefaultSubobject<UBSBrecheComponent>(TEXT("Breche"));
	Tags.Add(TEXT("Hero"));
	// La caméra de jeu ne bute que sur le décor (player.tscn : bras limité au monde) : jamais sur un combattant
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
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
