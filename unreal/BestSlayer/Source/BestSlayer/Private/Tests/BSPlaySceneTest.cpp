// Tests de la scène jouable : présentation (presentation.json), corps de collision du jeu Godot, branchement des
// classes jouables (modèle, décalques, orbe visible, commandes, HUD).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Play; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Game/BSGameMode.h"
#include "Game/BSPlayActors.h"
#include "Game/BSPlayableHero.h"
#include "Game/BSPlayerController.h"
#include "Data/BSGameDataSubsystem.h"
#include "Presentation/BSCombatFxSim.h"
#include "Presentation/BSDangerZoneDecals.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"
#include "UI/BSCombatHud.h"

namespace
{
	constexpr EAutomationTestFlags PlayFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPlayPresentationDataTest, "BestSlayer.Play.PresentationDataLoads", PlayFlags)
bool FBSPlayPresentationDataTest::RunTest(const FString& Parameters)
{
	FBSPresentationData Data;
	TArray<FString> Errors;
	TestTrue(TEXT("presentation.json se lit"), FBSPresentationData::Load(FBSPresentationData::DefaultPath(), Data, Errors));
	for (const FString& E : Errors)
	{
		AddError(E);
	}
	for (const TCHAR* Id : {TEXT("fantassin"), TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"), TEXT("contremaitre")})
	{
		const FBSModelEntry* M = Data.FindModel(Id);
		TestNotNull(FString::Printf(TEXT("Modèle %s décrit"), Id), M);
		if (M)
		{
			TestTrue(FString::Printf(TEXT("%s : corps plausible"), Id), M->RadiusM > 0.1f && M->HeightM >= M->RadiusM * 2.f);
			TestTrue(FString::Printf(TEXT("%s : chemin du maillage"), Id), M->MeshObjectPath().StartsWith(TEXT("/Game/BestSlayer/Models/")));
		}
	}
	TestEqual(TEXT("Lacet d'import des GLB (regardent +Y)"), Data.MeshYawDeg, -90.f);
	TestEqual(TEXT("3 coups du combo"), Data.Hero.Combo.Num(), 3);
	TestTrue(TEXT("Matériau des zones"), !Data.ZoneMaterial.IsEmpty());
	// Première attaque sans matériau par défaut (R05) : ce que le combat pose est préparé au lancement
	TestTrue(TEXT("Zones préparées au lancement"), Data.Warmup.SeenS > 0.f && Data.Warmup.Decals.Contains(Data.ZoneMaterial));
	TestTrue(TEXT("Étincelles préparées au lancement"), Data.Warmup.Surfaces.Contains(Data.FxMaterial));
	TestTrue(TEXT("Télégraphe préparé au lancement"), Data.Warmup.Overlays.Contains(Data.TelegraphOverlay));
	for (const FName Id : Data.Warmup.SkinnedModels)
	{
		TestNotNull(FString::Printf(TEXT("Modèle %s de la préparation"), *Id.ToString()), Data.FindModel(Id));
	}
	TestTrue(TEXT("Tangage borné"), Data.PitchMinDeg < 0.f && Data.PitchMaxDeg > 0.f);
	TestEqual(TEXT("Souris : vitesse de base à 100 % (S-33)"), Data.MouseRadPerPx, 0.005f);
	TestEqual(TEXT("Souris : repli du code égal au fichier"), FBSPresentationData().MouseRadPerPx, Data.MouseRadPerPx);
	TestTrue(TEXT("Cadrage de boss : recul, relevé et vitesses bornées"), Data.BossFraming.ExtraArmM > 1.4f && Data.BossFraming.MaxTiltDeg > 24.f
		&& Data.BossPace.MaxTiltDegS > 0.f && Data.BossPace.MaxTiltDegS <= 45.f);
	for (const TCHAR* Boss : {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")})
	{
		const TArray<FName>* Followed = Data.BossBones.Find(FName(Boss));
		TestTrue(FString::Printf(TEXT("Mains et armes suivies : %s"), Boss), Followed && Followed->Num() >= 4);
	}
	TestTrue(TEXT("Contre-lumière des personnages réglée"), Data.CharacterFillLux > 0.f && Data.CharacterFillPitchDeg < 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPlayCombatFxDataTest, "BestSlayer.Play.CombatFxDataLoads", PlayFlags)
bool FBSPlayCombatFxDataTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Matériau des effets de coup"), !FBSPresentationData::Get().FxMaterial.IsEmpty());
	FBSCombatFxConfig Fx;
	TestTrue(TEXT("feedback.json et heroes/fantassin.json se lisent"), FBSCombatFxConfig::Load(UBSGameDataSubsystem::ResolveDataDirectory(), Fx));
	TestTrue(TEXT("Le finisher jette plus d'étincelles que le coup léger"), Fx.Finisher.Sparks > Fx.Light.Sparks);
	TestTrue(TEXT("Entaille réservée aux coups lourds"), Fx.Light.Cut <= 0.f && Fx.Area.Cut <= 0.f && Fx.Finisher.Cut > 0.f);
	TestTrue(TEXT("Lumière brève des coups"), Fx.LightsMax > 0 && Fx.Heavy.LightEnergy > Fx.Light.LightEnergy);
	TestTrue(TEXT("Chiffres plafonnés"), Fx.Numbers.MaxOnScreen > 0 && Fx.Numbers.CritFontPx > Fx.Numbers.FontPx);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPlayBodiesTest, "BestSlayer.Play.ActorsUseGodotBodies", PlayFlags)
bool FBSPlayBodiesTest::RunTest(const FString& Parameters)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	auto Check = [&](const ACharacter* Cdo, FName Id)
	{
		const FBSModelEntry* M = P.FindModel(Id);
		if (!TestNotNull(*FString::Printf(TEXT("%s décrit"), *Id.ToString()), M) || !Cdo)
		{
			return;
		}
		const UCapsuleComponent* Capsule = Cdo->GetCapsuleComponent();
		TestEqual(*FString::Printf(TEXT("%s : rayon (cm)"), *Id.ToString()), Capsule->GetUnscaledCapsuleRadius(), M->RadiusM * 100.f, 0.5f);
		TestEqual(*FString::Printf(TEXT("%s : demi-hauteur (cm)"), *Id.ToString()), Capsule->GetUnscaledCapsuleHalfHeight(),
			FMath::Max(M->HeightM * 50.f, M->RadiusM * 100.f), 0.5f);
		const UBSModelPresenter* Model = Cdo->FindComponentByClass<UBSModelPresenter>();
		if (TestNotNull(*FString::Printf(TEXT("%s : présentateur"), *Id.ToString()), Model))
		{
			TestEqual(*FString::Printf(TEXT("%s : modèle"), *Id.ToString()), Model->ModelId, Id);
		}
	};
	Check(GetDefault<ABSPlayableHero>(), TEXT("fantassin"));
	Check(GetDefault<ABSPlayFaucheur>(), TEXT("faucheur"));
	Check(GetDefault<ABSPlayTireur>(), TEXT("tireur"));
	Check(GetDefault<ABSPlayTank>(), TEXT("tank"));
	Check(GetDefault<ABSPlayPetard>(), TEXT("petard"));
	Check(GetDefault<ABSPlayContremaitre>(), TEXT("contremaitre"));
	TestNotNull(TEXT("Le boss dessine ses zones au sol"), GetDefault<ABSPlayContremaitre>()->FindComponentByClass<UBSDangerZoneDecals>());
	TestTrue(TEXT("Le Tireur tire l'orbe visible"), GetDefault<ABSPlayTireur>()->ProjectileClass == ABSPlayOrb::StaticClass());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPlayGameModeTest, "BestSlayer.Play.GameModeWiring", PlayFlags)
bool FBSPlayGameModeTest::RunTest(const FString& Parameters)
{
	const ABSGameMode* Mode = GetDefault<ABSGameMode>();
	TestTrue(TEXT("Pion : Fantassin jouable"), Mode->DefaultPawnClass == ABSPlayableHero::StaticClass());
	TestTrue(TEXT("Commandes"), Mode->PlayerControllerClass == ABSPlayerController::StaticClass());
	TestTrue(TEXT("HUD de combat"), Mode->HUDClass == ABSCombatHud::StaticClass());
	return true;
}

#endif
