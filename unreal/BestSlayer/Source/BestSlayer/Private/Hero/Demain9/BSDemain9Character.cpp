#include "Hero/Demain9/BSDemain9Character.h"

#include "Components/CapsuleComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"

ABSDemain9Character::ABSDemain9Character()
{
	Kit = CreateDefaultSubobject<UBSDemain9KitComponent>(TEXT("Kit"));
	Tags.Add(TEXT("Hero"));
	// La caméra de jeu ne bute que sur le décor (player.tscn : bras limité au monde) : jamais sur un combattant
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

float ABSDemain9Character::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	return Kit ? Kit->ReceiveEnemyHit(Packet) : 0.f;
}

bool ABSDemain9Character::IsTargetable() const
{
	return Kit && Kit->IsConfigured() && !Kit->IsDead();
}

float ABSDemain9Character::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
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
