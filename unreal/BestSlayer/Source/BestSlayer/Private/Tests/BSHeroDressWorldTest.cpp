// L'étoffe vit sur tout corps de héros, pas seulement le tien : corps créés comme chez l'hôte (BSNetHostWorld::SeatGuest),
// chez l'invité (BSNetGuestWorld::SeatMate, coop et duel) et au hub (ABSMenuHubGameMode), sans passer par
// BSHeroControl::Seat. Dans un vrai monde Unreal ; le contrôle du cloud n'en vérifie que la syntaxe (check_models.py
// surveille le câblage).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.HeroCloth.World; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Control/BSHeroPoseAnimInstance.h"
#include "Match/BSMatchHeroes.h"
#include "Misc/AutomationTest.h"
#include "Presentation/BSModelPresenter.h"
#include "PvP/BSPvpHeroes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSHeroDressTest, "BestSlayer.HeroCloth.World.TousLesCorps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSHeroDressTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSHeroDressWorldTest"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->SetBegunPlay(true); // sans GameMode, les acteurs créés ensuite ne recevraient pas BeginPlay

	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		for (const bool bDuel : {false, true})
		{
			UClass* Class = bDuel ? BSPvpHeroes::ClassFor(Hero) : BSMatchHeroes::ClassFor(Hero);
			const FTransform At(FVector(0.0, 0.0, 100.0));
			ACharacter* Body = Class ? World->SpawnActorDeferred<ACharacter>(Class, At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
			if (!Body)
			{
				AddError(FString::Printf(TEXT("%s : corps non créé"), Hero));
				continue;
			}
			Body->FinishSpawning(At);
			const UBSModelPresenter* Model = Body->FindComponentByClass<UBSModelPresenter>();
			if (!Model || !Model->HasModel())
			{
				AddWarning(FString::Printf(TEXT("%s : modèle non importé, étoffe non contrôlée"), Hero));
				Body->Destroy();
				continue;
			}
			const UBSHeroPoseAnimInstance* Pose = Cast<UBSHeroPoseAnimInstance>(Body->GetMesh()->GetAnimInstance());
			TestNotNull(FString::Printf(TEXT("%s : corps habillé sans BSHeroControl::Seat"), Hero), Pose);
			if (Pose && TestTrue(TEXT("ses réglages sont lus"), Pose->GetSetup().IsValid()))
			{
				for (const FString& Bone : Pose->GetSetup()->Cloth.BoneNames())
				{
					TestTrue(FString::Printf(TEXT("%s : os %s dans le modèle importé"), Hero, *Bone), Body->GetMesh()->GetBoneIndex(FName(*Bone)) != INDEX_NONE);
				}
				TestEqual(FString::Printf(TEXT("%s : étoffe selon sa fiche"), Hero), Pose->GetSetup()->Cloth.bEnabled, FString(Hero) != TEXT("breche"));
			}
			Body->Destroy();
		}
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
