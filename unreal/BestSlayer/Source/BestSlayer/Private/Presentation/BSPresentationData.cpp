#include "Presentation/BSPresentationData.h"

#include "BestSlayer.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGamePaths.h"
#include "Dom/JsonObject.h"
#include "HAL/IConsoleManager.h"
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

namespace
{
	TAutoConsoleVariable<int32> CVarBSAnimPack(TEXT("bs.Anim.Pack"),
		1,
		TEXT("1 (défaut) : les gestes du pack passent devant ceux du modèle (presentation.json > clip_pack). 0 : gestes du modèle. Pris en compte à l'apparition."),
		ECVF_Default);
}

FString FBSModelEntry::PackObjectPath(const FString& Clip) const
{
	if (PackPath.IsEmpty() || CVarBSAnimPack.GetValueOnAnyThread() <= 0) { return FString(); }
	return FString::Printf(TEXT("/Game/BestSlayer/%s/%s.%s"), *PackPath, *Clip, *Clip);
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
			if (const TSharedPtr<FJsonObject> Pack = Child(*Obj, TEXT("clip_pack")))
			{
				Str(Pack, TEXT("path"), E.PackPath);
				Str(Pack, TEXT("sidecar"), E.PackSidecar);
				if (const TSharedPtr<FJsonObject> Pose = Child(Pack, TEXT("charge_pose")))
				{
					Num(Pose, TEXT("release_lead_s"), E.PackReleaseLeadS);
					Num(Pose, TEXT("release_blend_s"), E.PackReleaseBlendS);
				}
				if (const TSharedPtr<FJsonObject> Slashes = Child(Pack, TEXT("slashes")))
				{
					for (const auto& Cut : Slashes->Values)
					{
						const TArray<TSharedPtr<FJsonValue>>* Swing = nullptr;
						if (Cut.Value.IsValid() && Cut.Value->TryGetArray(Swing) && Swing->Num() == 2)
						{
							E.PackSlashes.Add(FString(Cut.Key), FVector2D((*Swing)[0]->AsNumber(), (*Swing)[1]->AsNumber()));
						}
					}
				}
			}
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
		FBSBossFraming& R = Out.BossFraming;
		Num(B, TEXT("extra_distance_m"), R.ExtraArmM);
		Num(B, TEXT("drop_m"), R.DropM);
		Num(B, TEXT("floor_m"), R.FloorM);
		Num(B, TEXT("fov_add_deg"), R.FovAddDeg);
		Num(B, TEXT("fov_ceiling_deg"), R.FovCeilingDeg);
		Num(B, TEXT("top_screen"), R.TopScreen);
		Num(B, TEXT("side_screen"), R.SideScreen);
		Num(B, TEXT("hero_screen"), R.HeroScreen);
		Num(B, TEXT("hero_keep_m"), R.HeroKeepM);
		Num(B, TEXT("head_screen"), R.HeadScreen);
		Num(B, TEXT("peak_share"), R.PeakShare);
		Num(B, TEXT("hero_last_keep_m"), R.HeroLastKeepM);
		Num(B, TEXT("max_tilt_deg"), R.MaxTiltDeg);
		if (const TSharedPtr<FJsonObject> Corner = Child(B, TEXT("corner")))
		{
			Num(Corner, TEXT("max_tilt_deg"), R.CornerTiltDeg);
			Num(Corner, TEXT("fov_add_deg"), R.CornerFovAddDeg);
			Num(Corner, TEXT("fov_ceiling_deg"), R.CornerCeilingDeg);
			Num(Corner, TEXT("drop_m"), R.CornerDropM);
			Num(Corner, TEXT("shoulder"), R.CornerShoulder);
			Num(Corner, TEXT("hold_s"), Out.BossPace.CornerHoldS);
			Num(Corner, TEXT("back_m_s"), Out.BossPace.CornerBackMS);
			Num(Corner, TEXT("tall_from_m"), R.TallFromM);
			Num(Corner, TEXT("tall_full_m"), R.TallFullM);
			Num(Corner, TEXT("free_from_m"), R.CornerFromM);
			Num(Corner, TEXT("free_full_m"), R.CornerFullM);
		}
		Num(B, TEXT("rest_pitch_deg"), R.RestPitchDeg);
		Num(B, TEXT("look_free_deg"), R.LookFreeDeg);
		Num(B, TEXT("look_share"), R.LookShare);
		Num(B, TEXT("aside_near_deg"), R.AsideNearDeg);
		Num(B, TEXT("aside_far_deg"), R.AsideFarDeg);
		Num(B, TEXT("tilt_k"), Out.BossPace.K);
		Num(B, TEXT("max_tilt_deg_s"), Out.BossPace.MaxTiltDegS);
		Num(B, TEXT("max_arm_m_s"), Out.BossPace.MaxArmMS);
		Num(B, TEXT("max_fov_deg_s"), Out.BossPace.MaxFovDegS);
		Num(B, TEXT("hold_s"), Out.BossPace.HoldS);
		Num(B, TEXT("fall_m_s"), Out.BossPace.FallMS);
		Num(B, TEXT("bone_pad_m"), Out.BossBonePadM);
		if (const TSharedPtr<FJsonObject> Bones = Child(B, TEXT("bones")))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Bones->Values)
			{
				const TArray<TSharedPtr<FJsonValue>>* Names = nullptr;
				if (!Pair.Value.IsValid() || !Pair.Value->TryGetArray(Names) || !Names) { continue; }
				TArray<FName>& List = Out.BossBones.FindOrAdd(FName(*Pair.Key));
				for (const TSharedPtr<FJsonValue>& Name : *Names) { List.Add(FName(*Name->AsString())); }
			}
		}
	}
	if (const TSharedPtr<FJsonObject> A = Child(Root, TEXT("camera_arm")))
	{
		float Count = 0.f;
		Num(A, TEXT("whiskers"), Count);
		Out.CameraArm.Whiskers = FMath::Clamp(FMath::RoundToInt(Count), 0, 4);
		Num(A, TEXT("step_deg"), Out.CameraArm.StepDeg);
		Num(A, TEXT("shorten_k"), Out.CameraArm.ShortenK);
		Num(A, TEXT("shorten_m_s"), Out.CameraArm.ShortenMS);
		Num(A, TEXT("extend_k"), Out.CameraArm.ExtendK);
		Num(A, TEXT("extend_m_s"), Out.CameraArm.ExtendMS);
		Num(A, TEXT("hold_s"), Out.CameraArm.HoldS);
		if (const TSharedPtr<FJsonObject> Air = Child(A, TEXT("room")))
		{
			Num(Air, TEXT("side_m"), Out.CameraRoom.SideM);
			Num(Air, TEXT("max_shift_m"), Out.CameraRoom.MaxShiftM);
			Num(Air, TEXT("ahead_m"), Out.CameraRoom.AheadM);
			Num(Air, TEXT("short_m"), Out.CameraRoom.ShortM);
			Num(Air, TEXT("rise_m"), Out.CameraRoom.RiseM);
			Num(Air, TEXT("k"), Out.CameraRoom.K);
			Num(Air, TEXT("max_m_s"), Out.CameraRoom.MaxMS);
		}
		Num(A, TEXT("body_margin_m"), Out.CameraBodyMarginM);
		Num(A, TEXT("boss_flesh_m"), Out.CameraBossFleshM);
		Num(A, TEXT("lens_floor_m"), Out.CameraLensFloorM);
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
