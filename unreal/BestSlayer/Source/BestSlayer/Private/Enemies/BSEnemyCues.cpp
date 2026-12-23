#include "Enemies/BSEnemyCues.h"

#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Vfx/BSVfxWorld.h"

BSEnemyCues::FOnEnemyCue& BSEnemyCues::OnCue()
{
	static FOnEnemyCue Delegate;
	return Delegate;
}

void BSEnemyCues::ShakeNear(const UObject* Context, FName Key, const FVector& At)
{
	ABSVfxWorld* Stage = ABSVfxWorld::Find(Context);
	const APawn* Hero = Stage ? UGameplayStatics::GetPlayerPawn(Stage, 0) : nullptr;
	const UGameInstance* Game = Stage ? Stage->GetGameInstance() : nullptr;
	const UBSGameDataSubsystem* GameData = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	const FVector2D* Near = GameData ? GameData->GetData().Feedback.ShakeNear.Find(Key) : nullptr;
	if (!Hero || !Near || Near->Y <= 0.0)
	{
		return;
	}
	const float Left = 1.f - static_cast<float>(FVector::Dist(Hero->GetActorLocation(), At) / BSUnits::Meters(static_cast<float>(Near->Y)));
	if (Left > 0.f)
	{
		Stage->OnFeltShake.Broadcast(static_cast<float>(Near->X) * Left * Left, (Hero->GetActorLocation() - At).GetSafeNormal2D(), 0.f);
	}
}
