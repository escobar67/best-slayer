#include "Presentation/BSPresentationData.h"

#include "BestSlayer.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FString FBSModelEntry::MeshObjectPath() const
{
	return FString::Printf(TEXT("/Game/BestSlayer/Models/%s/SK_%s.SK_%s"), *Path, *Tag, *Tag);
}

FString FBSModelEntry::ClipObjectPath(const FString& Clip) const
{
	return FString::Printf(TEXT("/Game/BestSlayer/Models/%s/Animations/%s.%s"), *Path, *Clip, *Clip);
}

FString FBSModelEntry::PartObjectPath(const FString& Part) const
{
	return FString::Printf(TEXT("/Game/BestSlayer/Models/%s/SM_%s.SM_%s"), *Path, *Part, *Part);
}

FString FBSPresentationData::DefaultPath()
{
	return BSGamePaths::Project(TEXT("Data/presentation.json"));
}

namespace
{
	void Num(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float& Out)
	{
		double V = 0.0;
		if (Obj.IsValid() && Obj->TryGetNumberField(Key, V))
		{
			Out = static_cast<float>(V);
		}
	}

	void Str(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FString& Out)
	{
		if (Obj.IsValid())
		{
			Obj->TryGetStringField(Key, Out);
		}
	}

	TSharedPtr<FJsonObject> Child(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		return (Obj.IsValid() && Obj->TryGetObjectField(Key, Found) && Found) ? *Found : nullptr;
	}

	void Strings(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, TArray<FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Obj.IsValid() && Obj->TryGetArrayField(Key, List) && List)
		{
			for (const TSharedPtr<FJsonValue>& V : *List)
			{
				FString S;
				if (V.IsValid() && V->TryGetString(S))
				{
					Out.Add(S);
				}
			}
		}
	}

	void ReadRosterClips(const TSharedPtr<FJsonObject>& Json, FBSRosterClipTable& Out)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Json->Values)
		{
			FString Clip;
			if (!Pair.Key.StartsWith(TEXT("_")) && !Pair.Key.EndsWith(TEXT("_from")) && Pair.Value.IsValid()
				&& Pair.Value->Type == EJson::String && Pair.Value->TryGetString(Clip) && !Clip.IsEmpty())
			{
				Out.Clips.Add(Pair.Key, Clip);
			}
		}
		TArray<FString> Combo;
		Strings(Json, TEXT("combo"), Combo);
		for (int32 I = 0; I < Combo.Num(); ++I)
		{
			Out.Clips.Add(FString::Printf(TEXT("attack_%d"), I + 1), Combo[I]);
		}
		Num(Json, TEXT("run_speed_ref_ms"), Out.RunSpeedRefMS);
		if (const TSharedPtr<FJsonObject> Pose = Child(Json, TEXT("charge_pose")))
		{
			bool bMirror = false;
			Pose->TryGetStringField(TEXT("hand"), Out.ChargeHand);
			Num(Pose, TEXT("release_lead_s"), Out.ReleaseLeadS);
			Num(Pose, TEXT("release_blend_s"), Out.ReleaseBlendS);
			if (Pose->TryGetBoolField(TEXT("mirror_arms"), bMirror) && bMirror)
			{
				Out.MirrorArmsClip = Out.Clips.FindRef(TEXT("charge"));
			}
		}
		if (const TSharedPtr<FJsonObject> Hold = Child(Json, TEXT("hold_s")))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Hold->Values)
			{
				double Seconds = 0.0;
				if (!Pair.Key.StartsWith(TEXT("_")) && Pair.Value.IsValid() && Pair.Value->TryGetNumber(Seconds))
				{
					Out.Holds.Add(Pair.Key, static_cast<float>(Seconds));
				}
			}
		}
	}

	void Point(const TSharedPtr<FJsonObject>& Json, const TCHAR* Key, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (Json.IsValid() && Json->TryGetArrayField(Key, Values) && Values && Values->Num() == 3)
		{
			Out = FVector((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber(), (*Values)[2]->AsNumber());
		}
	}

	TSharedPtr<FJsonObject> ReadJson(const FString& Path)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			return nullptr;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Root) ? Root : nullptr;
	}
}

bool FBSPresentationData::Load(const FString& Path, FBSPresentationData& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Root = ReadJson(Path);
	if (!Root.IsValid())
	{
		OutErrors.Add(FString::Printf(TEXT("presentation.json illisible : %s"), *Path));
		return false;
	}
	Num(Root, TEXT("mesh_yaw_deg"), Out.MeshYawDeg);
	Num(Root, TEXT("blend_s"), Out.BlendS);
	Num(Root, TEXT("enemy_move_threshold_ms"), Out.EnemyMoveThresholdMS);
	Num(Root, TEXT("boss_move_threshold_ms"), Out.BossMoveThresholdMS);
	Num(Root, TEXT("hero_move_threshold_ms"), Out.HeroMoveThresholdMS);
	Num(Root, TEXT("boss_hit_cooldown_s"), Out.BossHitCooldownS);
	Num(Root, TEXT("run_speed_ref_ms"), Out.RunSpeedRefMS);
	Num(Root, TEXT("hero_hide_distance_m"), Out.HeroHideDistanceM);

	if (const TSharedPtr<FJsonObject> ModelsJson = Child(Root, TEXT("models")))
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : ModelsJson->Values)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetObject(Obj) || !Obj)
			{
				continue;
			}
			FBSModelEntry E;
			Str(*Obj, TEXT("path"), E.Path);
			Str(*Obj, TEXT("tag"), E.Tag);
			Num(*Obj, TEXT("scale"), E.Scale);
			Str(*Obj, TEXT("scale_from"), E.ScaleFrom);
			Str(*Obj, TEXT("clips_sidecar"), E.ClipsSidecar);
			if (const TSharedPtr<FJsonObject> Body = Child(*Obj, TEXT("body")))
			{
				Num(Body, TEXT("radius"), E.RadiusM);
				Num(Body, TEXT("height"), E.HeightM);
			}
			Strings(*Obj, TEXT("parts"), E.Parts);
			if (const TSharedPtr<FJsonObject> Weapon = Child(*Obj, TEXT("weapon")))
			{
				Str(Weapon, TEXT("bone"), E.WeaponBone);
				Point(Weapon, TEXT("guard_m"), E.WeaponGuardM);
				Point(Weapon, TEXT("tip_m"), E.WeaponTipM);
			}
			if (const TSharedPtr<FJsonObject> Roster = Child(*Obj, TEXT("hero_clips")))
			{
				ReadRosterClips(Roster, E.Roster);
			}
			if (const TSharedPtr<FJsonObject> PropsJson = Child(*Obj, TEXT("props")))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& P : PropsJson->Values)
				{
					FString Id;
					if (!P.Key.StartsWith(TEXT("_")) && P.Value.IsValid() && P.Value->TryGetString(Id))
					{
						E.Props.Add(P.Key, FName(*Id));
					}
				}
			}
			if (const TSharedPtr<FJsonObject> Alias = Child(*Obj, TEXT("clip_alias")))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& A : Alias->Values)
				{
					FString To;
					if (!A.Key.StartsWith(TEXT("_")) && A.Value.IsValid() && A.Value->TryGetString(To))
					{
						E.ClipAlias.Add(A.Key, To);
					}
				}
			}
			if (E.Path.IsEmpty() || E.Tag.IsEmpty())
			{
				OutErrors.Add(FString::Printf(TEXT("presentation.json > models > %s : path ou tag manquant"), *Pair.Key));
				continue;
			}
			Out.Models.Add(FName(*Pair.Key), E);
		}
	}

	if (const TSharedPtr<FJsonObject> B = Child(Root, TEXT("boss_close")))
	{
		Num(B, TEXT("extra_distance_m"), Out.BossCloseExtraDistanceM);
		Num(B, TEXT("top_screen"), Out.BossFraming.TopScreen);
		Num(B, TEXT("hero_screen"), Out.BossFraming.HeroScreen);
		Num(B, TEXT("hero_keep_m"), Out.BossFraming.HeroKeepM);
		Num(B, TEXT("max_tilt_deg"), Out.BossFraming.MaxTiltDeg);
		Num(B, TEXT("tilt_k"), Out.BossTiltK);
		Num(B, TEXT("near_m"), Out.BossCloseNearM);
		Num(B, TEXT("far_m"), Out.BossCloseFarM);
	}
	if (const TSharedPtr<FJsonObject> F = Child(Root, TEXT("character_fill")))
	{
		Num(F, TEXT("lux"), Out.CharacterFillLux);
		Num(F, TEXT("pitch_deg"), Out.CharacterFillPitchDeg);
		Str(F, TEXT("color"), Out.CharacterFillColor);
	}

	if (const TSharedPtr<FJsonObject> X = Child(Root, TEXT("combat_fx")))
	{
		Str(X, TEXT("material"), Out.FxMaterial);
		Num(X, TEXT("gain"), Out.FxGain);
		Num(X, TEXT("light_candela"), Out.FxLightCandela);
	}

	if (const TSharedPtr<FJsonObject> H = Child(Root, TEXT("hero_clips")))
	{
		FBSHeroClips& C = Out.Hero;
		Str(H, TEXT("idle"), C.Idle);
		Str(H, TEXT("run"), C.Run);
		Str(H, TEXT("air"), C.Air);
		Str(H, TEXT("jump"), C.Jump);
		Str(H, TEXT("land"), C.Land);
		Str(H, TEXT("dash"), C.Dash);
		Str(H, TEXT("dash_attack"), C.DashAttack);
		Str(H, TEXT("plunge"), C.Plunge);
		Str(H, TEXT("plunge_land"), C.PlungeLand);
		Str(H, TEXT("hit"), C.Hit);
		Str(H, TEXT("death"), C.Death);
		Strings(H, TEXT("combo"), C.Combo);
		if (const TSharedPtr<FJsonObject> Hold = Child(H, TEXT("hold_s")))
		{
			Num(Hold, TEXT("dash"), C.HoldDash);
			Num(Hold, TEXT("hit"), C.HoldHit);
			Num(Hold, TEXT("land"), C.HoldLand);
		}
	}

	if (const TSharedPtr<FJsonObject> Cam = Child(Root, TEXT("camera")))
	{
		Num(Cam, TEXT("vertical_fov_deg"), Out.VerticalFovDeg);
		Num(Cam, TEXT("mouse_rad_per_px"), Out.MouseRadPerPx);
		Num(Cam, TEXT("gamepad_rad_s"), Out.GamepadRadS);
		Num(Cam, TEXT("pitch_min_deg"), Out.PitchMinDeg);
		Num(Cam, TEXT("pitch_max_deg"), Out.PitchMaxDeg);
	}
	if (const TSharedPtr<FJsonObject> Decals = Child(Root, TEXT("decals")))
	{
		Str(Decals, TEXT("zone_material"), Out.ZoneMaterial);
		Str(Decals, TEXT("telegraph_overlay"), Out.TelegraphOverlay);
		Num(Decals, TEXT("depth_m"), Out.DecalDepthM);
	}
	if (const TSharedPtr<FJsonObject> Warm = Child(Root, TEXT("warmup")))
	{
		FBSWarmupList& W = Out.Warmup;
		Strings(Warm, TEXT("decals"), W.Decals);
		Strings(Warm, TEXT("surfaces"), W.Surfaces);
		Strings(Warm, TEXT("overlays"), W.Overlays);
		Strings(Warm, TEXT("skins"), W.Skins);
		Strings(Warm, TEXT("screens"), W.Screens);
		TArray<FString> Ids;
		Strings(Warm, TEXT("models"), Ids);
		for (const FString& Id : Ids)
		{
			W.SkinnedModels.Add(FName(*Id));
		}
		float Frames = 0.f;
		Num(Warm, TEXT("seen_s"), W.SeenS);
		Num(Warm, TEXT("seen_frames"), Frames);
		Num(Warm, TEXT("size_cm"), W.SizeCm);
		Num(Warm, TEXT("distance_cm"), W.DistanceCm);
		W.SeenFrames = FMath::RoundToInt(Frames);
	}
	Out.bLoaded = true;
	return true;
}

const FBSPresentationData& FBSPresentationData::Get()
{
	static FBSPresentationData Data;
	static bool bTried = false;
	if (!bTried)
	{
		bTried = true;
		TArray<FString> Errors;
		Load(DefaultPath(), Data, Errors);
		for (const FString& E : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("%s"), *E);
		}
	}
	return Data;
}

void BSPresentation::ApplyBody(UCapsuleComponent* Capsule, FName ModelId)
{
	const FBSModelEntry* Model = FBSPresentationData::Get().FindModel(ModelId);
	if (!Capsule || !Model)
	{
		return;
	}
	const float Radius = Model->RadiusM * 100.f;
	const float HalfHeight = FMath::Max(Model->HeightM * 50.f, Radius);
	Capsule->InitCapsuleSize(Radius, HalfHeight);
}

namespace BSPresentationSidecar
{
	TMap<FString, float> ReadClipImpacts(const FString& SidecarRelativePath)
	{
		TMap<FString, float> Impacts;
		const TSharedPtr<FJsonObject> Root = ReadJson(BSGamePaths::Project(SidecarRelativePath));
		if (const TSharedPtr<FJsonObject> Clips = Child(Root, TEXT("clips")))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Clips->Values)
			{
				const TSharedPtr<FJsonObject>* Clip = nullptr;
				if (Pair.Value.IsValid() && Pair.Value->TryGetObject(Clip) && Clip)
				{
					float Impact = -1.f;
					Num(Child(*Clip, TEXT("meta")), TEXT("impact"), Impact);
					if (Impact >= 0.f)
					{
						Impacts.Add(Pair.Key, Impact);
					}
				}
			}
		}
		return Impacts;
	}

	TSet<FString> ReadClipLoops(const FString& SidecarRelativePath)
	{
		TSet<FString> Loops;
		const TSharedPtr<FJsonObject> Root = ReadJson(BSGamePaths::Project(SidecarRelativePath));
		if (const TSharedPtr<FJsonObject> Clips = Child(Root, TEXT("clips")))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Clips->Values)
			{
				const TSharedPtr<FJsonObject>* Clip = nullptr;
				bool bLoop = false;
				if (Pair.Value.IsValid() && Pair.Value->TryGetObject(Clip) && Clip && (*Clip)->TryGetBoolField(TEXT("loop"), bLoop) && bLoop)
				{
					Loops.Add(Pair.Key);
				}
			}
		}
		return Loops;
	}
}

TMap<FString, float> BSPresentation::LoadClipImpacts(const FString& SidecarRelativePath)
{
	if (SidecarRelativePath.IsEmpty()) { return {}; }
	// Demandé à chaque apparition d'un corps : le fichier n'est lu qu'une fois par lancement
	static TMap<FString, TMap<FString, float>> Known;
	if (const TMap<FString, float>* Kept = Known.Find(SidecarRelativePath)) { return *Kept; }
	return Known.Add(SidecarRelativePath, BSPresentationSidecar::ReadClipImpacts(SidecarRelativePath));
}

TSet<FString> BSPresentation::LoadClipLoops(const FString& SidecarRelativePath)
{
	if (SidecarRelativePath.IsEmpty()) { return {}; }
	static TMap<FString, TSet<FString>> Known;
	if (const TSet<FString>* Kept = Known.Find(SidecarRelativePath)) { return *Kept; }
	return Known.Add(SidecarRelativePath, BSPresentationSidecar::ReadClipLoops(SidecarRelativePath));
}
