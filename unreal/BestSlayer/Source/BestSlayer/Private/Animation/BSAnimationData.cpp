#include "Animation/BSAnimationData.h"

#include "Data/BSGameDataLoader.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/Paths.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	TSharedPtr<FJsonObject> AnimJsonChild(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		return (Obj.IsValid() && Obj->TryGetObjectField(Key, Found) && Found) ? *Found : nullptr;
	}

	void AnimJsonNum(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float& Out)
	{
		double V = 0.0;
		if (Obj.IsValid() && Obj->TryGetNumberField(Key, V))
		{
			Out = static_cast<float>(V);
		}
	}

	void AnimJsonBool(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, bool& Out)
	{
		bool B = false;
		if (Obj.IsValid() && Obj->TryGetBoolField(Key, B))
		{
			Out = B;
		}
	}

	/** Paire [min, max] d'un tableau de deux nombres. */
	void AnimJsonRange(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float& OutMin, float& OutMax)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr && Arr->Num() == 2)
		{
			double A = 0.0;
			double B = 0.0;
			if ((*Arr)[0]->TryGetNumber(A) && (*Arr)[1]->TryGetNumber(B))
			{
				OutMin = static_cast<float>(A);
				OutMax = static_cast<float>(B);
			}
		}
	}

	TArray<FString> AnimJsonStrings(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key)
	{
		TArray<FString> Out;
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr)
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				FString S;
				if (V.IsValid() && V->TryGetString(S))
				{
					Out.Add(S);
				}
			}
		}
		return Out;
	}

	FBSAnimClip AnimResolve(const BSAnimationData::FClipResolver& Resolver, const FString& Asset, bool bLoop)
	{
		FBSAnimClip Clip = (Resolver && !Asset.IsEmpty()) ? Resolver(Asset) : FBSAnimClip();
		Clip.bLoop = bLoop;
		return Clip;
	}

	TSharedPtr<FJsonObject> AnimSection(const FString& AnimPath, const TCHAR* Section, TArray<FString>& OutErrors)
	{
		const TSharedPtr<FJsonObject> Root = FBSGameDataLoader::ReadJsonFile(AnimPath, OutErrors);
		const TSharedPtr<FJsonObject> Found = AnimJsonChild(Root, Section);
		if (Root.IsValid() && !Found.IsValid())
		{
			OutErrors.Add(FString::Printf(TEXT("animation.json : section « %s » manquante"), Section));
		}
		return Found;
	}

	/** feedback.json > crowd_variety (crowd_variety.gd > config) et enemy_weight (attack_weight_model.gd > config_for). */
	void AnimReadFeedback(const TSharedPtr<FJsonObject>& Feedback, FName EnemyId, FBSCrowdVarietyConfig& V, FBSAttackWeightConfig& W)
	{
		if (const TSharedPtr<FJsonObject> Crowd = AnimJsonChild(Feedback, TEXT("crowd_variety")))
		{
			AnimJsonBool(Crowd, TEXT("enabled"), V.bEnabled);
			if (const TSharedPtr<FJsonObject> Loops = AnimJsonChild(Crowd, TEXT("loops")))
			{
				AnimJsonNum(Loops, TEXT("rate_jitter"), V.RateJitter);
				AnimJsonBool(Loops, TEXT("phase_offset"), V.bPhaseOffset);
			}
			if (const TSharedPtr<FJsonObject> F = AnimJsonChild(Crowd, TEXT("flinch")))
			{
				V.bFlinch = true;
				AnimJsonBool(F, TEXT("enabled"), V.bFlinch);
				AnimJsonNum(F, TEXT("kick"), V.Kick);
				AnimJsonNum(F, TEXT("heavy_kick"), V.HeavyKick);
				AnimJsonNum(F, TEXT("stiffness"), V.Stiffness);
				AnimJsonNum(F, TEXT("heavy_stiffness"), V.HeavyStiffness);
				AnimJsonNum(F, TEXT("damping"), V.Damping);
				AnimJsonNum(F, TEXT("max_deg"), V.MaxDeg);
				AnimJsonNum(F, TEXT("telegraph_mult"), V.TelegraphMult);
				AnimJsonNum(F, TEXT("heavy_step_m"), V.HeavyStepM);
				AnimJsonNum(F, TEXT("step_return"), V.StepReturn);
			}
			if (const TSharedPtr<FJsonObject> S = AnimJsonChild(Crowd, TEXT("strike")))
			{
				V.bStrike = true;
				AnimJsonBool(S, TEXT("enabled"), V.bStrike);
				AnimJsonRange(S, TEXT("twist_deg"), V.TwistMinDeg, V.TwistMaxDeg);
				AnimJsonRange(S, TEXT("depth"), V.DepthMin, V.DepthMax);
				AnimJsonNum(S, TEXT("follow_through"), V.FollowThrough);
				AnimJsonNum(S, TEXT("snap"), V.StrikeSnap);
				AnimJsonNum(S, TEXT("smooth"), V.StrikeSmooth);
			}
		}
		if (const TSharedPtr<FJsonObject> Weight = AnimJsonChild(Feedback, TEXT("enemy_weight")))
		{
			W.bEnabled = true;
			AnimJsonBool(Weight, TEXT("enabled"), W.bEnabled);
			// Défauts, puis le type par-dessus
			for (const TSharedPtr<FJsonObject>& Layer : {AnimJsonChild(Weight, TEXT("defaults")),
				AnimJsonChild(AnimJsonChild(Weight, TEXT("types")), *EnemyId.ToString())})
			{
				AnimJsonNum(Layer, TEXT("lean_back_deg"), W.LeanBackDeg);
				AnimJsonNum(Layer, TEXT("crouch_m"), W.CrouchM);
				AnimJsonNum(Layer, TEXT("strike_lean_deg"), W.StrikeLeanDeg);
				AnimJsonNum(Layer, TEXT("recover_lean"), W.RecoverLean);
				AnimJsonNum(Layer, TEXT("recover_hold"), W.RecoverHold);
				AnimJsonNum(Layer, TEXT("recover_rate"), W.RecoverRate);
				AnimJsonNum(Layer, TEXT("smooth"), W.Smooth);
				AnimJsonNum(Layer, TEXT("strike_snap"), W.StrikeSnap);
				AnimJsonNum(Layer, TEXT("hit_hold_s"), W.HitHoldS);
				AnimJsonNum(Layer, TEXT("windup_tremble"), W.WindupTremble);
				AnimJsonNum(Layer, TEXT("tremble_m"), W.TrembleM);
			}
		}
	}
}

FString BSAnimationData::DefaultPath()
{
	return FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/animation.json"));
}

bool BSAnimationData::LoadHero(const FString& AnimPath, const FString& DataDir, FName HeroId, const FClipResolver& Resolver,
	FBSHeroAnimConfig& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> H = AnimJsonChild(AnimSection(AnimPath, TEXT("heroes"), OutErrors), *HeroId.ToString());
	if (!H.IsValid())
	{
		OutErrors.Add(FString::Printf(TEXT("animation.json > heroes > %s manquant"), *HeroId.ToString()));
		return false;
	}
	const TArray<FString> Loops = AnimJsonStrings(H, TEXT("loops"));
	const TSharedPtr<FJsonObject> Clips = AnimJsonChild(H, TEXT("clips"));
	for (int32 I = 0; I < static_cast<int32>(EBSHeroAnim::Count); ++I)
	{
		const FString Key(ANSI_TO_TCHAR(BSHeroAnim::Key(static_cast<EBSHeroAnim>(I))));
		FString Asset;
		if (Clips.IsValid())
		{
			Clips->TryGetStringField(Key, Asset);
		}
		Out.Clips[I] = AnimResolve(Resolver, Asset, Loops.Contains(Key));
	}
	if (const TSharedPtr<FJsonObject> Hold = AnimJsonChild(H, TEXT("hold_s")))
	{
		AnimJsonNum(Hold, TEXT("skill"), Out.HoldSkill);
		AnimJsonNum(Hold, TEXT("ultimate"), Out.HoldUltimate);
		AnimJsonNum(Hold, TEXT("dash"), Out.HoldDash);
		AnimJsonNum(Hold, TEXT("hit"), Out.HoldHit);
		AnimJsonNum(Hold, TEXT("hit_heavy"), Out.HoldHitHeavy);
		AnimJsonNum(Hold, TEXT("default"), Out.HoldDefault);
	}
	if (const TSharedPtr<FJsonObject> Part = AnimJsonChild(H, TEXT("hold_part")))
	{
		AnimJsonNum(Part, TEXT("run_start"), Out.RunStartHold);
		AnimJsonNum(Part, TEXT("run_stop"), Out.RunStopHold);
		AnimJsonNum(Part, TEXT("land_still"), Out.LandHoldStill);
	}
	if (const TSharedPtr<FJsonObject> Blend = AnimJsonChild(H, TEXT("blend_s")))
	{
		AnimJsonNum(Blend, TEXT("default"), Out.Blend);
		AnimJsonNum(Blend, TEXT("jump"), Out.JumpBlend);
		AnimJsonNum(Blend, TEXT("air"), Out.AirBlend);
		AnimJsonNum(Blend, TEXT("land"), Out.LandBlend);
		AnimJsonNum(Blend, TEXT("run"), Out.RunBlend);
		AnimJsonNum(Blend, TEXT("charge"), Out.ChargeBlend);
	}
	AnimJsonNum(H, TEXT("move_threshold_ms"), Out.MoveThresholdMS);
	AnimJsonNum(H, TEXT("run_speed_ref_ms"), Out.RunSpeedRefMS);
	AnimJsonNum(H, TEXT("soft_flinch_strength"), Out.SoftFlinchStrength);
	if (const TSharedPtr<FJsonObject> Spin = AnimJsonChild(H, TEXT("spin")))
	{
		AnimJsonNum(Spin, TEXT("delay_s"), Out.SpinDelayS);
		AnimJsonNum(Spin, TEXT("turn_s"), Out.SpinTurnS);
	}

	// Réglages du jeu : heroes/<id>.json > poses (kit, plunge, rest)
	const TSharedPtr<FJsonObject> HeroJson = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("heroes") / (HeroId.ToString() + TEXT(".json")), OutErrors);
	const TSharedPtr<FJsonObject> Poses = AnimJsonChild(HeroJson, TEXT("poses"));
	if (const TSharedPtr<FJsonObject> Kit = AnimJsonChild(Poses, TEXT("kit")))
	{
		AnimJsonNum(Kit, TEXT("heavy_knockback"), Out.HeavyKnockback);
		AnimJsonNum(Kit, TEXT("land_min_fall_speed"), Out.LandMinFallSpeed);
		AnimJsonNum(Kit, TEXT("land_lock_moving_s"), Out.LandLockMovingS);
		AnimJsonBool(Kit, TEXT("tail_cancel"), Out.bTailCancel);
		AnimJsonNum(Kit, TEXT("flinch_deg"), Out.FlinchDeg);
		AnimJsonNum(Kit, TEXT("flinch_rise_s"), Out.FlinchRiseS);
		AnimJsonNum(Kit, TEXT("flinch_decay_s"), Out.FlinchDecayS);
		AnimJsonNum(Kit, TEXT("side_share"), Out.SideShare);
	}
	if (const TSharedPtr<FJsonObject> Plunge = AnimJsonChild(Poses, TEXT("plunge")))
	{
		AnimJsonNum(Plunge, TEXT("dive_blend_s"), Out.DiveBlendS);
		AnimJsonNum(Plunge, TEXT("plant_blend_s"), Out.PlantBlendS);
		AnimJsonNum(Plunge, TEXT("plant_hold_s"), Out.PlantHoldS);
	}
	if (const TSharedPtr<FJsonObject> Rest = AnimJsonChild(Poses, TEXT("rest")))
	{
		AnimJsonRange(Rest, TEXT("delay_s"), Out.RestDelayMin, Out.RestDelayMax);
		AnimJsonNum(Rest, TEXT("blend_in_s"), Out.RestBlendInS);
		AnimJsonNum(Rest, TEXT("blend_out_s"), Out.RestBlendOutS);
		FString Prefix;
		H->TryGetStringField(TEXT("rest_prefix"), Prefix);
		Out.RestVariants.Reset();
		if (const TSharedPtr<FJsonObject> Variants = AnimJsonChild(Rest, TEXT("variants")))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Variants->Values)
			{
				double Weight = 0.0;
				if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetNumber(Weight))
				{
					continue;
				}
				FBSRestVariant& R = Out.RestVariants.AddDefaulted_GetRef();
				R.Clip = AnimResolve(Resolver, Prefix + Pair.Key, false);
				R.Weight = static_cast<float>(Weight);
			}
		}
	}
	if (!Out.Get(EBSHeroAnim::Idle).IsValid())
	{
		OutErrors.Add(FString::Printf(TEXT("animation.json > heroes > %s : clip « idle » introuvable dans le modèle"), *HeroId.ToString()));
	}
	return OutErrors.Num() == ErrorsBefore;
}

TArray<TPair<FName, float>> BSAnimationData::LoadHeroFlinchBones(const FString& AnimPath, FName HeroId)
{
	TArray<TPair<FName, float>> Bones;
	TArray<FString> Ignored;
	const TSharedPtr<FJsonObject> H = AnimJsonChild(AnimSection(AnimPath, TEXT("heroes"), Ignored), *HeroId.ToString());
	if (const TSharedPtr<FJsonObject> Share = AnimJsonChild(H, TEXT("flinch_bones")))
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Share->Values)
		{
			double V = 0.0;
			if (!Pair.Key.StartsWith(TEXT("_")) && Pair.Value.IsValid() && Pair.Value->TryGetNumber(V))
			{
				Bones.Add(TPair<FName, float>(FName(*Pair.Key), static_cast<float>(V)));
			}
		}
	}
	return Bones;
}

bool BSAnimationData::LoadRoster(const FBSRosterClipTable& Table, const FString& DataDir, FName HeroId, const FClipResolver& Resolver,
	FBSRosterAnimConfig& Out, FBSRosterCastLift& OutLift, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	for (int32 I = 0; I < static_cast<int32>(EBSRosterAnim::Count); ++I)
	{
		const EBSRosterAnim Anim = static_cast<EBSRosterAnim>(I);
		const FString Key(ANSI_TO_TCHAR(BSRosterAnim::Key(Anim)));
		if (const FString* Asset = Table.Clips.Find(Key))
		{
			// La boucle vient du fichier exporté avec le modèle (Resolver)
			Out.Clips[I] = Resolver ? Resolver(*Asset) : FBSAnimClip();
			if (!Out.Clips[I].IsValid())
			{
				OutErrors.Add(FString::Printf(TEXT("%s : clip « %s » (%s) introuvable dans le modèle"), *HeroId.ToString(), **Asset, *Key));
			}
		}
		if (const float* Seconds = Table.Holds.Find(Key))
		{
			Out.SetHold(Anim, *Seconds);
		}
	}
	Out.RunSpeedRefMS = Table.RunSpeedRefMS;
	Out.ReleaseLeadS = Table.ReleaseLeadS;
	Out.ReleaseBlendS = Table.ReleaseBlendS;

	const TSharedPtr<FJsonObject> Hero = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("heroes") / (HeroId.ToString() + TEXT(".json")), OutErrors);
	const auto ReadHold = [&Out](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, EBSRosterAnim Anim)
	{
		float Seconds = Out.Hold(Anim);
		AnimJsonNum(Obj, Key, Seconds);
		Out.SetHold(Anim, Seconds);
	};
	if (const TSharedPtr<FJsonObject> Kit = AnimJsonChild(AnimJsonChild(Hero, TEXT("poses")), TEXT("kit")))
	{
		ReadHold(Kit, TEXT("skill_hold_s"), EBSRosterAnim::Skill);
		ReadHold(Kit, TEXT("skill_hold_s"), EBSRosterAnim::SkillAlt);
		ReadHold(Kit, TEXT("ultimate_hold_s"), EBSRosterAnim::Ultimate);
		ReadHold(Kit, TEXT("hit_hold_s"), EBSRosterAnim::Hit);
		ReadHold(Kit, TEXT("hit_heavy_hold_s"), EBSRosterAnim::HitHeavy);
		AnimJsonNum(Kit, TEXT("lead_s"), Out.LeadS);
		AnimJsonNum(Kit, TEXT("heavy_knockback"), Out.HeavyKnockback);
		AnimJsonNum(Kit, TEXT("land_min_fall_speed"), Out.LandMinFallSpeed);
		AnimJsonNum(Kit, TEXT("land_lock_moving_s"), Out.LandLockMovingS);
		AnimJsonBool(Kit, TEXT("tail_cancel"), Out.bTailCancel);
		AnimJsonNum(Kit, TEXT("flinch_deg"), Out.FlinchDeg);
		AnimJsonNum(Kit, TEXT("flinch_rise_s"), Out.FlinchRiseS);
		AnimJsonNum(Kit, TEXT("flinch_decay_s"), Out.FlinchDecayS);
		AnimJsonNum(Kit, TEXT("side_share"), Out.SideShare);
	}
	if (const TSharedPtr<FJsonObject> Ultimate = AnimJsonChild(Hero, TEXT("ultimate")))
	{
		ReadHold(Ultimate, TEXT("windup"), EBSRosterAnim::UltWindup);
		ReadHold(Ultimate, TEXT("step_interval"), EBSRosterAnim::UltStep);
		AnimJsonNum(Ultimate, TEXT("hover_height"), OutLift.HeightM);
		AnimJsonNum(Ultimate, TEXT("landing_time"), OutLift.LandingS);
	}
	if (const TSharedPtr<FJsonObject> AirCast = AnimJsonChild(AnimJsonChild(Hero, TEXT("levitation")), TEXT("air_cast")))
	{
		// Sévère : sort aérien tenu le temps du vol, impact au tick d'impact du jeu (60 Hz)
		float HoverTicks = 0.f;
		float ImpactTick = -1.f;
		AnimJsonNum(AirCast, TEXT("hover_ticks"), HoverTicks);
		AnimJsonNum(AirCast, TEXT("impact_tick"), ImpactTick);
		if (HoverTicks > 0.f)
		{
			Out.SetHold(EBSRosterAnim::Plunge, HoverTicks / 60.f);
		}
		Out.PlungeLeadS = ImpactTick / 60.f;
	}
	return OutErrors.Num() == ErrorsBefore;
}

bool BSAnimationData::LoadEnemy(const FString& AnimPath, const FString& DataDir, FName EnemyId, const FClipResolver& Resolver,
	FBSEnemyAnimConfig& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> E = AnimSection(AnimPath, TEXT("enemies"), OutErrors);
	if (!E.IsValid())
	{
		return false;
	}
	AnimJsonNum(E, TEXT("blend_s"), Out.Blend);
	AnimJsonNum(E, TEXT("death_blend_s"), Out.DeathBlend);
	AnimJsonNum(E, TEXT("move_threshold_ms"), Out.MoveThresholdMS);
	AnimJsonRange(E, TEXT("move_rate"), Out.MoveRateMin, Out.MoveRateMax);
	AnimJsonNum(E, TEXT("spawn_desync_s"), Out.SpawnDesyncS);
	const TSharedPtr<FJsonObject> Clips = AnimJsonChild(E, TEXT("clips"));
	const TSharedPtr<FJsonObject> TypeClips = AnimJsonChild(AnimJsonChild(AnimJsonChild(E, TEXT("types")), *EnemyId.ToString()), TEXT("clips"));
	for (int32 I = 0; I < static_cast<int32>(EBSEnemyAnim::Count); ++I)
	{
		const EBSEnemyAnim Anim = static_cast<EBSEnemyAnim>(I);
		const FString Key(ANSI_TO_TCHAR(BSEnemyAnim::Key(Anim)));
		FString Asset = Key;
		if (Clips.IsValid())
		{
			Clips->TryGetStringField(Key, Asset);
		}
		if (TypeClips.IsValid())
		{
			TypeClips->TryGetStringField(Key, Asset);
		}
		Out.Clips[I] = AnimResolve(Resolver, Asset, Anim == EBSEnemyAnim::Idle || Anim == EBSEnemyAnim::Move);
	}
	AnimReadFeedback(FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("feedback.json"), OutErrors), EnemyId, Out.Variety, Out.Weight);
	return OutErrors.Num() == ErrorsBefore;
}

bool BSAnimationData::LoadBoss(const FString& AnimPath, const FString& DataDir, FName BossId, const TArray<FName>& Attacks,
	const FClipResolver& Resolver, FBSBossAnimConfig& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const TSharedPtr<FJsonObject> B = AnimSection(AnimPath, TEXT("bosses"), OutErrors);
	if (!B.IsValid())
	{
		return false;
	}
	Out.BossId = BossId.ToString();
	AnimJsonNum(B, TEXT("blend_s"), Out.Blend);
	AnimJsonNum(B, TEXT("move_threshold_ms"), Out.MoveThresholdMS);
	AnimJsonNum(B, TEXT("hit_cooldown_s"), Out.HitCooldownS);
	TArray<FString> Loops = AnimJsonStrings(B, TEXT("loops"));
	TArray<FString> Names = AnimJsonStrings(B, TEXT("clips"));
	for (const FName& Attack : Attacks)
	{
		Names.Add(TEXT("windup_") + Attack.ToString());
		Names.Add(TEXT("attack_") + Attack.ToString());
	}

	// bosses.json > <id> : intro_time, model > clip_alias, loops, step_interval
	const TSharedPtr<FJsonObject> Bosses = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("bosses.json"), OutErrors);
	const TSharedPtr<FJsonObject> Boss = AnimJsonChild(Bosses, *BossId.ToString());
	AnimJsonNum(Boss, TEXT("intro_time"), Out.IntroTimeS);
	const TSharedPtr<FJsonObject> Model = AnimJsonChild(Boss, TEXT("model"));
	AnimJsonNum(Model, TEXT("step_interval"), Out.StepIntervalS);
	Loops.Append(AnimJsonStrings(Model, TEXT("loops")));
	const TSharedPtr<FJsonObject> Alias = AnimJsonChild(Model, TEXT("clip_alias"));
	for (const FString& Name : Names)
	{
		FString Asset = Name;
		if (Alias.IsValid() && !Name.StartsWith(TEXT("_")))
		{
			Alias->TryGetStringField(Name, Asset);
		}
		// Un clip prêté boucle comme le clip voulu (boss_model.gd > add_clip_aliases copie le clip sous ce nom)
		const FBSAnimClip Clip = AnimResolve(Resolver, Asset, Loops.Contains(Name));
		if (Clip.IsValid())
		{
			Out.Set(Name, Clip);
		}
	}
	if (!Out.Find(TEXT("idle")))
	{
		OutErrors.Add(FString::Printf(TEXT("bosses : clip « idle » introuvable dans le modèle de %s"), *BossId.ToString()));
	}
	return OutErrors.Num() == ErrorsBefore;
}
