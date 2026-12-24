// Attractions des ultimes dans un vrai monde Unreal (Unreal seulement, pas en cloud : check-engine.sh n'en vérifie que la
// syntaxe) : la Citadelle inversée de Brèche et le Ressac du Fantassin tirent les monstres, jamais le Fanal ni un héros
// adverse (`enemy_base.gd` est le seul à porter `pull_toward`).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.PvP.World; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSHeroCombatComponent.h"
#include "Enemies/BSEnemyTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "Match/BSMatchHeroRig.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSPvpFanalActor.h"
#include "PvP/BSPvpHeroes.h"
#include "PvP/BSPvpMatchState.h"

namespace BSPvpWorldTest
{
	/** Partie jetable : une instance de jeu autonome, donc les JSON chargés, et son monde démarré. */
	struct FScopedDuel
	{
		UGameInstance* Game = nullptr;
		UWorld* World = nullptr;

		FScopedDuel()
		{
			Game = NewObject<UGameInstance>(GEngine);
			Game->AddToRoot();
			Game->InitializeStandalone(TEXT("BSPvpWorldTest"));
			World = Game->GetWorld();
			if (World)
			{
				World->InitializeActorsForPlay(FURL());
				World->BeginPlay();
				World->SetBegunPlay(true); // sans mode de jeu, les acteurs créés ensuite ne recevraient pas BeginPlay
			}
		}
		~FScopedDuel()
		{
			Game->Shutdown();
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
			Game->RemoveFromRoot();
		}

		template <typename T> T* Add(const FVector& At)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<T>(At, FRotator::ZeroRotator, Params);
		}
	};

	/** Attire tout ce que Kit trouve autour de l'origine, puis compare les places avant et après. */
	template <typename THero, typename TKit>
	void CheckPull(FAutomationTestBase& Test, TObjectPtr<TKit> THero::* Kit)
	{
		FScopedDuel Duel;
		if (!Duel.World)
		{
			Test.AddError(TEXT("Monde de test absent"));
			return;
		}
		THero* Hero = Duel.Add<THero>(FVector(0.0, 0.0, 100.0));
		ABSPvpFantassin* Rival = Duel.Add<ABSPvpFantassin>(FVector(0.0, -400.0, 100.0));
		ABSFaucheur* Reaper = Duel.Add<ABSFaucheur>(FVector(400.0, 0.0, 100.0));
		ABSPvpFanal* Tower = Duel.Add<ABSPvpFanal>(FVector::ZeroVector);
		if (!Hero || !Rival || !Reaper || !Tower)
		{
			Test.AddError(TEXT("Acteurs de test absents"));
			return;
		}
		Hero->Badge->Team = EBSPvpTeam::Rouge;
		Rival->Badge->Team = EBSPvpTeam::Bleu;
		Rival->Badge->bDuelOpen = true;
		FBSDebordementLayout Plan;
		FBSPvpCollider Drum;
		Drum.Center = FVector(0.0, 2.0, -5.0); // repère de Godot (m)
		Drum.Size = FVector(3.0, 4.0, 3.0);
		Drum.Radius = 1.5f;
		Drum.Fanal = BSPvpTeams::Index(EBSPvpTeam::Bleu);
		Plan.Colliders.Add(Drum);
		Tower->Raise(EBSPvpTeam::Bleu, Plan, FBSFanalLookConfig());
		Tower->SetOpen(true);
		// L'apparition du Faucheur le protège : on la laisse passer, puis chacun reprend sa place
		for (int32 I = 0; I < 600 && !Reaper->CanReceiveHeroHit(); ++I)
		{
			Duel.World->Tick(LEVELTICK_All, 1.f / 60.f);
			++GFrameCounter;
		}
		Hero->SetActorLocation(FVector(0.0, 0.0, 100.0), false, nullptr, ETeleportType::TeleportPhysics);
		Rival->SetActorLocation(FVector(0.0, -400.0, 100.0), false, nullptr, ETeleportType::TeleportPhysics);
		Reaper->SetActorLocation(FVector(400.0, 0.0, 100.0), false, nullptr, ETeleportType::TeleportPhysics);
		const FVector RivalAt = Rival->GetActorLocation();
		const FVector TowerAt = Tower->GetActorLocation();
		const FVector ReaperAt = Reaper->GetActorLocation();

		TKit& Body = *(Hero->*Kit);
		TArray<uint64> Near;
		Body.QueryDisc(FVector::ZeroVector, 9.f, Near);
		const auto Found = [&Near](const AActor* A) { return Near.Contains(static_cast<uint64>(A->GetUniqueID())); };
		Test.TestTrue(TEXT("Fanal, héros et monstre sont tous à portée"), Found(Rival) && Found(Tower) && Found(Reaper));
		for (const uint64 Id : Near) { Body.PullToward(Id, FVector::ZeroVector, 16.f); }
		for (int32 I = 0; I < 30; ++I) { Body.StepSimulation(); }

		Test.TestTrue(TEXT("Le Fanal ne bouge pas"), Tower->GetActorLocation().Equals(TowerAt, 0.1));
		Test.TestTrue(TEXT("Le héros adverse ne bouge pas"), Rival->GetActorLocation().Equals(RivalAt, 0.1));
		Test.TestTrue(TEXT("Le Faucheur est attiré"), Reaper->GetActorLocation().Size2D() < ReaperAt.Size2D() - 50.0);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPvpWorldCitadelPullTest, "BestSlayer.PvP.World.CitadelleTireSeulementLesMonstres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBSPvpWorldCitadelPullTest::RunTest(const FString& Parameters)
{
	BSPvpWorldTest::CheckPull<ABSPvpBreche, UBSBrecheComponent>(*this, &ABSPvpBreche::Breche);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPvpWorldUndertowPullTest, "BestSlayer.PvP.World.RessacTireSeulementLesMonstres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBSPvpWorldUndertowPullTest::RunTest(const FString& Parameters)
{
	BSPvpWorldTest::CheckPull<ABSPvpFantassin, UBSHeroCombatComponent>(*this, &ABSPvpFantassin::Combat);
	return true;
}

namespace BSPvpWorldTest
{
	/** Ouvre au test l'explosion, réservée aux ennemis ; jamais créée. */
	struct FBlastKey : public ABSEnemyBase
	{
		using ABSEnemyBase::Blast;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPvpWorldBlastTest, "BestSlayer.PvP.World.ExplosionEpargneEnvoyeur",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBSPvpWorldBlastTest::RunTest(const FString& Parameters)
{
	BSPvpWorldTest::FScopedDuel Duel;
	if (!Duel.World)
	{
		AddError(TEXT("Monde de test absent"));
		return false;
	}
	// Un Pétard entre un héros rouge et un héros bleu, à égale distance
	ABSPvpFantassin* Red = Duel.Add<ABSPvpFantassin>(FVector(0.0, 150.0, 100.0));
	ABSPvpFantassin* Blue = Duel.Add<ABSPvpFantassin>(FVector(0.0, -150.0, 100.0));
	ABSPetard* Bomb = Duel.Add<ABSPetard>(FVector(0.0, 0.0, 100.0));
	if (!Red || !Blue || !Bomb)
	{
		AddError(TEXT("Acteurs de test absents"));
		return false;
	}
	Red->Badge->Team = EBSPvpTeam::Rouge;
	Blue->Badge->Team = EBSPvpTeam::Bleu;
	const auto Burst = [&]()
	{
		Red->Combat->ResetCombat();
		Blue->Combat->ResetCombat();
		(Bomb->*(&BSPvpWorldTest::FBlastKey::Blast))(Bomb->GetActorLocation(), 400.f, 10.f, false, 0.f, nullptr);
	};
	BSPvpHeroes::SpareSender(*Bomb, EBSPvpTeam::Rouge);
	Burst();
	TestEqual(TEXT("Envoyé par Rouge : Rouge garde ses PV"), Red->Combat->GetHealth(), Red->Combat->GetMaxHealth());
	TestTrue(TEXT("Bleu est blessé"), Blue->Combat->GetHealth() < Blue->Combat->GetMaxHealth());
	Bomb->SparesFromBlast = nullptr;
	Burst();
	TestTrue(TEXT("Monstre de vague : les deux sont blessés"),
		Red->Combat->GetHealth() < Red->Combat->GetMaxHealth() && Blue->Combat->GetHealth() < Blue->Combat->GetMaxHealth());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPvpWorldShieldTest, "BestSlayer.PvP.World.BouclierPriveDeJauge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBSPvpWorldShieldTest::RunTest(const FString& Parameters)
{
	/** Bouclier d'objet qui absorbe tout tant qu'il est levé. */
	struct FWall : public IBSHeroHurtHook
	{
		bool bUp = true;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override { return bUp ? 0.f : Hurt.Damage; }
	};
	FWall Wall; // avant le monde : il doit lui survivre
	BSPvpWorldTest::FScopedDuel Duel;
	if (!Duel.World)
	{
		AddError(TEXT("Monde de test absent"));
		return false;
	}
	ABSPvpFantassin* Red = Duel.Add<ABSPvpFantassin>(FVector(0.0, 150.0, 100.0));
	ABSPvpFantassin* Blue = Duel.Add<ABSPvpFantassin>(FVector(0.0, -150.0, 100.0));
	UBSMatchHeroRig* Mine = UBSMatchHeroRig::Of(Red);
	UBSMatchHeroRig* Theirs = UBSMatchHeroRig::Of(Blue);
	if (!Mine || !Theirs || !Mine->IsReady() || !Theirs->IsReady() || !Mine->MutableGauge() || !Theirs->MutableGauge())
	{
		AddError(TEXT("Héros de test absents ou pas prêts"));
		return false;
	}
	Red->Badge->Team = EBSPvpTeam::Rouge;
	Blue->Badge->Team = EBSPvpTeam::Bleu;
	Red->Badge->bDuelOpen = true;
	Red->Badge->OnDuel.BindLambda([](int32, const FBSPvpDuelHit&)
	{
		FBSPvpDuelOutcome Out;
		Out.Damage = 10.f;
		Out.Shown = 10;
		return Out;
	});
	Red->Combat->MutableCombat().AddHurtHook(&Wall, 0);
	FBSHitPacket Blow;
	Blow.BaseDamage = 10.f;
	Blow.Source = Blue;
	const auto Strike = [&]()
	{
		Mine->MutableGauge()->SetCharge(0.f);
		Theirs->MutableGauge()->SetCharge(0.f);
		Red->Badge->Take(Blow);
	};
	const float Full = Mine->GetHealth();
	Strike();
	TestEqual(TEXT("Coup absorbé : PV intacts"), Mine->GetHealth(), Full);
	TestEqual(TEXT("Coup absorbé : jauge de la victime inchangée"), Mine->MutableGauge()->Charge, 0.f);
	TestTrue(TEXT("L'attaquant est payé quand même"), Theirs->MutableGauge()->Charge > 0.f);
	Wall.bUp = false;
	Strike();
	TestTrue(TEXT("Sans bouclier : blessé, et sa jauge monte"), Mine->GetHealth() < Full && Mine->MutableGauge()->Charge > 0.f);
	Red->Combat->MutableCombat().RemoveHurtHook(&Wall);
	return true;
}

#endif
