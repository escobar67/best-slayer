#include "Data/BSGameDataLoader.h"

#include "BestSlayer.h"
#include "Data/BSAssetPaths.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include <type_traits>

namespace
{
	/** Lit un nombre obligatoire ; ajoute une erreur nommant la clé s'il manque. */
	bool ReadNumber(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float& Out, const FString& Where, TArray<FString>& Errors)
	{
		const TSharedPtr<FJsonValue> Field = Obj.IsValid() ? Obj->TryGetField(Key) : nullptr;
		if (!Field.IsValid() || Field->Type != EJson::Number)
		{
			Errors.Add(FString::Printf(TEXT("%s : nombre « %s » absent"), *Where, Key));
			return false;
		}
		Out = static_cast<float>(Field->AsNumber());
		return true;
	}

	bool ReadInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, int32& Out, const FString& Where, TArray<FString>& Errors)
	{
		float Value = 0.f;
		if (!ReadNumber(Obj, Key, Value, Where, Errors))
		{
			return false;
		}
		Out = FMath::RoundToInt(Value);
		return true;
	}

	/** Nombre facultatif : garde la valeur actuelle s'il manque. */
	void ReadOptionalNumber(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float& Out)
	{
		const TSharedPtr<FJsonValue> Field = Obj.IsValid() ? Obj->TryGetField(Key) : nullptr;
		double Value = 0.0;
		if (Field.IsValid() && Field->Type == EJson::Number && Field->TryGetNumber(Value))
		{
			Out = static_cast<float>(Value);
		}
	}

	void ReadOptionalString(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FString& Out)
	{
		FString Value;
		if (Obj.IsValid() && Obj->TryGetStringField(Key, Value))
		{
			Out = Value;
		}
	}

	template <typename T>
	bool ReadNumberArray(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, TArray<T>& Out, const FString& Where, TArray<FString>& Errors)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, Values))
		{
			Errors.Add(FString::Printf(TEXT("%s : liste « %s » absente"), *Where, Key));
			return false;
		}
		Out.Reset(Values->Num());
		for (const TSharedPtr<FJsonValue>& V : *Values)
		{
			double Number = 0.0;
			if (!V.IsValid() || V->Type != EJson::Number || !V->TryGetNumber(Number))
			{
				Errors.Add(FString::Printf(TEXT("%s : « %s » contient autre chose qu'un nombre"), *Where, Key));
				return false;
			}
			if constexpr (std::is_integral_v<T>)
			{
				Out.Add(static_cast<T>(FMath::RoundToInt(Number)));
			}
			else
			{
				Out.Add(static_cast<T>(Number));
			}
		}
		return true;
	}

	TSharedPtr<FJsonObject> GetJsonObject(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const FString& Where, TArray<FString>& Errors)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetObjectField(Key, Found) || !Found || !Found->IsValid())
		{
			Errors.Add(FString::Printf(TEXT("%s : objet « %s » absent"), *Where, Key));
			return nullptr;
		}
		return *Found;
	}

	/** Copie toutes les valeurs numériques d'un objet (les clés « _doc… » sont des commentaires). */
	void ReadNumberMap(const TSharedPtr<FJsonObject>& Obj, TMap<FName, float>& Out)
	{
		if (!Obj.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
		{
			double Number = 0.0;
			if (!Pair.Key.StartsWith(TEXT("_")) && Pair.Value.IsValid() && Pair.Value->Type == EJson::Number && Pair.Value->TryGetNumber(Number))
			{
				Out.Add(FName(*Pair.Key), static_cast<float>(Number));
			}
		}
	}
}

const TArray<FName>& FBSGameDataLoader::SliceHeroes()
{
	static const TArray<FName> Ids = {TEXT("fantassin")};
	return Ids;
}

const TArray<FName>& FBSGameDataLoader::SliceEnemies()
{
	static const TArray<FName> Ids = {TEXT("faucheur"), TEXT("tank"), TEXT("petard")};
	return Ids;
}

const TArray<FName>& FBSGameDataLoader::SliceBosses()
{
	static const TArray<FName> Ids = {TEXT("contremaitre")};
	return Ids;
}

TSharedPtr<FJsonObject> FBSGameDataLoader::ReadJsonFile(const FString& Path, TArray<FString>& OutErrors)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		OutErrors.Add(FString::Printf(TEXT("Fichier introuvable : %s"), *Path));
		return nullptr;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutErrors.Add(FString::Printf(TEXT("JSON illisible : %s (%s)"), *Path, *Reader->GetErrorMessage()));
		return nullptr;
	}
	return Root;
}

bool FBSGameDataLoader::ParseHero(const TSharedPtr<FJsonObject>& Json, FBSHeroData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	FString Id;
	if (!Json.IsValid() || !Json->TryGetStringField(TEXT("id"), Id))
	{
		OutErrors.Add(TEXT("Héros : « id » absent"));
		return false;
	}
	const FString Where = FString::Printf(TEXT("heroes/%s.json"), *Id);
	Out.Id = FName(*Id);
	ReadOptionalString(Json, TEXT("name"), Out.Name);

	const TSharedPtr<FJsonObject> Stats = GetJsonObject(Json, TEXT("stats"), Where, OutErrors);
	ReadNumber(Stats, TEXT("max_health"), Out.MaxHealth, Where, OutErrors);
	ReadNumber(Stats, TEXT("move_speed"), Out.MoveSpeed, Where, OutErrors);
	ReadNumber(Stats, TEXT("armor"), Out.Armor, Where, OutErrors);
	ReadNumber(Stats, TEXT("dash_cooldown"), Out.DashCooldown, Where, OutErrors);

	const FString AttackWhere = Where + TEXT(" > attack");
	const TSharedPtr<FJsonObject> Attack = GetJsonObject(Json, TEXT("attack"), Where, OutErrors);
	FBSHeroAttackData& A = Out.Attack;
	ReadOptionalString(Attack, TEXT("name"), A.Name);
	ReadNumberArray(Attack, TEXT("combo_damage"), A.ComboDamage, AttackWhere, OutErrors);
	ReadNumberArray(Attack, TEXT("combo_knockback"), A.ComboKnockback, AttackWhere, OutErrors);
	ReadNumberArray(Attack, TEXT("phases"), A.PhaseTicks, AttackWhere, OutErrors);
	ReadNumberArray(Attack, TEXT("finisher_phases"), A.FinisherPhaseTicks, AttackWhere, OutErrors);
	ReadNumber(Attack, TEXT("range"), A.Range, AttackWhere, OutErrors);
	ReadNumber(Attack, TEXT("half_angle_deg"), A.HalfAngleDeg, AttackWhere, OutErrors);
	ReadInt(Attack, TEXT("combo_window_ticks"), A.ComboWindowTicks, AttackWhere, OutErrors);
	ReadOptionalNumber(Attack, TEXT("move_factor"), A.MoveFactor);
	ReadOptionalNumber(Attack, TEXT("step_forward"), A.StepForward);
	ReadOptionalNumber(Attack, TEXT("finisher_step_forward"), A.FinisherStepForward);
	if (A.ComboDamage.Num() != A.ComboKnockback.Num())
	{
		OutErrors.Add(AttackWhere + TEXT(" : combo_damage et combo_knockback n'ont pas la même longueur"));
	}

	const FString DashWhere = Where + TEXT(" > dash_attack");
	const TSharedPtr<FJsonObject> Dash = GetJsonObject(Json, TEXT("dash_attack"), Where, OutErrors);
	FBSDashAttackData& D = Out.DashAttack;
	ReadNumber(Dash, TEXT("damage"), D.Damage, DashWhere, OutErrors);
	ReadNumber(Dash, TEXT("knockback"), D.Knockback, DashWhere, OutErrors);
	ReadInt(Dash, TEXT("strike_ticks"), D.StrikeTicks, DashWhere, OutErrors);
	ReadNumber(Dash, TEXT("strike_speed"), D.StrikeSpeed, DashWhere, OutErrors);
	ReadNumber(Dash, TEXT("hit_radius"), D.HitRadius, DashWhere, OutErrors);
	ReadInt(Dash, TEXT("recover_ticks"), D.RecoverTicks, DashWhere, OutErrors);
	ReadInt(Dash, TEXT("window_ticks"), D.WindowTicks, DashWhere, OutErrors);

	const FString PlungeWhere = Where + TEXT(" > plunge");
	const TSharedPtr<FJsonObject> Plunge = GetJsonObject(Json, TEXT("plunge"), Where, OutErrors);
	FBSPlungeData& P = Out.Plunge;
	ReadOptionalString(Plunge, TEXT("name"), P.Name);
	ReadNumber(Plunge, TEXT("damage"), P.Damage, PlungeWhere, OutErrors);
	ReadNumber(Plunge, TEXT("knockback"), P.Knockback, PlungeWhere, OutErrors);
	ReadNumber(Plunge, TEXT("radius"), P.Radius, PlungeWhere, OutErrors);
	ReadNumber(Plunge, TEXT("fall_speed"), P.FallSpeed, PlungeWhere, OutErrors);
	ReadInt(Plunge, TEXT("windup_ticks"), P.WindupTicks, PlungeWhere, OutErrors);
	ReadInt(Plunge, TEXT("recover_ticks"), P.RecoverTicks, PlungeWhere, OutErrors);

	const FString SkillWhere = Where + TEXT(" > skill");
	const TSharedPtr<FJsonObject> Skill = GetJsonObject(Json, TEXT("skill"), Where, OutErrors);
	FBSSkillData& S = Out.Skill;
	ReadOptionalString(Skill, TEXT("name"), S.Name);
	ReadNumber(Skill, TEXT("cooldown"), S.Cooldown, SkillWhere, OutErrors);
	ReadNumber(Skill, TEXT("damage"), S.Damage, SkillWhere, OutErrors);
	ReadNumber(Skill, TEXT("range"), S.Range, SkillWhere, OutErrors);

	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseEnemy(FName Id, const TSharedPtr<FJsonObject>& Json, FBSEnemyData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = FString::Printf(TEXT("enemies.json > types > %s"), *Id.ToString());
	Out.Id = Id;
	ReadNumber(Json, TEXT("health"), Out.Health, Where, OutErrors);
	ReadNumber(Json, TEXT("speed"), Out.Speed, Where, OutErrors);
	ReadNumber(Json, TEXT("damage"), Out.Damage, Where, OutErrors);
	ReadOptionalNumber(Json, TEXT("armor"), Out.Armor);
	ReadOptionalNumber(Json, TEXT("knockback_resist"), Out.KnockbackResist);
	ReadOptionalNumber(Json, TEXT("windup"), Out.Windup);
	ReadOptionalNumber(Json, TEXT("recover"), Out.Recover);
	FString DamageType;
	ReadOptionalString(Json, TEXT("damage_type"), DamageType);
	Out.DamageType = FName(*DamageType);
	ReadNumberMap(Json, Out.Numbers);
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseEnemyAI(const TSharedPtr<FJsonObject>& EnemiesJson, FBSEnemyAIData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = TEXT("enemies.json");
	ReadNumber(EnemiesJson, TEXT("min_telegraph"), Out.MinTelegraph, Where, OutErrors);
	ReadNumber(EnemiesJson, TEXT("prep_jitter"), Out.PrepJitter, Where, OutErrors);
	const FString AIWhere = TEXT("enemies.json > ai");
	const TSharedPtr<FJsonObject> AI = GetJsonObject(EnemiesJson, TEXT("ai"), Where, OutErrors);
	ReadInt(AI, TEXT("decision_interval"), Out.DecisionInterval, AIWhere, OutErrors);
	ReadNumber(AI, TEXT("interrupt_threshold"), Out.InterruptThreshold, AIWhere, OutErrors);
	ReadNumber(AI, TEXT("spawn_time"), Out.SpawnTime, AIWhere, OutErrors);
	ReadOptionalNumber(AI, TEXT("gravity_multiplier"), Out.GravityMultiplier);
	ReadOptionalNumber(AI, TEXT("separation_distance"), Out.SeparationDistance);
	ReadOptionalNumber(AI, TEXT("separation_gain"), Out.SeparationGain);
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseBoss(FName Id, const TSharedPtr<FJsonObject>& Json, FBSBossData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = FString::Printf(TEXT("bosses.json > %s"), *Id.ToString());
	Out.Id = Id;
	ReadOptionalString(Json, TEXT("name"), Out.Name);
	const TSharedPtr<FJsonObject> Model = GetJsonObject(Json, TEXT("model"), Where, OutErrors);
	if (Model.IsValid() && !Model->TryGetStringField(TEXT("scene"), Out.GodotModelPath))
	{
		OutErrors.Add(Where + TEXT(" > model : « scene » absent"));
	}
	Out.UnrealModelPath = BSAssetPaths::GodotToUnreal(Out.GodotModelPath);
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseCamera(const TSharedPtr<FJsonObject>& Json, FBSCameraData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = TEXT("hero_controller.json > camera");
	const TSharedPtr<FJsonObject> Camera = GetJsonObject(Json, TEXT("camera"), TEXT("hero_controller.json"), OutErrors);
	ReadNumber(Camera, TEXT("distance"), Out.Distance, Where, OutErrors);
	ReadNumber(Camera, TEXT("pivot_height"), Out.PivotHeight, Where, OutErrors);
	ReadNumber(Camera, TEXT("pitch_deg"), Out.PitchDeg, Where, OutErrors);
	ReadOptionalNumber(Camera, TEXT("shoulder_offset"), Out.ShoulderOffset);
	ReadOptionalNumber(Camera, TEXT("probe_radius"), Out.ProbeRadius);
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseFeedback(const TSharedPtr<FJsonObject>& Json, FBSFeedbackData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	ReadNumberMap(GetJsonObject(Json, TEXT("hitstop_ms"), TEXT("feedback.json"), OutErrors), Out.HitstopMs);
	ReadNumberMap(GetJsonObject(Json, TEXT("shake"), TEXT("feedback.json"), OutErrors), Out.Shake);
	const TSharedPtr<FJsonObject> Telegraph = GetJsonObject(Json, TEXT("telegraph"), TEXT("feedback.json"), OutErrors);
	const TSharedPtr<FJsonObject> Colors = GetJsonObject(Telegraph, TEXT("colors"), TEXT("feedback.json > telegraph"), OutErrors);
	if (Colors.IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Colors->Values)
		{
			FString Hex;
			if (Pair.Value.IsValid() && Pair.Value->TryGetString(Hex))
			{
				// Les couleurs des JSON sont en sRGB (#RRGGBB) : conversion en couleur linéaire pour les matériaux.
				Out.TelegraphColors.Add(FName(*Pair.Key), FLinearColor::FromSRGBColor(FColor::FromHex(Hex)));
			}
		}
	}
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::LoadAll(const FString& DataDir, FBSGameData& OutData, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	OutData = FBSGameData();

	for (const FName& HeroId : SliceHeroes())
	{
		const TSharedPtr<FJsonObject> Json = ReadJsonFile(DataDir / TEXT("heroes") / (HeroId.ToString() + TEXT(".json")), OutErrors);
		FBSHeroData Hero;
		if (Json.IsValid() && ParseHero(Json, Hero, OutErrors))
		{
			OutData.Heroes.Add(Hero.Id, Hero);
		}
	}

	if (const TSharedPtr<FJsonObject> EnemiesJson = ReadJsonFile(DataDir / TEXT("enemies.json"), OutErrors))
	{
		ParseEnemyAI(EnemiesJson, OutData.EnemyAI, OutErrors);
		const TSharedPtr<FJsonObject> Types = GetJsonObject(EnemiesJson, TEXT("types"), TEXT("enemies.json"), OutErrors);
		for (const FName& EnemyId : SliceEnemies())
		{
			const TSharedPtr<FJsonObject> Type = GetJsonObject(Types, *EnemyId.ToString(), TEXT("enemies.json > types"), OutErrors);
			FBSEnemyData Enemy;
			if (Type.IsValid() && ParseEnemy(EnemyId, Type, Enemy, OutErrors))
			{
				OutData.Enemies.Add(EnemyId, Enemy);
			}
		}
	}

	if (const TSharedPtr<FJsonObject> BossesJson = ReadJsonFile(DataDir / TEXT("bosses.json"), OutErrors))
	{
		for (const FName& BossId : SliceBosses())
		{
			const TSharedPtr<FJsonObject> Boss = GetJsonObject(BossesJson, *BossId.ToString(), TEXT("bosses.json"), OutErrors);
			FBSBossData BossData;
			if (Boss.IsValid() && ParseBoss(BossId, Boss, BossData, OutErrors))
			{
				OutData.Bosses.Add(BossId, BossData);
			}
		}
	}

	if (const TSharedPtr<FJsonObject> Controller = ReadJsonFile(DataDir / TEXT("hero_controller.json"), OutErrors))
	{
		ParseCamera(Controller, OutData.Camera, OutErrors);
	}

	if (const TSharedPtr<FJsonObject> Feedback = ReadJsonFile(DataDir / TEXT("feedback.json"), OutErrors))
	{
		ParseFeedback(Feedback, OutData.Feedback, OutErrors);
	}

	return OutErrors.Num() == ErrorsBefore;
}
