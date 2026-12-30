// Un boss entre pendant un plan de mort ou de retour du héros : la vue revient au héros, elle ne reste pas figée sur la
// caméra du plan. Dans un vrai monde Unreal ; le contrôle du cloud n'en vérifie que la syntaxe.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.HeroSequence.World; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/BSPlayableHero.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroControlSeat.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Misc/AutomationTest.h"
#include "Presentation/BSBossStage.h"

struct FBSHeroLensProbe
{
	static void Ask(UBSHeroLensComponent& Lens, EBSHeroPhase Phase) { Lens.Asked = Phase; }
	static FString State(const UBSHeroLensComponent& Lens, const APlayerController& Player)
	{
		return FString::Printf(TEXT("chargé %d, joueur %d, œil %d, entrée %d, vue libre %d, plan %d, vue %s"), Lens.bLoaded ? 1 : 0, Lens.LocalPlayer() ? 1 : 0,
			Lens.Eye.IsValid() ? 1 : 0, Lens.Entrance.IsValid() ? 1 : 0, Lens.MayTakeView(Player) ? 1 : 0, Lens.IsShotActive() ? 1 : 0, *GetNameSafe(Player.GetViewTarget()));
	}
	static void Hold(UBSBossStage& Stage, bool bOn) { Stage.bHolding = bOn; }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSHeroLensBossTest, "BestSlayer.HeroSequence.World.BossTakesViewFromShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSHeroLensBossTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSHeroLensWorldTest"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->SetBegunPlay(true); // sans GameMode, les acteurs créés ensuite ne recevraient pas BeginPlay

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABSPlayableHero* Hero = World->SpawnActor<ABSPlayableHero>(FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	APlayerController* Player = World->SpawnActor<APlayerController>();
	UBSBossStage* Stage = World->GetSubsystem<UBSBossStage>();
	if (Hero && Player)
	{
		Player->SetAsLocalPlayerController(); // 5.9 : sans ULocalPlayer, un contrôleur n'est plus tenu pour local
		BSHeroControl::Seat(*Hero);
		Player->Possess(Hero);
	}
	UBSHeroLensComponent* Lens = Hero ? Hero->FindComponentByClass<UBSHeroLensComponent>() : nullptr;
	if (!Player || !Stage || !Lens)
	{
		AddError(TEXT("Héros, joueur ou mise en scène des boss absents"));
	}
	else
	{
		for (const EBSHeroPhase Phase : {EBSHeroPhase::Death, EBSHeroPhase::Respawn})
		{
			FBSHeroLensProbe::Ask(*Lens, Phase);
			Lens->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			if (!TestTrue(TEXT("Le plan tient l'image"), Player->GetViewTarget() != Hero)) { AddInfo(FBSHeroLensProbe::State(*Lens, *Player)); }
			FBSHeroLensProbe::Hold(*Stage, true);
			Lens->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("Boss qui entre : vue rendue au héros en une image"), Player->GetViewTarget() == Hero);
			TestFalse(TEXT("Le plan s'est effacé"), Lens->IsShotActive());
			FBSHeroLensProbe::Hold(*Stage, false);
		}
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
