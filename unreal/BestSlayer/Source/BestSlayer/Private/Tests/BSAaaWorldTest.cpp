// Effets AAA dans un vrai monde Unreal (Unreal seulement, pas en cloud) : les coups de chaque héros de partie arrivent bien
// jusqu'à ABSAaaWorld. Un branchement oublié ne se voit ni à la compilation ni sur les aperçus.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSHeroCombatComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHeroes.h"
#include "Vfx/BSAaaWorld.h"

namespace BSAaaWorldTest
{
	struct FAaaScopedWorld
	{
		UWorld* World = nullptr;

		FAaaScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSAaaWorldTest"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->SetBegunPlay(true);
		}

		~FAaaScopedWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		template <typename T>
		T* Add(double X)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<T>(FVector(X, 0, 100), FRotator::ZeroRotator, Params);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSAaaFantassinHitsTest, "BestSlayer.Aaa.Monde.CoupsDuFantassin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBSAaaFantassinHitsTest::RunTest(const FString& Parameters)
{
	BSAaaWorldTest::FAaaScopedWorld Stage;
	ABSAaaWorld* Fx = Stage.Add<ABSAaaWorld>(0.0);
	ABSMatchFantassin* Hero = Stage.Add<ABSMatchFantassin>(0.0);
	ACharacter* Enemy = Stage.Add<ACharacter>(150.0);
	UBSHeroCombatComponent* Combat = Hero ? Hero->FindComponentByClass<UBSHeroCombatComponent>() : nullptr;
	if (!TestTrue(TEXT("Monde prêt"), Fx && Enemy && Combat && UBSMatchHeroRig::Of(Hero)))
	{
		return false;
	}
	Fx->WatchHero(Hero);
	FBSHitPacket Packet;
	Packet.Direction = FVector(1, 0, 0);
	Combat->OnHitLanded.Broadcast(Enemy, Packet, 10);
	TestEqual(TEXT("Un coup du Fantassin de partie est reçu une fois"), Fx->GetHitsHeard(), 1);
	Packet.bCrit = true;
	Combat->OnHitLanded.Broadcast(Enemy, Packet, 20);
	TestEqual(TEXT("Un critique aussi, sans doublon"), Fx->GetHitsHeard(), 2);
	return true;
}

#endif
