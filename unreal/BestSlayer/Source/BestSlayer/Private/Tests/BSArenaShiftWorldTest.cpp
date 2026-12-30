// Pièges d'arène dans un vrai monde Unreal (sur PC seulement, le faux monde du cloud n'a ni corps ni chevauchements) :
// un ennemi posé sous un piège perd en un passage la part écrite dans Data/arena_mue.json, le héros au centre ne perd rien.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.ArenaShift.World; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSHeroCombatComponent.h"
#include "Components/BoxComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/BSHeroCharacter.h"
#include "Match/BSArenaShiftStage.h"
#include "Waves/BSWaveWorld.h"

namespace BSArenaShiftWorldTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	constexpr float Frame = 1.f / 60.f;

	/** Partie jetable : les données du jeu et un sol plat de 80 m, dessus à Z = 0. */
	struct FTrapGame
	{
		UGameInstance* Game = nullptr;
		UWorld* World = nullptr;

		FTrapGame()
		{
			Game = NewObject<UGameInstance>(GEngine);
			Game->AddToRoot();
			Game->InitializeStandalone(TEXT("BSArenaShiftWorldTest"));
			World = Game->GetWorld();
			if (!World) { return; }
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->SetBegunPlay(true);
			AActor* Floor = World->SpawnActor<AActor>();
			UBoxComponent* Box = NewObject<UBoxComponent>(Floor);
			Box->SetBoxExtent(FVector(4000.0, 4000.0, 50.0));
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Floor->SetRootComponent(Box);
			Box->SetRelativeLocation(FVector(0.0, 0.0, -50.0));
			Box->RegisterComponent();
		}

		~FTrapGame()
		{
			Game->Shutdown();
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
			Game->RemoveFromRoot();
		}

		bool IsReady() const
		{
			const UBSGameDataSubsystem* Data = Game->GetSubsystem<UBSGameDataSubsystem>();
			return World && Data && Data->IsLoaded();
		}

		/** Un corps posé là, qui ne bouge plus. */
		template <typename T> T* Stand(const FVector2D& At) const
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			T* Body = World->SpawnActor<T>(BSWaveWorld::ToWorld(At, FVector::ZeroVector) + FVector(0.0, 0.0, 95.0), FRotator::ZeroRotator, Params);
			if (Body)
			{
				Body->SetActorTickEnabled(false);
				Body->GetCharacterMovement()->DisableMovement();
			}
			return Body;
		}

		void Run() const
		{
			World->Tick(LEVELTICK_All, Frame);
			++GFrameCounter;
		}
	};

	/** Le piège de ce boss, un passage entier de sa première pièce. */
	bool OnePass(FAutomationTestBase& Test, const TCHAR* Boss, EBSArenaTrap Kind)
	{
		FTrapGame Game;
		if (!Test.TestTrue(TEXT("Partie de test prête (monde, JSON)"), Game.IsReady())) { return false; }
		ABSArenaShift* Traps = ABSArenaShift::Ensure(*Game.World, FVector::ZeroVector, true, TEXT("cour"));
		if (!Test.TestNotNull(TEXT("Arène changeante"), Traps)
			|| !Test.TestTrue(TEXT("Piège posé"), Traps->Arise(Boss, 7, [](const FVector2D&) { return true; }, TArray<FVector2D>(), true)))
		{
			return false;
		}
		const FBSArenaShift& Rules = Traps->GetRules();
		const FBSTrapSet& Set = Rules.GetSets()[0];
		const FBSTrapTuning* Tuning = Rules.TuningOf(Kind);
		if (!Test.TestTrue(TEXT("Bon piège"), Tuning && Set.Kind == Kind)) { return false; }

		// Au milieu du premier coup, et au centre de l'arène
		const FBSTrapStrike First = Rules.StrikeOf(Set, 0, 0);
		ABSFaucheur* Foe = Game.Stand<ABSFaucheur>((First.From + First.To) * 0.5);
		ABSHeroCharacter* Hero = Game.Stand<ABSHeroCharacter>(FVector2D(0.0, 0.0));
		if (!Test.TestNotNull(TEXT("Ennemi"), Foe) || !Test.TestTrue(TEXT("Héros"), Hero && Hero->Combat)) { return false; }
		const float FoeMax = Foe->GetMaxHealth(), HeroFull = Hero->Combat->GetHealth();

		// Endormi : rien ne frappe
		const int32 PassFrames = FMath::CeilToInt(static_cast<float>(Tuning->PeriodS()) / Frame);
		for (int32 I = 0; I < PassFrames; ++I) { Game.Run(); }
		Test.TestEqual(TEXT("Entre deux vagues, le piège dort"), Foe->GetHealth(), FoeMax);

		// Éveillé : un passage entier de la première pièce, jusqu'au début du suivant
		Traps->SetAwake(true);
		for (int32 I = 0; I < PassFrames * 3 + 60 && Rules.BeatOf(Set, 0).Turn < 1; ++I) { Game.Run(); }
		Test.TestTrue(TEXT("Passage fini"), Rules.BeatOf(Set, 0).Turn >= 1);
		Test.TestEqual(TEXT("L'ennemi dessous perd la part annoncée"), Foe->GetHealth(), FoeMax * (1.f - Tuning->Foes), FoeMax * 0.02f);
		Test.TestEqual(TEXT("Au centre, le héros ne perd rien"), Hero->Combat->GetHealth(), HeroFull);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaShiftWorldHammersTest, "BestSlayer.ArenaShift.World.HammersCrushTheFoeUnderThem", BSArenaShiftWorldTest::Flags)
bool FBSArenaShiftWorldHammersTest::RunTest(const FString& Parameters)
{
	return BSArenaShiftWorldTest::OnePass(*this, TEXT("contremaitre"), EBSArenaTrap::Hammers);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaShiftWorldPitsTest, "BestSlayer.ArenaShift.World.PitsBurnTheFoeOnlyWhenTheyOverflow", BSArenaShiftWorldTest::Flags)
bool FBSArenaShiftWorldPitsTest::RunTest(const FString& Parameters)
{
	return BSArenaShiftWorldTest::OnePass(*this, TEXT("mere_crachat"), EBSArenaTrap::Pits);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaShiftWorldPylonsTest, "BestSlayer.ArenaShift.World.PylonsStrikeTheFoeOncePerPass", BSArenaShiftWorldTest::Flags)
bool FBSArenaShiftWorldPylonsTest::RunTest(const FString& Parameters)
{
	return BSArenaShiftWorldTest::OnePass(*this, TEXT("astrarique"), EBSArenaTrap::Pylons);
}

#endif // WITH_DEV_AUTOMATION_TESTS
