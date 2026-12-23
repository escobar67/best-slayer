#include "Tutorial/BSTrainingHeroes.h"

namespace BSTrainingHeroesDetail
{
	static const FName& ShieldTag()
	{
		static const FName Tag(TEXT("BSTrainingShield"));
		return Tag;
	}
}

float ABSTrainingFantassin::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) { return BSTrainingHeroes::HasShield(this) ? 0.f : Super::ReceiveEnemyHit(Packet); }
float ABSTrainingSevere::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) { return BSTrainingHeroes::HasShield(this) ? 0.f : Super::ReceiveEnemyHit(Packet); }
float ABSTrainingDemain9::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) { return BSTrainingHeroes::HasShield(this) ? 0.f : Super::ReceiveEnemyHit(Packet); }
float ABSTrainingBreche::ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) { return BSTrainingHeroes::HasShield(this) ? 0.f : Super::ReceiveEnemyHit(Packet); }

UClass* BSTrainingHeroes::ClassFor(const FString& HeroId)
{
	if (HeroId == TEXT("fantassin")) { return ABSTrainingFantassin::StaticClass(); }
	if (HeroId == TEXT("severe")) { return ABSTrainingSevere::StaticClass(); }
	if (HeroId == TEXT("demain_9")) { return ABSTrainingDemain9::StaticClass(); }
	if (HeroId == TEXT("breche")) { return ABSTrainingBreche::StaticClass(); }
	return nullptr;
}

void BSTrainingHeroes::SetShield(AActor* Hero, bool bOn)
{
	if (Hero == nullptr || HasShield(Hero) == bOn)
	{
		return;
	}
	if (bOn) { Hero->Tags.Add(BSTrainingHeroesDetail::ShieldTag()); }
	else { Hero->Tags.Remove(BSTrainingHeroesDetail::ShieldTag()); }
}

bool BSTrainingHeroes::HasShield(const AActor* Hero)
{
	return Hero != nullptr && Hero->Tags.Contains(BSTrainingHeroesDetail::ShieldTag());
}
