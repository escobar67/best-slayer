// Brèche dans un vrai monde Unreal (Unreal seulement, pas en cloud) : les remparts traversent les corps, s'arrêtent au
// décor, et le bélier passe la meute mais bute sur un mur. C'est ce que le monde factice du cloud ne peut pas prouver.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Bosses/BSRecycleurProps.h"
#include "Combat/BSEnemyHit.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Breche/BSBrecheCharacter.h"
#include "Hero/Breche/BSBrecheComponent.h"

namespace BSBrecheWorldTest
{
	/** Monde de jeu jetable, détruit à la fin du test (même principe que BSHeroCombatWorldTest). */
	struct FBrecheScopedWorld
	{
		UWorld* World = nullptr;
		ABSBrecheCharacter* Hero = nullptr;

		FBrecheScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSBrecheWorldTest"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->SetBegunPlay(true);
			Hero = World->SpawnActor<ABSBrecheCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, BrecheSpawnParams());
			if (Hero)
			{
				// Personne ne possède le héros dans ce monde : sans ce réglage, le mouvement ne tournerait pas
				Hero->GetCharacterMovement()->bRunPhysicsWithNoController = true;
				Hero->GetCharacterMovement()->SetDefaultMovementMode();
			}
		}

		~FBrecheScopedWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		static FActorSpawnParameters BrecheSpawnParams()
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return Params;
		}

		bool IsReady() const { return Hero && Hero->Breche && Hero->Breche->IsConfigured(); }

		ACharacter* AddEnemy(double X)
		{
			ACharacter* Enemy = World->SpawnActor<ACharacter>(FVector(X, 0, 100), FRotator::ZeroRotator, BrecheSpawnParams());
			if (Enemy)
			{
				Enemy->Tags.Add(TEXT("Enemy"));
			}
			return Enemy;
		}

		/** Mur du décor en travers de l'axe +X. */
		void AddWall(double X) { AddBlock(FVector(X, 0, 100), FVector(20, 1000, 400)); }

		/** Bloc de décor fixe (type WorldStatic), centre et demi-tailles en cm. */
		void AddBlock(const FVector& Center, const FVector& Extent)
		{
			AActor* Wall = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, BrecheSpawnParams());
			UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
			Box->SetBoxExtent(Extent);
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Wall->SetRootComponent(Box);
			Box->SetRelativeLocation(Center);
			Box->RegisterComponent();
		}

		/** Écoute touches et événements, puis avance de N ticks. */
		void BrecheListen()
		{
			Hero->Breche->OnHitLanded.AddLambda([this](const FBSBrecheHitInfo& Info) { Touched.Add(Info.Target.Get()); });
			Hero->Breche->OnBrecheEvent.AddLambda([this](const FBSBrecheEventInfo& Info) { Kinds.Add(Info.Kind); });
		}
		void Run(int32 Ticks)
		{
			for (int32 I = 0; I < Ticks; ++I)
			{
				Hero->Breche->StepSimulation();
			}
		}
		int32 HitsOn(const AActor* Target) const
		{
			int32 N = 0;
			for (const AActor* A : Touched) { N += A == Target ? 1 : 0; }
			return N;
		}

		/** Vraies images du moteur (mouvement de personnage compris). */
		void Frames(int32 Count, float DeltaSeconds)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}
		/** Bélier vers +X : ticks de simulation jusqu'à sa fin. */
		int32 BrecheRamTicks()
		{
			Hero->Breche->SetMoveInput(FVector(1, 0, 0));
			Hero->Breche->PressDash();
			for (int32 I = 1; I <= 30; ++I)
			{
				Run(1);
				if (Kinds.Contains(EBSBrecheEventKind::RamEnd))
				{
					return I;
				}
			}
			return -1;
		}

		TArray<const AActor*> Touched;
		TArray<EBSBrecheEventKind> Kinds;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldPierceTest, "BestSlayer.Breche.World.RempartsPierceBodies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldPierceTest::RunTest(const FString& Parameters)
{
	// Arrange : deux ennemis l'un derrière l'autre
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	const ACharacter* Near = W.AddEnemy(300);
	const ACharacter* Far = W.AddEnemy(450);
	W.BrecheListen();

	// Act : garde puis lancer des deux remparts
	W.Hero->Breche->SetAimYaw(0.f);
	W.Hero->Breche->PressSkill();
	W.Run(2);
	W.Hero->Breche->PressSkill();
	W.Run(40);

	// Assert
	TestEqual(TEXT("Premier corps touché une fois"), W.HitsOn(Near), 1);
	TestEqual(TEXT("Le corps de devant ne sert pas de mur"), W.HitsOn(Far), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldWallTest, "BestSlayer.Breche.World.RempartsStopAtDecor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldWallTest::RunTest(const FString& Parameters)
{
	// Arrange : un mur entre le héros et l'ennemi
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	W.AddWall(200);
	const ACharacter* Hidden = W.AddEnemy(400);
	W.BrecheListen();

	// Act
	W.Hero->Breche->SetAimYaw(0.f);
	W.Hero->Breche->PressSkill();
	W.Run(2);
	W.Hero->Breche->PressSkill();
	W.Run(40);

	// Assert
	TestTrue(TEXT("Le lancer est bien parti"), W.Kinds.Contains(EBSBrecheEventKind::SkillThrow));
	TestEqual(TEXT("Personne n'est touché derrière un mur"), W.HitsOn(Hidden), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldPassTest, "BestSlayer.Breche.World.HeroWalksThroughEnemies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldPassTest::RunTest(const FString& Parameters)
{
	// Arrange
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	W.AddEnemy(150);
	W.AddWall(600);

	// Act : déplacement balayé, comme celui du mouvement de personnage
	FHitResult Body;
	W.Hero->AddActorWorldOffset(FVector(300, 0, 0), true, &Body);
	const double AfterBody = W.Hero->GetActorLocation().X;
	FHitResult Decor;
	W.Hero->AddActorWorldOffset(FVector(600, 0, 0), true, &Decor);

	// Assert
	TestFalse(TEXT("Un ennemi ne bloque pas le héros"), Body.bBlockingHit);
	TestTrue(TEXT("Il est passé au travers"), FMath::IsNearlyEqual(AfterBody, 300.0, 1.0));
	TestTrue(TEXT("Le décor l'arrête"), Decor.bBlockingHit && W.Hero->GetActorLocation().X < 600.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldRamTest, "BestSlayer.Breche.World.RamCrossesPackAndStopsAtWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldRamTest::RunTest(const FString& Parameters)
{
	// Arrange : le même bélier dans la meute, puis contre un mur
	int32 FreeTicks = 0;
	{
		BSBrecheWorldTest::FBrecheScopedWorld W;
		if (!W.IsReady())
		{
			AddError(TEXT("Brèche non configurée"));
			return false;
		}
		const ACharacter* First = W.AddEnemy(80);
		const ACharacter* Second = W.AddEnemy(150);
		W.BrecheListen();
		FreeTicks = W.BrecheRamTicks();
		TestEqual(TEXT("Premier ennemi percuté"), W.HitsOn(First), 1);
		TestEqual(TEXT("Second ennemi percuté : la meute n'arrête pas le bélier"), W.HitsOn(Second), 1);
	}
	BSBrecheWorldTest::FBrecheScopedWorld Blocked;
	if (!Blocked.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	Blocked.AddWall(140);
	Blocked.BrecheListen();

	// Act
	const int32 WallTicks = Blocked.BrecheRamTicks();

	// Assert
	TestTrue(TEXT("Le bélier libre se termine"), FreeTicks > 0);
	TestTrue(TEXT("Le mur le coupe plus tôt"), WallTicks > 0 && WallTicks < FreeTicks);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldCoverTest, "BestSlayer.Breche.World.CubeIsCoverAndShoulderInWallStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldCoverTest::RunTest(const FString& Parameters)
{
	// Un cube du Grand Recycleur couvre celui qui est derrière
	{
		BSBrecheWorldTest::FBrecheScopedWorld W;
		if (!W.IsReady())
		{
			AddError(TEXT("Brèche non configurée"));
			return false;
		}
		ABSRecycleurCube* Cube = W.World->SpawnActor<ABSRecycleurCube>(FVector(250, 0, 0), FRotator::ZeroRotator,
			BSBrecheWorldTest::FBrecheScopedWorld::BrecheSpawnParams());
		TestNotNull(TEXT("Cube"), Cube);
		if (!Cube)
		{
			return false;
		}
		Cube->Setup(2.4f, 60.f, nullptr);
		const ACharacter* Hidden = W.AddEnemy(480);
		W.BrecheListen();
		W.Hero->Breche->PressSkill();
		W.Run(2);
		W.Hero->Breche->PressSkill();
		W.Run(40);
		TestEqual(TEXT("Rien derrière le cube"), W.HitsOn(Hidden), 0);
		TestEqual(TEXT("Le cube visé est abîmé une fois"), W.HitsOn(Cube), 1);
	}

	// Épaule droite dans un muret longé : le rempart droit part quand même
	BSBrecheWorldTest::FBrecheScopedWorld Along;
	if (!Along.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	Along.AddBlock(FVector(0, 140, 100), FVector(1000, 90, 400));
	const ACharacter* Front = Along.AddEnemy(250);
	Along.BrecheListen();
	Along.Hero->Breche->SetAimYaw(0.f);
	Along.Hero->Breche->PressAttack();
	Along.Run(40);
	TestEqual(TEXT("Coup 1 collé au mur : l'ennemi devant est touché"), Along.HitsOn(Front), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldFramesTest, "BestSlayer.Breche.World.FrameRateAndPushFacing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldFramesTest::RunTest(const FString& Parameters)
{
	// Un à-coup de 100 ms contient tout le bélier : le corps doit faire la même distance qu'à 60 images par seconde
	double Travel[2] = {0.0, 0.0};
	for (int32 Case = 0; Case < 2; ++Case)
	{
		BSBrecheWorldTest::FBrecheScopedWorld W;
		if (!W.IsReady())
		{
			AddError(TEXT("Brèche non configurée"));
			return false;
		}
		W.AddBlock(FVector(0, 0, -50), FVector(3000, 3000, 50));
		W.Frames(30, 1.f / 60.f);
		const double From = W.Hero->GetActorLocation().X;
		W.Hero->Breche->SetMoveInput(FVector(1, 0, 0));
		W.Hero->Breche->PressDash();
		W.Frames(Case == 0 ? 6 : 1, Case == 0 ? 1.f / 60.f : 0.1f);
		Travel[Case] = W.Hero->GetActorLocation().X - From;
	}
	TestTrue(TEXT("Bélier à 60 images par seconde"), Travel[0] > 120.0);
	TestTrue(TEXT("Même distance dans un à-coup (à un tick près)"), FMath::Abs(Travel[1] - Travel[0]) < 45.0);

	// Poussée en reculant : le corps se tourne vers le viseur, pas vers la marche
	BSBrecheWorldTest::FBrecheScopedWorld Push;
	if (!Push.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	Push.AddBlock(FVector(0, 0, -50), FVector(3000, 3000, 50));
	Push.Frames(30, 1.f / 60.f);
	Push.BrecheListen();
	Push.Hero->Breche->SetAimYaw(0.f);
	Push.Hero->Breche->SetMoveInput(FVector(-1, 0, 0));
	Push.Hero->Breche->SetAttackHeld(true);
	Push.Hero->Breche->PressAttack();
	Push.Frames(90, 1.f / 60.f);
	Push.Hero->Breche->SetAttackHeld(false);
	for (int32 I = 0; I < 5 && !Push.Kinds.Contains(EBSBrecheEventKind::Push); ++I)
	{
		Push.Frames(1, 1.f / 60.f);
	}
	TestTrue(TEXT("Poussée partie"), Push.Kinds.Contains(EBSBrecheEventKind::Push));
	TestTrue(TEXT("Corps vers le viseur"), FMath::Abs(FRotator::NormalizeAxis(Push.Hero->GetActorRotation().Yaw)) < 5.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldHurtHookTest, "BestSlayer.Breche.World.HurtHooksReachTheKit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldHurtHookTest::RunTest(const FString& Parameters)
{
	/** Absorbe tout, et demande une riposte mortelle au milieu du premier coup. */
	struct FBrecheWorldWard : public IBSHeroHurtHook
	{
		UBSBrecheComponent* Component = nullptr;
		bool bCallBack = true;
		float NestedResult = -1.f;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override { return FMath::Max(Hurt.Damage - 30.f, 0.f); }
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			if (bCallBack)
			{
				bCallBack = false;
				FBSEnemyHitPacket Riposte;
				Riposte.Damage = 9999.f;
				NestedResult = Component->ReceiveEnemyHit(Riposte);
			}
		}
	};
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	UBSBrecheComponent* Breche = W.Hero->Breche;
	FBrecheWorldWard Ward;
	Ward.Component = Breche;
	TestFalse(TEXT("Modificateur nul refusé"), Breche->AddHurtHook(nullptr));
	TestTrue(TEXT("Modificateur accepté"), Breche->AddHurtHook(&Ward));
	const float Full = Breche->GetHealth();
	FBSEnemyHitPacket Packet;
	Packet.Damage = 10.f;
	Packet.bSoft = true; // sans invulnérabilité courte : la riposte en attente doit porter
	TestTrue(TEXT("Tout absorbé : l'ennemi voit quand même un coup qui touche"), Breche->ReceiveEnemyHit(Packet) > 0.f);
	TestEqual(TEXT("PV intacts"), Breche->GetHealth(), Full);
	TestEqual(TEXT("Riposte mise en attente"), Ward.NestedResult, 0.f);
	TestFalse(TEXT("Toujours en vie"), Breche->IsDead());
	Breche->StepSimulation();
	TestTrue(TEXT("Riposte résolue au tick suivant"), Breche->IsDead());
	Breche->RemoveHurtHook(&Ward);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldHurtOrderTest, "BestSlayer.Breche.World.HurtOrderAndResetInsideHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldHurtOrderTest::RunTest(const FString& Parameters)
{
	/** Demande une réapparition au milieu du coup. */
	struct FBrecheWorldReset : public IBSHeroHurtHook
	{
		UBSBrecheComponent* Component = nullptr;
		bool bResets = false;
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			if (bResets) { Component->ResetBreche(0.f, 1.f); }
		}
	};

	// Coup mortel en garde : les fermetures sortent avec le coup, avant l'annonce de la mort
	BSBrecheWorldTest::FBrecheScopedWorld W;
	BSBrecheWorldTest::FBrecheScopedWorld Again;
	if (!W.IsReady() || !Again.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	UBSBrecheComponent* Guarded = W.Hero->Breche;
	W.BrecheListen();
	Guarded->PressSkill();
	W.Run(20);
	TestTrue(TEXT("En garde"), Guarded->IsGuarding());
	FBSEnemyHitPacket Lethal;
	Lethal.Damage = 99999.f;
	Guarded->ReceiveEnemyHit(Lethal);
	TestTrue(TEXT("Mort en garde"), Guarded->IsDead());
	TestTrue(TEXT("Garde refermée avec le coup, sans attendre le tick suivant"), W.Kinds.Contains(EBSBrecheEventKind::GuardClose));

	// Réapparition demandée par un modificateur : faite dès que le coup est rendu, PV pleins
	UBSBrecheComponent* Back = Again.Hero->Breche;
	FBrecheWorldReset Hook;
	Hook.Component = Back;
	Hook.bResets = true;
	Back->AddHurtHook(&Hook);
	FBSEnemyHitPacket Light;
	Light.Damage = 40.f;
	TestTrue(TEXT("Le coup touche"), Back->ReceiveEnemyHit(Light) > 0.f);
	TestEqual(TEXT("PV pleins juste après"), Back->GetHealth(), Back->GetMaxHealth());
	Hook.bResets = false;
	TestTrue(TEXT("Le modificateur reste branché, le héros reçoit encore"), Back->ReceiveEnemyHit(Light) > 0.f);
	TestTrue(TEXT("PV entamés"), Back->GetHealth() < Back->GetMaxHealth());
	Back->RemoveHurtHook(&Hook);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldStatTest, "BestSlayer.Breche.World.StatModifiersReachTheBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldStatTest::RunTest(const FString& Parameters)
{
	/** Carte posée au milieu d'un coup reçu. */
	struct FBrecheWorldCard : public IBSHeroHurtHook
	{
		UBSBrecheComponent* Component = nullptr;
		float MaxDuringHit = 0.f;
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			Component->AddStatModifier(TEXT("max_health"), EBSStatLayer::Flat, 20.f, TEXT("niveau"));
			MaxDuringHit = Component->GetMaxHealth();
		}
	};
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	UBSBrecheComponent* Breche = W.Hero->Breche;
	const float Base = Breche->GetMaxHealth();
	TestFalse(TEXT("Stat inconnue refusée"), Breche->AddStatModifier(TEXT("stat_inconnue"), EBSStatLayer::Flat, 1.f, TEXT("carte")));
	TestTrue(TEXT("Stat connue"), Breche->AddStatModifier(TEXT("max_health"), EBSStatLayer::Flat, 30.f, TEXT("carte")));
	TestEqual(TEXT("PV max relevés"), Breche->GetMaxHealth(), Base + 30.f);
	TestEqual(TEXT("Les PV suivent la hausse"), Breche->GetHealth(), Base + 30.f);
	Breche->RemoveStatSource(TEXT("carte"));
	TestEqual(TEXT("PV max rendus"), Breche->GetMaxHealth(), Base);

	FBrecheWorldCard Card;
	Card.Component = Breche;
	Breche->AddHurtHook(&Card);
	FBSEnemyHitPacket Packet;
	Packet.Damage = 40.f;
	Breche->ReceiveEnemyHit(Packet);
	TestEqual(TEXT("Rien ne change au milieu du coup"), Card.MaxDuringHit, Base);
	TestEqual(TEXT("Appliqué dès que le coup est rendu"), Breche->GetMaxHealth(), Base + 20.f);
	Breche->RemoveHurtHook(&Card);
	return true;
}

#endif