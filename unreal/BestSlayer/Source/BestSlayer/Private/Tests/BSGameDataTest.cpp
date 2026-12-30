// Tests de la couche de données : chaque valeur lue doit être celle des JSON du jeu Godot.
// Lancer : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.; Quit" -unattended -nullrhi -stdout

#include "Data/BSAssetPaths.h"
#include "Data/BSDataTuning.h"
#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSDataTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** Valeur brute d'un tableau JSON, pour comparer sans passer par le lecteur testé. */
	float RawArrayNumber(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, int32 Index)
	{
		return static_cast<float>(Obj->GetArrayField(Key)[Index]->AsNumber());
	}
}

/** Data/reglages doit se poser sur assets/data : un chemin mal reconnu rend sans bruit les valeurs de Godot. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSDataTuningAppliesTest, "BestSlayer.Data.ReglagesPoses", BSDataTest::Flags)
bool FBSDataTuningAppliesTest::RunTest(const FString& Parameters)
{
	const BSDataTuning::FScopedOn On;
	const FString Dir = UBSGameDataSubsystem::ResolveDataDirectory();
	TestFalse(TEXT("dossier des données absolu"), FPaths::IsRelative(Dir) || Dir.Contains(TEXT("..")));
	TArray<FString> Files;
	IFileManager::Get().FindFilesRecursive(Files, *BSDataTuning::Directory(), TEXT("*.json"), true, false);
	TestTrue(TEXT("des fichiers de réglages"), Files.Num() > 10);
	for (const FString& File : Files)
	{
		FString Relative = File;
		FPaths::MakePathRelativeTo(Relative, *(BSDataTuning::Directory() + TEXT("/")));
		const bool bUi = Relative.StartsWith(TEXT("ui/"));
		const FString Base = bUi ? BSGamePaths::Asset(Relative) : Dir / Relative;
		TestTrue(Relative + TEXT(" : reconnu"), FPaths::IsSamePath(BSDataTuning::FileFor(Base), File));
	}
	FBSGameData Data;
	TArray<FString> Errors;
	TestTrue(TEXT("les données réglées se lisent"), FBSGameDataLoader::LoadAll(Dir, Data, Errors));
	for (const FString& Error : Errors) { AddError(Error); }
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSDataLoadsSliceTest, "BestSlayer.Data.LoadsWholeSlice", BSDataTest::Flags)
bool FBSDataLoadsSliceTest::RunTest(const FString& Parameters)
{
	FBSGameData Data;
	TArray<FString> Errors;
	const bool bOk = FBSGameDataLoader::LoadAll(UBSGameDataSubsystem::ResolveDataDirectory(), Data, Errors);
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	TestTrue(TEXT("Tous les JSON de la partie courte se lisent"), bOk);
	TestEqual(TEXT("1 héros"), Data.Heroes.Num(), FBSGameDataLoader::SliceHeroes().Num());
	TestEqual(TEXT("3 ennemis"), Data.Enemies.Num(), FBSGameDataLoader::SliceEnemies().Num());
	TestEqual(TEXT("1 boss"), Data.Bosses.Num(), FBSGameDataLoader::SliceBosses().Num());
	TestTrue(TEXT("Caméra du combat de boss (feedback.json > boss_fight_camera)"), Data.Camera.bBossFight && Data.Camera.BossFightExtraDistance > 0.f && Data.Camera.BossFightK > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSDataFantassinMatchesJsonTest, "BestSlayer.Data.FantassinMatchesJson", BSDataTest::Flags)
bool FBSDataFantassinMatchesJsonTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const FString Path = UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("heroes/fantassin.json");
	const TSharedPtr<FJsonObject> Raw = FBSGameDataLoader::ReadJsonFile(Path, Errors);
	if (!TestTrue(TEXT("fantassin.json se lit"), Raw.IsValid()))
	{
		return false;
	}

	FBSHeroData Hero;
	TestTrue(TEXT("Lecture complète"), FBSGameDataLoader::ParseHero(Raw, Hero, Errors));

	const TSharedPtr<FJsonObject> Stats = Raw->GetObjectField(TEXT("stats"));
	TestEqual(TEXT("Vie max"), Hero.MaxHealth, static_cast<float>(Stats->GetNumberField(TEXT("max_health"))));
	TestEqual(TEXT("Vitesse"), Hero.MoveSpeed, static_cast<float>(Stats->GetNumberField(TEXT("move_speed"))));
	TestEqual(TEXT("Recharge du dash"), Hero.DashCooldown, static_cast<float>(Stats->GetNumberField(TEXT("dash_cooldown"))));

	const TSharedPtr<FJsonObject> Attack = Raw->GetObjectField(TEXT("attack"));
	const int32 Hits = Attack->GetArrayField(TEXT("combo_damage")).Num();
	TestEqual(TEXT("Nombre de coups du combo"), Hero.Attack.ComboDamage.Num(), Hits);
	for (int32 i = 0; i < Hits && i < Hero.Attack.ComboDamage.Num(); ++i)
	{
		TestEqual(FString::Printf(TEXT("Dégâts du coup %d"), i + 1), Hero.Attack.ComboDamage[i], BSDataTest::RawArrayNumber(Attack, TEXT("combo_damage"), i));
	}
	TestEqual(TEXT("Fenêtre de combo"), Hero.Attack.ComboWindowTicks, static_cast<int32>(Attack->GetNumberField(TEXT("combo_window_ticks"))));

	const TSharedPtr<FJsonObject> Skill = Raw->GetObjectField(TEXT("skill"));
	TestEqual(TEXT("Recharge de la compétence"), Hero.Skill.Cooldown, static_cast<float>(Skill->GetNumberField(TEXT("cooldown"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSDataEnemiesMatchJsonTest, "BestSlayer.Data.EnemiesMatchJson", BSDataTest::Flags)
bool FBSDataEnemiesMatchJsonTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const TSharedPtr<FJsonObject> Raw = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("enemies.json"), Errors);
	if (!TestTrue(TEXT("enemies.json se lit"), Raw.IsValid()))
	{
		return false;
	}
	const TSharedPtr<FJsonObject> Types = Raw->GetObjectField(TEXT("types"));
	for (const FName& Id : FBSGameDataLoader::SliceEnemies())
	{
		const TSharedPtr<FJsonObject> Type = Types->GetObjectField(Id.ToString());
		FBSEnemyData Enemy;
		TestTrue(FString::Printf(TEXT("%s : lecture"), *Id.ToString()), FBSGameDataLoader::ParseEnemy(Id, Type, Enemy, Errors));
		TestEqual(FString::Printf(TEXT("%s : vie"), *Id.ToString()), Enemy.Health, static_cast<float>(Type->GetNumberField(TEXT("health"))));
		TestEqual(FString::Printf(TEXT("%s : dégâts"), *Id.ToString()), Enemy.Damage, static_cast<float>(Type->GetNumberField(TEXT("damage"))));
		TestEqual(FString::Printf(TEXT("%s : vitesse"), *Id.ToString()), Enemy.Speed, static_cast<float>(Type->GetNumberField(TEXT("speed"))));
	}
	// Réglages communs de l'IA.
	FBSEnemyAIData AI;
	TestTrue(TEXT("enemies.json > ai : lecture"), FBSGameDataLoader::ParseEnemyAI(Raw, AI, Errors));
	TestEqual(TEXT("Plancher du télégraphe"), AI.MinTelegraph, static_cast<float>(Raw->GetNumberField(TEXT("min_telegraph"))));
	TestEqual(TEXT("Seuil d'interruption"), AI.InterruptThreshold, static_cast<float>(Raw->GetObjectField(TEXT("ai"))->GetNumberField(TEXT("interrupt_threshold"))));

	// Champs propres à un type, gardés sous leur nom JSON.
	FBSEnemyData Petard;
	FBSGameDataLoader::ParseEnemy(TEXT("petard"), Types->GetObjectField(TEXT("petard")), Petard, Errors);
	TestEqual(TEXT("Mèche du Pétard"), Petard.GetNumber(TEXT("fuse"), -1.f), static_cast<float>(Types->GetObjectField(TEXT("petard"))->GetNumberField(TEXT("fuse"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSDataMissingKeyIsReportedTest, "BestSlayer.Data.MissingKeyIsReported", BSDataTest::Flags)
bool FBSDataMissingKeyIsReportedTest::RunTest(const FString& Parameters)
{
	// Un ennemi sans « health » doit être refusé, avec une erreur qui nomme la clé.
	const TSharedPtr<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetNumberField(TEXT("speed"), 4.0);
	Json->SetNumberField(TEXT("damage"), 15.0);
	FBSEnemyData Enemy;
	TArray<FString> Errors;
	TestFalse(TEXT("Ennemi incomplet refusé"), FBSGameDataLoader::ParseEnemy(TEXT("essai"), Json, Enemy, Errors));
	TestEqual(TEXT("Une erreur"), Errors.Num(), 1);
	TestTrue(TEXT("L'erreur nomme la clé"), Errors.Num() == 1 && Errors[0].Contains(TEXT("health")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSAssetPathsTest, "BestSlayer.Data.AssetPaths", BSDataTest::Flags)
bool FBSAssetPathsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Modèle de boss"),
		BSAssetPaths::GodotToUnreal(TEXT("res://assets/models/bosses/bos_contremaitre_robot.glb")),
		FString(TEXT("/Game/BestSlayer/Models/bosses/bos_contremaitre_robot.bos_contremaitre_robot")));
	TestEqual(TEXT("Accessoire de boss"),
		BSAssetPaths::PropMesh(TEXT("res://assets/models/bosses/props/bos_prop_cube.glb")),
		FString(TEXT("/Game/BestSlayer/Models/bosses/props/bos_prop_cube/SM_bos_prop_cube.SM_bos_prop_cube")));
	TestEqual(TEXT("Accessoire vide"), BSAssetPaths::PropMesh(TEXT("")), FString());
	TestEqual(TEXT("Hors de res://assets/"), BSAssetPaths::GodotToUnreal(TEXT("res://src/x.gd")), FString());
	TestEqual(TEXT("Chemin vide"), BSAssetPaths::GodotToUnreal(TEXT("")), FString());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
