// Menu pause ouvert pendant une charge, dans un vrai monde Unreal : à la reprise, rien ne part, ni en partie (héros avec
// volant) ni à l'entraînement (Fantassin sans volant). Hors cloud : le contrôle du cloud n'en vérifie que la syntaxe.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Menus.World; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSHeroCombatComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/BSPlayableHero.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHeroes.h"
#include "Misc/AutomationTest.h"
#include "UI/Menus/BSMenuSubsystem.h"

/** Ouvre la même porte que Push : ce que tout menu fait au héros quand il prend les commandes. */
struct FBSMenuPauseProbe
{
	static void Take(UBSMenuSubsystem& Menus) { Menus.TakeInput(); }
};

namespace BSMenuPauseWorldTest
{
	/** Monde de jeu jetable, détruit à la fin du test. */
	struct FScopedWorld
	{
		UWorld* World = nullptr;

		FScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSMenuPauseWorldTest"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->SetBegunPlay(true); // sans GameMode, les acteurs créés ensuite ne recevraient pas BeginPlay
		}
		~FScopedWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	/** Crée le héros et le donne au joueur du monde. */
	template <typename THero> THero* SpawnPlayed(UWorld& World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		THero* Hero = World.SpawnActor<THero>(FVector(0, 0, 100), FRotator::ZeroRotator, Params);
		APlayerController* PC = World.SpawnActor<APlayerController>();
		if (Hero && PC)
		{
			// Un sol sous ses pieds : en l'air, aucune charge ne part
			AActor* Ground = World.SpawnActor<AActor>();
			UBoxComponent* Box = NewObject<UBoxComponent>(Ground);
			Box->SetBoxExtent(FVector(2000.0, 2000.0, 50.0));
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Ground->SetRootComponent(Box);
			Box->SetRelativeLocation(Hero->GetActorLocation() - FVector(0, 0, static_cast<double>(Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) + 52.0));
			Box->RegisterComponent();
			PC->Possess(Hero);
			Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		return Hero;
	}

	constexpr int32 LongEnough = 240; // 4 s : toute charge est pleine bien avant
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSMenuPauseTrainingTest, "BestSlayer.Menus.World.PauseDropsTrainingCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSMenuPauseTrainingTest::RunTest(const FString& Parameters)
{
	BSMenuPauseWorldTest::FScopedWorld Scoped;
	UBSMenuSubsystem* Menus = Scoped.World->GetSubsystem<UBSMenuSubsystem>();
	ABSPlayableHero* Hero = BSMenuPauseWorldTest::SpawnPlayed<ABSPlayableHero>(*Scoped.World);
	UBSHeroCombatComponent* Combat = Hero ? Hero->Combat : nullptr;
	if (!Menus || !Combat || !Combat->IsConfigured())
	{
		AddError(TEXT("Menus ou Fantassin de la salle d'entraînement absents"));
		return false;
	}
	TestNull(TEXT("La salle n'a pas de volant"), UBSMatchHeroRig::Of(Hero));
	int32 Lunges = 0;
	Combat->OnCombatEvent.AddLambda([&Lunges](const FBSCombatEventData& Event) { Lunges += Event.Type == EBSCombatEvent::LungeStart ? 1 : 0; });

	Combat->PressAttack();
	Combat->SetAttackHeld(true);
	for (int32 I = 0; I < BSMenuPauseWorldTest::LongEnough; ++I) { Combat->StepSimulation(); }
	TestTrue(TEXT("Estoc prêt"), Combat->GetCombat().IsCharging());

	FBSMenuPauseProbe::Take(*Menus);
	for (int32 I = 0; I < 60; ++I) { Combat->StepSimulation(); }
	TestFalse(TEXT("Charge perdue"), Combat->GetCombat().IsCharging());
	TestEqual(TEXT("L'Estoc ne part pas à la reprise"), Lunges, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSMenuPauseMatchTest, "BestSlayer.Menus.World.PauseDropsMatchCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSMenuPauseMatchTest::RunTest(const FString& Parameters)
{
	BSMenuPauseWorldTest::FScopedWorld Scoped;
	UBSMenuSubsystem* Menus = Scoped.World->GetSubsystem<UBSMenuSubsystem>();
	ABSMatchSevere* Hero = BSMenuPauseWorldTest::SpawnPlayed<ABSMatchSevere>(*Scoped.World);
	UBSSevereKitComponent* Kit = Hero ? Hero->FindComponentByClass<UBSSevereKitComponent>() : nullptr;
	UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	if (!Menus || !Kit || !Rig || !Rig->IsReady())
	{
		AddError(TEXT("Menus, Sévère ou volant absents"));
		return false;
	}
	Rig->PressAttack();
	Rig->SetAttackHeld(true);
	for (int32 I = 0; I < BSMenuPauseWorldTest::LongEnough; ++I) { Kit->StepSimulation(); }
	TestTrue(TEXT("Éventail prêt"), Kit->IsCharging());

	FBSMenuPauseProbe::Take(*Menus);
	for (int32 I = 0; I < 60; ++I) { Kit->StepSimulation(); }
	TestFalse(TEXT("Charge perdue"), Kit->IsCharging());
	TestEqual(TEXT("L'Éventail ne part pas à la reprise"), Kit->GetKit().GetBolts().Num(), 0);
	return true;
}

#endif
