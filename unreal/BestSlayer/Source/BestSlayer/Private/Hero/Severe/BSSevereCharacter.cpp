#include "Hero/Severe/BSSevereCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"

ABSSevereCharacter::ABSSevereCharacter()
{
	Kit = CreateDefaultSubobject<UBSSevereKitComponent>(TEXT("Kit"));
	Tags.Add(TEXT("Hero"));
	// La caméra de jeu ne bute que sur le décor (player.tscn : bras limité au monde) : jamais sur un combattant
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

float ABSSevereCharacter::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet)
{
	return Kit ? Kit->ReceiveEnemyHit(Packet) : 0.f;
}

bool ABSSevereCharacter::IsTargetable() const
{
	return Kit && Kit->IsConfigured() && !Kit->IsDead();
}

float ABSSevereCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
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
