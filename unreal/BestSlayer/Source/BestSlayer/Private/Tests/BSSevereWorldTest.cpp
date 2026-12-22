// Tests de Sévère dans un vrai monde Unreal (rayons, réapparition) : hors cloud, le faux monde ne peut pas les prouver.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Severe.World; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/BSHeroHurtHooks.h"
#include "Hero/Severe/BSSevereCharacter.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Misc/AutomationTest.h"

namespace BSSevereWorldTest
{
	/** Monde de jeu jetable, détruit à la fin du test. */
	struct FScopedWorld
	{
		UWorld* World = nullptr;

		FScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSSevereWorldTest"));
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

	/** Mur plein : boîte centrée en CenterCm, demi-côtés HalfCm. */
	void AddWall(UWorld& World, const FVector& CenterCm, const FVector& HalfCm)
	{
		AActor* Wall = World.SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
		Box->SetBoxExtent(HalfCm);
		Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Box->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Box);
		Box->RegisterComponent();
		Wall->SetActorLocation(CenterCm);
	}

	UBSSevereKitComponent* SpawnKit(UWorld& World, const FVector& AtCm)
	{
		ABSSevereCharacter* Hero = World.SpawnActor<ABSSevereCharacter>(AtCm, FRotator::ZeroRotator);
		return Hero ? Hero->FindComponentByClass<UBSSevereKitComponent>() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSSevereWorldClipTest, "BestSlayer.Severe.World.RayLeavesTheWallItStartsIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSSevereWorldClipTest::RunTest(const FString& Parameters)
{
	BSSevereWorldTest::FScopedWorld Scoped;
	UBSSevereKitComponent* Kit = BSSevereWorldTest::SpawnKit(*Scoped.World, FVector(0.0, -300.0, 100.0));
	if (!TestNotNull(TEXT("Kit créé"), Kit))
	{
		return false;
	}
	// Mur A autour de l'origine (1 m de côté), mur B de x = 5 m à 6 m
	BSSevereWorldTest::AddWall(*Scoped.World, FVector(0.0, 0.0, 100.0), FVector(50.0, 50.0, 100.0));
	BSSevereWorldTest::AddWall(*Scoped.World, FVector(550.0, 0.0, 100.0), FVector(50.0, 50.0, 100.0));
	const FVector Inside(0.0, 0.0, 1.0);
	TestTrue(TEXT("Départ dans un mur : le trajet libre va au bout"),
		(Kit->ClipPath(Inside, FVector(4.0, 0.0, 1.0)) - FVector(4.0, 0.0, 1.0)).Size() < 0.01);
	TestTrue(TEXT("Départ dans un mur : le mur suivant arrête, 8 cm avant"),
		(Kit->ClipPath(Inside, FVector(8.0, 0.0, 1.0)) - FVector(4.92, 0.0, 1.0)).Size() < 0.01);
	TestTrue(TEXT("Départ dehors : le mur arrête"),
		(Kit->ClipPath(FVector(-3.0, 0.0, 1.0), FVector(3.0, 0.0, 1.0)) - FVector(-0.58, 0.0, 1.0)).Size() < 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSSevereWorldRespawnTest, "BestSlayer.Severe.World.RespawnPlacesAndProtects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSSevereWorldRespawnTest::RunTest(const FString& Parameters)
{
	BSSevereWorldTest::FScopedWorld Scoped;
	UBSSevereKitComponent* Kit = BSSevereWorldTest::SpawnKit(*Scoped.World, FVector(0.0, 0.0, 100.0));
	ABSSevereCharacter* Hero = Kit ? Cast<ABSSevereCharacter>(Kit->GetOwner()) : nullptr;
	if (!TestNotNull(TEXT("Sévère créée"), Hero) || !TestTrue(TEXT("Données lues"), Kit->IsConfigured()))
	{
		return false;
	}
	FBSEnemyHitPacket Packet;
	Packet.Damage = 9999.f;
	Hero->ReceiveEnemyHit(Packet);
	TestTrue(TEXT("Morte"), Kit->IsDead());
	Hero->GetCharacterMovement()->Velocity = FVector(0.0, 0.0, -900.0);

	const FVector At(4000.0, 2000.0, 100.0);
	Kit->RespawnHero(At, 2.f);
	TestFalse(TEXT("Vivante"), Kit->IsDead());
	TestTrue(TEXT("À sa place"), Hero->GetActorLocation().Equals(At, 0.1));
	TestTrue(TEXT("À l'arrêt"), Hero->GetCharacterMovement()->Velocity.IsNearlyZero());
	TArray<FBSSevereCrescentView> Views;
	Kit->GetCrescents(Views);
	for (const FBSSevereCrescentView& View : Views)
	{
		TestTrue(TEXT("Croissants autour d'elle"), FVector::Dist(View.Location, At) < 350.0);
	}
	Packet.Damage = 10.f;
	TestEqual(TEXT("Protégée juste après"), Hero->ReceiveEnemyHit(Packet), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSSevereWorldHurtHookTest, "BestSlayer.Severe.World.HurtHooksReachTheKit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSSevereWorldHurtHookTest::RunTest(const FString& Parameters)
{
	/** Bouclier de 30 ; en option, riposte demandée au milieu du coup. */
	struct FSevereWorldWard : public IBSHeroHurtHook
	{
		UBSSevereKitComponent* Kit = nullptr;
		bool bCallBack = false;
		float NestedResult = -1.f;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override { return FMath::Max(Hurt.Damage - 30.f, 0.f); }
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			if (bCallBack)
			{
				bCallBack = false;
				FBSEnemyHitPacket Riposte;
				Riposte.Damage = 9999.f;
				NestedResult = Kit->ReceiveEnemyHit(Riposte);
			}
		}
	};
	BSSevereWorldTest::FScopedWorld Scoped;
	UBSSevereKitComponent* Kit = BSSevereWorldTest::SpawnKit(*Scoped.World, FVector(0.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("Kit créé"), Kit) || !TestTrue(TEXT("Données lues"), Kit->IsConfigured()))
	{
		return false;
	}
	FSevereWorldWard Ward;
	Ward.Kit = Kit;
	Ward.bCallBack = true;
	TestFalse(TEXT("Modificateur nul refusé"), Kit->AddHurtHook(nullptr));
	TestTrue(TEXT("Modificateur accepté"), Kit->AddHurtHook(&Ward));
	const float Full = Kit->GetHealth();
	FBSEnemyHitPacket Packet;
	Packet.Damage = 10.f;
	Packet.bSoft = true; // sans invulnérabilité courte : la riposte en attente doit porter
	TestTrue(TEXT("Tout absorbé : l'ennemi voit quand même un coup qui touche"), Kit->ReceiveEnemyHit(Packet) > 0.f);
	TestEqual(TEXT("PV intacts"), Kit->GetHealth(), Full);
	TestEqual(TEXT("Riposte mise en attente"), Ward.NestedResult, 0.f);
	TestFalse(TEXT("Toujours vivante"), Kit->IsDead());
	Kit->StepSimulation();
	TestTrue(TEXT("Riposte résolue au tick suivant"), Kit->IsDead());
	Kit->RemoveHurtHook(&Ward);
	return true;
}

#endif
