#include "Data/BSGameDataLoader.h"

#include "Data/BSDataTuning.h"
#include "BestSlayer.h"
#include "Data/BSAssetPaths.h"
#include "Data/BSGamePaths.h"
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

	/** Booléen facultatif : garde la valeur actuelle s'il manque. */
	void ReadOptionalBool(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, bool& Out)
	{
		bool Value = false;
		if (Obj.IsValid() && Obj->TryGetBoolField(Key, Value))
		{
			Out = Value;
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

	/** Objet `targeting` posé par-dessus Out ; une clé absente garde la valeur d'avant. */
	void ReadTargeting(const TSharedPtr<FJsonObject>& Parent, FBSTargetingData& Out)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		if (!Parent.IsValid() || !Parent->TryGetObjectField(TEXT("targeting"), Found) || !Found)
		{
			return;
		}
		ReadOptionalNumber(*Found, TEXT("threat_bonus"), Out.ThreatBonus);
		ReadOptionalNumber(*Found, TEXT("threat_window"), Out.ThreatWindow);
		ReadOptionalNumber(*Found, TEXT("switch_margin"), Out.SwitchMargin);
		ReadOptionalNumber(*Found, TEXT("switch_cooldown"), Out.SwitchCooldown);
		ReadOptionalNumber(*Found, TEXT("guard_threat_bonus"), Out.GuardThreatBonus);
		ReadOptionalNumber(*Found, TEXT("guard_radius"), Out.GuardRadius);
		ReadOptionalNumber(*Found, TEXT("damage_threat_bonus"), Out.DamageThreatBonus);
		ReadOptionalNumber(*Found, TEXT("damage_half_life"), Out.DamageHalfLife);
		TArray<FString> Locks;
		if ((*Found)->TryGetStringArrayField(TEXT("lock_states"), Locks))
		{
			Out.bLockWindup = Locks.Contains(TEXT("WINDUP"));
			Out.bLockActive = Locks.Contains(TEXT("ACTIVE"));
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

	/**
	 * Nombres de Obj et de ses objets imbriqués, à tous les niveaux, rangés sous « <Prefix><objet>.<clé> »
	 * (ex. arrival.spin.ramp_s). Clés « _… » et clés de Skip (au premier niveau) ignorées ; listes de nombres en
	 * « <clé>_<index> ».
	 */
	void ReadNumbersDeep(const TSharedPtr<FJsonObject>& Obj, const FString& Prefix, TMap<FName, float>& Out, const TCHAR* Skip = nullptr)
	{
		if (!Obj.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Obj->Values)
		{
			if (Field.Key.StartsWith(TEXT("_")) || !Field.Value.IsValid() || (Skip && Field.Key == Skip))
			{
				continue;
			}
			double Number = 0.0;
			const TSharedPtr<FJsonObject>* Nested = nullptr;
			if (Field.Value->Type == EJson::Number && Field.Value->TryGetNumber(Number))
			{
				Out.Add(FName(*(Prefix + Field.Key)), static_cast<float>(Number));
			}
			else if (Field.Value->Type == EJson::Object && Field.Value->TryGetObject(Nested) && Nested)
			{
				ReadNumbersDeep(*Nested, Prefix + Field.Key + TEXT("."), Out);
			}
			else if (Field.Value->Type == EJson::Array)
			{
				// Listes de nombres en « <clé>_<index> », comme ReadFlatNumberArrays (meltdown > waves → waves_0..2).
				const TArray<TSharedPtr<FJsonValue>>& Values = Field.Value->AsArray();
				for (int32 i = 0; i < Values.Num(); ++i)
				{
					double Item = 0.0;
					if (Values[i].IsValid() && Values[i]->Type == EJson::Number && Values[i]->TryGetNumber(Item))
					{
						Out.Add(FName(*FString::Printf(TEXT("%s%s_%d"), *Prefix, *Field.Key, i)), static_cast<float>(Item));
					}
				}
			}
		}
	}

	/**
	 * Textes d'une attaque de boss : « #RRGGBB » → Colors (linéaire), le reste → Strings, sous Prefix + clé
	 * (Prefix vide à la racine de l'attaque, « beam. » pour jet > beam). Clés « _doc » ignorées.
	 */
	void ReadAttackTexts(const TSharedPtr<FJsonObject>& Obj, const FString& Prefix, FBSBossAttackData& Out)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Obj->Values)
		{
			FString Text;
			if (Field.Key.StartsWith(TEXT("_")) || !Field.Value.IsValid() || Field.Value->Type != EJson::String || !Field.Value->TryGetString(Text))
			{
				continue;
			}
			const FName Key(*(Prefix + Field.Key));
			if (Text.StartsWith(TEXT("#")))
			{
				Out.Colors.Add(Key, FLinearColor::FromSRGBColor(FColor::FromHex(Text)));
			}
			else
			{
				Out.Strings.Add(Key, Text);
			}
		}
	}

	/**
	 * Listes de nombres d'une fiche d'ennemi (ex. tireur > first_shot_delay = [1, 2]) : chaque élément est rangé
	 * dans Out sous « <clé>_<index> » (first_shot_delay_0, first_shot_delay_1), à côté des nombres simples.
	 */
	void ReadFlatNumberArrays(const TSharedPtr<FJsonObject>& Obj, TMap<FName, float>& Out)
	{
		if (!Obj.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Obj->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
			if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || Pair.Value->Type != EJson::Array || !Pair.Value->TryGetArray(Values))
			{
				continue;
			}
			for (int32 i = 0; i < Values->Num(); ++i)
			{
				double Number = 0.0;
				const TSharedPtr<FJsonValue>& V = (*Values)[i];
				if (V.IsValid() && V->Type == EJson::Number && V->TryGetNumber(Number))
				{
					Out.Add(FName(*FString::Printf(TEXT("%s_%d"), *Pair.Key, i)), static_cast<float>(Number));
				}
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
	static const TArray<FName> Ids = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"),
		TEXT("fissureur"), TEXT("soigneur"), TEXT("volant")};
	return Ids;
}

const TArray<FName>& FBSGameDataLoader::AddedEnemies()
{
	static const TArray<FName> Ids = {TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")};
	return Ids;
}

const TArray<FName>& FBSGameDataLoader::SliceBosses()
{
	static const TArray<FName> Ids = {TEXT("contremaitre"), TEXT("grand_recycleur"), TEXT("mere_crachat"), TEXT("astrarique")};
	return Ids;
}

namespace BSGameDataLoaderImpl
{
	TSharedPtr<FJsonObject> ReadOneFile(const FString& Path, TArray<FString>& OutErrors)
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
}

TSharedPtr<FJsonObject> FBSGameDataLoader::ReadJsonFile(const FString& Path, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Root = BSGameDataLoaderImpl::ReadOneFile(Path, OutErrors);
	const FString Tuning = Root.IsValid() ? BSDataTuning::FileFor(Path) : FString();
	if (!Tuning.IsEmpty() && FPaths::FileExists(Tuning))
	{
		// Réglages illisibles : le jeu garde les valeurs de Godot, l'erreur est nommée
		if (const TSharedPtr<FJsonObject> Changes = BSGameDataLoaderImpl::ReadOneFile(Tuning, OutErrors))
		{
			BSDataTuning::Merge(*Root, *Changes);
		}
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

	const TSharedPtr<FJsonObject>* Stature = nullptr;
	if (Json->TryGetObjectField(TEXT("stature"), Stature) && Stature)
	{
		ReadOptionalNumber(*Stature, TEXT("scale"), Out.StatureScale);
	}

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
	ReadFlatNumberArrays(Json, Out.Numbers);
	// Réglages d'apparence du type (Volant, Fissureur) : « look.<clé> », « fissure_look.<clé> »
	// Deuxième attaque et jauge de rupture : « late_attack.<clé> », « poise.<clé> » ; coups du bestiaire : « moves.<coup>.<clé> »
	for (const TCHAR* Group : {TEXT("look"), TEXT("fissure_look"), TEXT("late_attack"), TEXT("poise"), TEXT("moves")})
	{
		const TSharedPtr<FJsonObject>* Look = nullptr;
		if (!Json->TryGetObjectField(Group, Look) || !Look)
		{
			continue;
		}
		const FString Prefix = FString(Group) + TEXT(".");
		ReadNumbersDeep(*Look, Prefix, Out.Numbers);
		for (const TCHAR* Key : {TEXT("rock_tint"), TEXT("color")})
		{
			FString Tint;
			if ((*Look)->TryGetStringField(Key, Tint) && Tint.StartsWith(TEXT("#")))
			{
				Out.Colors.Add(FName(*(Prefix + Key)), FLinearColor::FromSRGBColor(FColor::FromHex(Tint)));
			}
		}
	}
	const TSharedPtr<FJsonObject>* Resist = nullptr;
	if (Json->TryGetObjectField(TEXT("resist"), Resist) && Resist)
	{
		ReadNumberMap(*Resist, Out.Resist);
	}
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Json->Values)
	{
		FString Text;
		if (!Field.Key.StartsWith(TEXT("_")) && Field.Value.IsValid() && Field.Value->Type == EJson::String && Field.Value->TryGetString(Text)
			&& Text.StartsWith(TEXT("#")))
		{
			Out.Colors.Add(FName(*Field.Key), FLinearColor::FromSRGBColor(FColor::FromHex(Text)));
		}
	}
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
	ReadOptionalNumber(AI, TEXT("separation_lookahead"), Out.SeparationLookahead);
	if (!AI.IsValid())
	{
		return false;
	}
	ReadTargeting(AI, Out.Targeting);
	Out.EliteTargeting = Out.Targeting;
	const TSharedPtr<FJsonObject>* Elite = nullptr;
	if (EnemiesJson->TryGetObjectField(TEXT("elite"), Elite) && Elite)
	{
		ReadTargeting(*Elite, Out.EliteTargeting);
	}
	const TSharedPtr<FJsonObject>* Cover = nullptr;
	if (AI->TryGetObjectField(TEXT("area_cover"), Cover) && Cover)
	{
		ReadOptionalBool(*Cover, TEXT("enabled"), Out.AreaCover.bEnabled);
		ReadOptionalNumber(*Cover, TEXT("origin_lift_m"), Out.AreaCover.OriginLift);
		ReadOptionalNumber(*Cover, TEXT("target_lift_m"), Out.AreaCover.TargetLift);
		ReadOptionalNumber(*Cover, TEXT("min_distance_m"), Out.AreaCover.MinDistance);
		TArray<FString> ExemptNames;
		if ((*Cover)->TryGetStringArrayField(TEXT("exempt_tags"), ExemptNames))
		{
			Out.AreaCover.ExemptTags.Reset();
			for (const FString& ExemptName : ExemptNames)
			{
				Out.AreaCover.ExemptTags.Add(FName(*ExemptName));
			}
		}
	}
	ReadOptionalNumber(AI, TEXT("out_of_arena_y"), Out.OutOfArenaY);
	ReadOptionalNumber(AI, TEXT("out_of_arena_delay"), Out.OutOfArenaDelay);
	ReadOptionalNumber(AI, TEXT("home_stop_distance"), Out.HomeStopDistance);
	ReadOptionalNumber(AI, TEXT("skirt_max_height"), Out.SkirtMaxHeight);
	TMap<FName, float> Lists;
	ReadNumberMap(AI, Lists);
	ReadFlatNumberArrays(AI, Lists);
	if (const float* Ticks = Lists.Find(TEXT("skirt_memory_ticks")))
	{
		Out.SkirtMemoryTicks = FMath::RoundToInt(*Ticks);
	}
	Out.ArenaCenter = FVector2D(Lists.FindRef(TEXT("arena_center_0")), Lists.FindRef(TEXT("arena_center_1")));
	for (const TCHAR* Group : {TEXT("hit_reaction"), TEXT("poise")})
	{
		const TSharedPtr<FJsonObject>* Reaction = nullptr;
		if (AI->TryGetObjectField(Group, Reaction) && Reaction)
		{
			ReadNumbersDeep(*Reaction, FString(Group) + TEXT("."), Out.Reactions);
			TArray<FString> Finals;
			if ((*Reaction)->TryGetStringArrayField(TEXT("heavy_tags"), Finals))
			{
				for (const FString& Final : Finals)
				{
					Out.FinalHitTags.Add(FName(*Final));
				}
			}
		}
	}
	const TSharedPtr<FJsonObject>* Slam = nullptr;
	if (AI->TryGetObjectField(TEXT("wall_slam"), Slam) && Slam)
	{
		(*Slam)->TryGetBoolField(TEXT("enabled"), Out.bWallSlam);
		ReadOptionalNumber(*Slam, TEXT("min_knockback"), Out.WallSlamMinKnockback);
		ReadOptionalNumber(*Slam, TEXT("min_impact_speed"), Out.WallSlamMinSpeed);
		ReadOptionalNumber(*Slam, TEXT("max_normal_y"), Out.WallSlamMaxNormalZ);
		ReadOptionalNumber(*Slam, TEXT("stun_s"), Out.WallSlamStun);
		ReadOptionalNumber(*Slam, TEXT("elite_stun_s"), Out.WallSlamEliteStun);
	}
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseBossCommon(const TSharedPtr<FJsonObject>& BossesJson, FBSBossCommonData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = TEXT("bosses.json");
	ReadNumber(BossesJson, TEXT("min_telegraph"), Out.MinTelegraph, Where, OutErrors);
	const TSharedPtr<FJsonObject> Selection = GetJsonObject(BossesJson, TEXT("selection"), Where, OutErrors);
	ReadNumber(Selection, TEXT("repeat_weight_mult"), Out.RepeatWeightMult, Where + TEXT(" > selection"), OutErrors);
	ReadInt(Selection, TEXT("max_repeats"), Out.MaxRepeats, Where + TEXT(" > selection"), OutErrors);
	ReadOptionalNumber(Selection, TEXT("reposition_time"), Out.RepositionTime);
	ReadOptionalNumber(Selection, TEXT("rise_time"), Out.RiseTime);
	ReadOptionalNumber(Selection, TEXT("phase_recover_mult"), Out.PhaseRecoverMult);
	const TSharedPtr<FJsonObject> Stagger = GetJsonObject(BossesJson, TEXT("stagger"), Where, OutErrors);
	ReadNumberMap(Stagger, Out.Stagger);
	if (Stagger.IsValid())
	{
		const TSharedPtr<FJsonObject>* Tags = nullptr;
		if (Stagger->TryGetObjectField(TEXT("tag_gains"), Tags) && Tags)
		{
			ReadNumberMap(*Tags, Out.StaggerTagGains);
		}
	}
	ReadNumberMap(GetJsonObject(BossesJson, TEXT("phase_change"), Where, OutErrors), Out.PhaseChange);
	const TSharedPtr<FJsonObject>* Contact = nullptr;
	if (BossesJson.IsValid() && BossesJson->TryGetObjectField(TEXT("contact"), Contact) && Contact)
	{
		ReadNumberMap(*Contact, Out.Contact);
	}
	const TSharedPtr<FJsonObject> Coop = GetJsonObject(BossesJson, TEXT("coop"), Where, OutErrors);
	ReadNumber(Coop, TEXT("health_per_extra_hero"), Out.CoopHealthPerHero, Where + TEXT(" > coop"), OutErrors);
	ReadNumber(Coop, TEXT("stagger_per_extra_hero"), Out.CoopStaggerPerHero, Where + TEXT(" > coop"), OutErrors);
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseBoss(FName Id, const TSharedPtr<FJsonObject>& Json, FBSBossData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = FString::Printf(TEXT("bosses.json > %s"), *Id.ToString());
	Out.Id = Id;
	ReadOptionalString(Json, TEXT("name"), Out.Name);
	ReadOptionalString(Json, TEXT("epithet"), Out.Epithet);
	ReadNumber(Json, TEXT("health"), Out.Health, Where, OutErrors);
	ReadNumber(Json, TEXT("speed"), Out.Speed, Where, OutErrors);
	ReadOptionalNumber(Json, TEXT("damage_mult"), Out.DamageMult);
	ReadOptionalNumber(Json, TEXT("phase_transition"), Out.PhaseTransition);
	ReadOptionalNumber(Json, TEXT("rush_range"), Out.RushRange);
	ReadOptionalNumber(Json, TEXT("rush_speed_mult"), Out.RushSpeedMult);
	ReadOptionalNumber(Json, TEXT("intro_time"), Out.IntroTime);
	// Nombres de la racine et de ses objets, à tous les niveaux (keep_min, arrival.land_t, model.shatter.vanish.after_s…).
	ReadNumbersDeep(Json, TEXT(""), Out.Numbers, TEXT("attacks"));
	// Seuils de phase (boss_base.gd > phase_thresholds) : la liste « phases » si elle existe ([0.66, 0.33] : 3 phases),
	// sinon phase2_at seul.
	const TArray<TSharedPtr<FJsonValue>>* PhaseList = nullptr;
	if (Json->TryGetArrayField(TEXT("phases"), PhaseList) && PhaseList)
	{
		for (const TSharedPtr<FJsonValue>& V : *PhaseList)
		{
			double Share = 0.0;
			if (V.IsValid() && V->TryGetNumber(Share) && Share > 0.0)
			{
				Out.PhaseThresholds.Add(static_cast<float>(Share));
			}
		}
	}
	else
	{
		float Phase2At = -1.f;
		ReadOptionalNumber(Json, TEXT("phase2_at"), Phase2At);
		if (Phase2At > 0.f)
		{
			Out.PhaseThresholds.Add(Phase2At);
		}
	}
	float Adds = 0.f;
	ReadOptionalNumber(Json, TEXT("phase2_adds"), Adds);
	Out.Phase2Adds = FMath::RoundToInt(Adds);
	FString AddType;
	ReadOptionalString(Json, TEXT("phase2_add_type"), AddType);
	Out.Phase2AddType = FName(*AddType);
	ReadOptionalNumber(Json, TEXT("phase2_add_distance"), Out.Phase2AddDistance);

	// Boss final : minuteur de phase et armure à paliers (facultatifs, désactivés s'ils manquent).
	const TSharedPtr<FJsonObject>* PhaseTimer = nullptr;
	if (Json->TryGetObjectField(TEXT("phase_timer"), PhaseTimer) && PhaseTimer)
	{
		ReadOptionalBool(*PhaseTimer, TEXT("enabled"), Out.bPhaseTimer);
		ReadOptionalNumber(*PhaseTimer, TEXT("seconds"), Out.PhaseTimerSeconds);
	}
	const TSharedPtr<FJsonObject>* Armor = nullptr;
	if (Json->TryGetObjectField(TEXT("armor"), Armor) && Armor)
	{
		ReadOptionalBool(*Armor, TEXT("enabled"), Out.bArmor);
		float WindowTicks = Out.ArmorWindowTicks, MaxTier = Out.ArmorMaxTier, CalmTicks = Out.ArmorCalmTicks;
		ReadOptionalNumber(*Armor, TEXT("window_ticks"), WindowTicks);
		ReadOptionalNumber(*Armor, TEXT("max_tier"), MaxTier);
		ReadOptionalNumber(*Armor, TEXT("calm_ticks"), CalmTicks);
		Out.ArmorWindowTicks = FMath::RoundToInt(WindowTicks);
		Out.ArmorMaxTier = FMath::RoundToInt(MaxTier);
		Out.ArmorCalmTicks = FMath::RoundToInt(CalmTicks);
		ReadOptionalNumber(*Armor, TEXT("threshold_share"), Out.ArmorThresholdShare);
		ReadOptionalNumber(*Armor, TEXT("reduction_per_tier"), Out.ArmorReductionPerTier);
	}

	const TSharedPtr<FJsonObject> Model = GetJsonObject(Json, TEXT("model"), Where, OutErrors);
	if (Model.IsValid() && !Model->TryGetStringField(TEXT("scene"), Out.GodotModelPath))
	{
		OutErrors.Add(Where + TEXT(" > model : « scene » absent"));
	}
	ReadOptionalNumber(Model, TEXT("scale"), Out.ModelScale);
	FString Telegraph;
	ReadOptionalString(Model, TEXT("telegraph"), Telegraph);
	if (!Telegraph.IsEmpty())
	{
		Out.TelegraphColor = FLinearColor::FromSRGBColor(FColor::FromHex(Telegraph));
	}
	Out.UnrealModelPath = BSAssetPaths::GodotToUnreal(Out.GodotModelPath);
	// Accessoires posés par le boss (props > cube, saw…) : chemin Godot → chemin Unreal importé.
	const TSharedPtr<FJsonObject>* Props = nullptr;
	if (Json->TryGetObjectField(TEXT("props"), Props) && Props)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Prop : (*Props)->Values)
		{
			FString Path;
			if (!Prop.Key.StartsWith(TEXT("_")) && Prop.Value.IsValid() && Prop.Value->TryGetString(Path))
			{
				Out.Props.Add(FName(*Prop.Key), BSAssetPaths::PropMesh(Path));
			}
		}
	}

	const TSharedPtr<FJsonObject> Attacks = GetJsonObject(Json, TEXT("attacks"), Where, OutErrors);
	if (Attacks.IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Attacks->Values)
		{
			const TSharedPtr<FJsonObject>* AttackObj = nullptr;
			if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetObject(AttackObj) || !AttackObj)
			{
				continue;
			}
			const FString AttackWhere = Where + TEXT(" > attacks > ") + Pair.Key;
			FBSBossAttackData A;
			A.Id = FName(*Pair.Key);
			ReadNumber(*AttackObj, TEXT("windup"), A.Windup, AttackWhere, OutErrors);
			ReadNumber(*AttackObj, TEXT("recover"), A.Recover, AttackWhere, OutErrors);
			ReadOptionalNumber(*AttackObj, TEXT("weight"), A.Weight);
			ReadOptionalNumber(*AttackObj, TEXT("cooldown"), A.Cooldown);
			ReadOptionalNumber(*AttackObj, TEXT("min_range"), A.MinRange);
			ReadOptionalNumber(*AttackObj, TEXT("max_range"), A.MaxRange);
			float MinPhase = 1.f, MaxPhase = 99.f;
			ReadOptionalNumber(*AttackObj, TEXT("min_phase"), MinPhase);
			ReadOptionalNumber(*AttackObj, TEXT("max_phase"), MaxPhase);
			A.MinPhase = FMath::RoundToInt(MinPhase);
			A.MaxPhase = FMath::RoundToInt(MaxPhase);
			// Nombres à tous les niveaux (jet > beam > radius → « beam.radius ») ; textes et couleurs sur un niveau.
			ReadNumbersDeep(*AttackObj, TEXT(""), A.Numbers);
			ReadAttackTexts(*AttackObj, TEXT(""), A);
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : (*AttackObj)->Values)
			{
				const TSharedPtr<FJsonObject>* Nested = nullptr;
				if (!Field.Key.StartsWith(TEXT("_")) && Field.Value.IsValid() && Field.Value->Type == EJson::Object
					&& Field.Value->TryGetObject(Nested) && Nested)
				{
					ReadAttackTexts(*Nested, Field.Key + TEXT("."), A);
				}
			}
			Out.Attacks.Add(A.Id, A);
		}
	}
	if (Out.Attacks.IsEmpty())
	{
		OutErrors.Add(Where + TEXT(" : aucune attaque"));
	}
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
	const TSharedPtr<FJsonObject>* Near = nullptr;
	if (Json.IsValid() && Json->TryGetObjectField(TEXT("shake_near"), Near) && Near)
	{
		TMap<FName, float> Flat;
		ReadNumbersDeep(*Near, TEXT(""), Flat);
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Near)->Values)
		{
			if (!Pair.Key.StartsWith(TEXT("_")))
			{
				Out.ShakeNear.Add(FName(*Pair.Key), FVector2D(Flat.FindRef(FName(*(Pair.Key + TEXT(".trauma")))), Flat.FindRef(FName(*(Pair.Key + TEXT(".radius_m"))))));
			}
		}
	}
	const TSharedPtr<FJsonObject>* Readability = nullptr;
	if (Json.IsValid() && Json->TryGetObjectField(TEXT("readability"), Readability) && Readability)
	{
		float Lights = static_cast<float>(Out.OrbLightsMax);
		ReadOptionalNumber(*Readability, TEXT("projectile_lights_max"), Lights);
		Out.OrbLightsMax = FMath::RoundToInt(Lights);
	}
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
	// Orbe des tirs ennemis (facultatif) : body_color, core_color, reflected_color (#RRGGBB sRGB).
	const TSharedPtr<FJsonObject>* Orb = nullptr;
	if (Json.IsValid() && Json->TryGetObjectField(TEXT("enemy_orb"), Orb) && Orb && Orb->IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Orb)->Values)
		{
			FString Hex;
			if (Pair.Key.EndsWith(TEXT("_color")) && Pair.Value.IsValid() && Pair.Value->TryGetString(Hex))
			{
				Out.OrbColors.Add(FName(*Pair.Key), FLinearColor::FromSRGBColor(FColor::FromHex(Hex)));
			}
		}
	}
	return OutErrors.Num() == ErrorsBefore;
}

FString FBSGameDataLoader::DefaultSliceFile()
{
	return BSGamePaths::Project(TEXT("Data/partie_courte.json"));
}

bool FBSGameDataLoader::LoadAll(const FString& DataDir, FBSGameData& OutData, TArray<FString>& OutErrors, const FString& SliceFile)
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
		for (const FName& EnemyId : AddedEnemies())
		{
			const TSharedPtr<FJsonObject>* Type = nullptr;
			FBSEnemyData Enemy;
			if (Types.IsValid() && Types->TryGetObjectField(EnemyId.ToString(), Type) && Type && ParseEnemy(EnemyId, *Type, Enemy, OutErrors))
			{
				OutData.Enemies.Add(EnemyId, Enemy);
			}
		}
	}

	if (const TSharedPtr<FJsonObject> BossesJson = ReadJsonFile(DataDir / TEXT("bosses.json"), OutErrors))
	{
		ParseBossCommon(BossesJson, OutData.BossCommon, OutErrors);
		// Un boss vise comme les ennemis (enemies.json, lu avant), avec ses réglages par-dessus
		OutData.BossCommon.Targeting = OutData.EnemyAI.Targeting;
		ReadTargeting(BossesJson, OutData.BossCommon.Targeting);
		OutData.BossCommon.DecisionInterval = OutData.EnemyAI.DecisionInterval;
		OutData.BossCommon.AreaCover = OutData.EnemyAI.AreaCover;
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
		const TSharedPtr<FJsonObject>* Fight = nullptr;
		if (Feedback->TryGetObjectField(TEXT("boss_fight_camera"), Fight) && Fight)
		{
			ReadOptionalBool(*Fight, TEXT("enabled"), OutData.Camera.bBossFight);
			ReadOptionalNumber(*Fight, TEXT("extra_distance"), OutData.Camera.BossFightExtraDistance);
			ReadOptionalNumber(*Fight, TEXT("fov_add_deg"), OutData.Camera.BossFightFovAddDeg);
			ReadOptionalNumber(*Fight, TEXT("range_m"), OutData.Camera.BossFightRangeM);
			ReadOptionalNumber(*Fight, TEXT("k"), OutData.Camera.BossFightK);
		}
	}

	if (const TSharedPtr<FJsonObject> Waves = ReadJsonFile(DataDir / TEXT("arena_waves.json"), OutErrors))
	{
		ParseWaves(Waves, OutData.Waves, OutErrors);
	}

	if (const TSharedPtr<FJsonObject> Slice = ReadJsonFile(SliceFile, OutErrors))
	{
		ParseSlice(Slice, OutData.Slice, OutErrors);
	}

	return OutErrors.Num() == ErrorsBefore;
}

namespace
{
	void ReadIntMap(const TSharedPtr<FJsonObject>& Obj, TMap<FName, int32>& Out)
	{
		TMap<FName, float> Raw;
		ReadNumberMap(Obj, Raw);
		for (const TPair<FName, float>& Pair : Raw)
		{
			Out.Add(Pair.Key, FMath::RoundToInt(Pair.Value));
		}
	}
}

bool FBSGameDataLoader::ParseWaves(const TSharedPtr<FJsonObject>& Json, FBSWaveData& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = TEXT("arena_waves.json");
	ReadNumberMap(Json, Out.Numbers);
	for (const TCHAR* Key : {TEXT("prep_time"), TEXT("wave_duration"), TEXT("break_time"), TEXT("budget_base"), TEXT("budget_growth"),
		TEXT("health_growth_per_wave"), TEXT("damage_growth_per_wave"), TEXT("max_alive_start"), TEXT("max_alive_end"),
		TEXT("max_alive_ramp_minutes"), TEXT("max_alive_cap"), TEXT("group_size_max"), TEXT("group_interval"),
		TEXT("spawn_min_distance"), TEXT("arena_half_size"), TEXT("marker_time")})
	{
		if (!Out.Numbers.Contains(Key))
		{
			OutErrors.Add(FString::Printf(TEXT("%s : nombre « %s » absent"), *Where, Key));
		}
	}
	ReadNumberMap(GetJsonObject(Json, TEXT("type_weights"), Where, OutErrors), Out.TypeWeights);
	ReadIntMap(GetJsonObject(Json, TEXT("type_unlock_wave"), Where, OutErrors), Out.TypeUnlockWave);
	ReadNumberMap(GetJsonObject(Json, TEXT("type_max_share"), Where, OutErrors), Out.TypeMaxShare);
	ReadNumberMap(GetJsonObject(Json, TEXT("gates"), Where, OutErrors), Out.Gates);

	const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
	if (!Json.IsValid() || !Json->TryGetArrayField(TEXT("gate_points"), Points))
	{
		OutErrors.Add(Where + TEXT(" : liste « gate_points » absente"));
	}
	else
	{
		for (const TSharedPtr<FJsonValue>& V : *Points)
		{
			const TArray<TSharedPtr<FJsonValue>>* XZ = nullptr;
			if (!V.IsValid() || !V->TryGetArray(XZ) || XZ->Num() != 2)
			{
				OutErrors.Add(Where + TEXT(" : un point de « gate_points » n'est pas [x, z]"));
				continue;
			}
			// Godot : X à droite, Z vers la caméra ; Unreal : X devant, Y à droite. Même plan au sol, X → X, Z → Y.
			Out.GatePoints.Add(FVector2D((*XZ)[0]->AsNumber(), (*XZ)[1]->AsNumber()));
		}
	}
	return OutErrors.Num() == ErrorsBefore;
}

bool FBSGameDataLoader::ParseSlice(const TSharedPtr<FJsonObject>& Json, FBSSliceRules& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString Where = TEXT("partie_courte.json");
	ReadInt(Json, TEXT("final_wave"), Out.FinalWave, Where, OutErrors);
	FString Boss;
	ReadOptionalString(Json, TEXT("boss"), Boss);
	if (Boss.IsEmpty())
	{
		OutErrors.Add(Where + TEXT(" : « boss » absent"));
	}
	Out.Boss = FName(*Boss);
	ReadOptionalNumber(Json, TEXT("boss_intro_time"), Out.BossIntroTime);
	ReadOptionalBool(Json, TEXT("boss_is_final"), Out.bBossIsFinal);
	ReadOptionalBool(Json, TEXT("boss_phase_timer"), Out.bBossPhaseTimer);
	ReadIntMap(GetJsonObject(Json, TEXT("type_unlock_wave"), Where, OutErrors), Out.TypeUnlockWave);
	if (Out.TypeUnlockWave.IsEmpty())
	{
		OutErrors.Add(Where + TEXT(" : aucun type dans « type_unlock_wave »"));
	}
	return OutErrors.Num() == ErrorsBefore;
}
