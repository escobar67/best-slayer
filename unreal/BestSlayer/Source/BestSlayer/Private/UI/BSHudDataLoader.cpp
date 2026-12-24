#include "UI/BSHudDataLoader.h"

#include "Data/BSGameDataLoader.h"
#include "Dom/JsonObject.h"
#include "Misc/Paths.h"

namespace
{
	/** Lecteur d'un objet JSON : chaque clé obligatoire absente ajoute une erreur « fichier > chemin : clé ». */
	struct FHudReader
	{
		TSharedPtr<FJsonObject> Obj;
		FString Where;
		TArray<FString>* Errors;
		bool bOk = true;

		FHudReader Child(const TCHAR* Key)
		{
			const TSharedPtr<FJsonObject>* Found = nullptr;
			FHudReader Out{nullptr, Where + TEXT(" > ") + Key, Errors};
			if (Obj.IsValid() && Obj->TryGetObjectField(Key, Found) && Found != nullptr && Found->IsValid())
			{
				Out.Obj = *Found;
			}
			else
			{
				Errors->Add(FString::Printf(TEXT("%s : objet « %s » absent"), *Where, Key));
				bOk = false;
				Out.bOk = false;
			}
			return Out;
		}

		void Num(const TCHAR* Key, float& Out)
		{
			double V = 0.0;
			if (Obj.IsValid() && Obj->TryGetNumberField(Key, V))
			{
				Out = static_cast<float>(V);
				return;
			}
			Errors->Add(FString::Printf(TEXT("%s : nombre « %s » absent"), *Where, Key));
			bOk = false;
		}

		void Int(const TCHAR* Key, int32& Out)
		{
			float V = 0.f;
			Num(Key, V);
			Out = FMath::RoundToInt(V);
		}

		/** Tableau de nombres de taille exacte Count. */
		void Nums(const TCHAR* Key, int32 Count, float* Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr != nullptr && Arr->Num() == Count)
			{
				for (int32 I = 0; I < Count; ++I)
				{
					Out[I] = static_cast<float>((*Arr)[I]->AsNumber());
				}
				return;
			}
			Errors->Add(FString::Printf(TEXT("%s : tableau de %d nombres « %s » absent"), *Where, Count, Key));
			bOk = false;
		}
	};
}

bool FBSHudDataLoader::Load(const FString& DataDir, FBSHudTuning& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Hud = FBSGameDataLoader::ReadJsonFile(FPaths::Combine(DataDir, TEXT("hud.json")), OutErrors);
	const TSharedPtr<FJsonObject> Prog = FBSGameDataLoader::ReadJsonFile(FPaths::Combine(DataDir, TEXT("progression.json")), OutErrors);
	if (!Hud.IsValid() || !Prog.IsValid())
	{
		return false;
	}
	if (!Parse(Hud, Prog, Out, OutErrors))
	{
		return false;
	}
	const TSharedPtr<FJsonObject> Feedback = FBSGameDataLoader::ReadJsonFile(FPaths::Combine(DataDir, TEXT("feedback.json")), OutErrors);
	return Feedback.IsValid() && ParseFeedback(Feedback, Out, OutErrors);
}

bool FBSHudDataLoader::ParseFeedback(const TSharedPtr<FJsonObject>& Feedback, FBSHudTuning& Out, TArray<FString>& OutErrors)
{
	FHudReader F{Feedback, TEXT("feedback.json"), &OutErrors};
	FHudReader Show = F.Child(TEXT("boss_show"));
	Show.Num(TEXT("phase_card_seconds"), Out.PhaseCardSeconds);
	FHudReader Arrival = F.Child(TEXT("boss_arrival"));
	Arrival.Num(TEXT("reveal_share"), Out.BossRevealShare);
	return F.bOk && Show.bOk && Arrival.bOk;
}

bool FBSHudDataLoader::Parse(const TSharedPtr<FJsonObject>& Hud, const TSharedPtr<FJsonObject>& Progression,
	FBSHudTuning& Out, TArray<FString>& OutErrors)
{
	FHudReader H{Hud, TEXT("hud.json"), &OutErrors};
	H.Num(TEXT("low_health_threshold"), Out.LowHealth);
	H.Num(TEXT("mid_health_threshold"), Out.MidHealth);
	H.Num(TEXT("damage_trail_hold"), Out.TrailHold);
	H.Num(TEXT("damage_trail_fade"), Out.TrailFade);
	H.Num(TEXT("low_health_pulse_period"), Out.PulsePeriod);
	H.Num(TEXT("low_health_pulse_min"), Out.PulseMin);
	H.Num(TEXT("low_health_pulse_max"), Out.PulseMax);
	H.Num(TEXT("ready_flash_time"), Out.ReadyFlash);
	H.Num(TEXT("hud_scale_default"), Out.HudScaleDefault);
	H.Num(TEXT("hud_scale_min"), Out.HudScaleMin);
	H.Num(TEXT("hud_scale_max"), Out.HudScaleMax);
	H.Num(TEXT("hud_opacity_default"), Out.HudOpacityDefault);
	H.Num(TEXT("hud_opacity_min"), Out.HudOpacityMin);
	H.Num(TEXT("hud_opacity_max"), Out.HudOpacityMax);

	FHudReader Banner = H.Child(TEXT("banner"));
	Banner.Num(TEXT("top_px"), Out.BannerTopPx);
	Banner.Num(TEXT("title_px"), Out.BannerTitlePx);
	Banner.Num(TEXT("sub_px"), Out.BannerSubPx);
	Banner.Num(TEXT("pop_scale"), Out.BannerPopScale);
	Banner.Num(TEXT("pad_px"), Out.BannerPadPx);

	FHudReader Announce = H.Child(TEXT("announce"));
	Announce.Num(TEXT("fade_s"), Out.BannerFadeS);
	Announce.Num(TEXT("pop_s"), Out.BannerPopS);
	Announce.Num(TEXT("boss_top_px"), Out.BannerBossTopPx);
	FHudReader Kinds = Announce.Child(TEXT("kinds"));
	FHudReader WaveKind = Kinds.Child(TEXT("wave"));
	WaveKind.Num(TEXT("seconds"), Out.WaveBannerSeconds);
	FHudReader BossKind = Kinds.Child(TEXT("boss"));
	BossKind.Num(TEXT("seconds"), Out.BossBannerSeconds);

	FHudReader Offer = H.Child(TEXT("offer_screen"));
	Offer.Num(TEXT("fade_out_s"), Out.OfferFadeOutS);
	Offer.Num(TEXT("fade_in_s"), Out.OfferFadeInS);

	FHudReader Ko = H.Child(TEXT("ko_skill_bar"));
	Ko.Num(TEXT("fade_out_s"), Out.KoFadeOutS);
	Ko.Num(TEXT("fade_in_s"), Out.KoFadeInS);

	FHudReader Forged = H.Child(TEXT("forged_hud"));
	float Vitals[3] = {Out.VitalsLeftPx, Out.VitalsTopPx, Out.VitalsWidthPx};
	Forged.Nums(TEXT("vitals"), 3, Vitals);
	Out.VitalsLeftPx = Vitals[0];
	Out.VitalsTopPx = Vitals[1];
	Out.VitalsWidthPx = Vitals[2];
	Forged.Num(TEXT("ability_px"), Out.AbilityPx);
	Forged.Num(TEXT("ability_right_px"), Out.AbilityRightPx);
	Forged.Num(TEXT("ability_bottom_px"), Out.AbilityBottomPx);

	FHudReader Boss = H.Child(TEXT("boss_bar"));
	Boss.Num(TEXT("width_px"), Out.BossBarWidthPx);
	Boss.Num(TEXT("height_px"), Out.BossBarHeightPx);
	Boss.Num(TEXT("fill_share"), Out.BossFillShare);
	Boss.Num(TEXT("trail_hold"), Out.BossTrailHold);
	Boss.Num(TEXT("trail_speed"), Out.BossTrailSpeed);
	Boss.Num(TEXT("hit_flash_s"), Out.BossHitFlashS);
	Boss.Num(TEXT("marker_burst_s"), Out.BossMarkerBurstS);
	Boss.Num(TEXT("low_ratio"), Out.BossLowRatio);
	Boss.Num(TEXT("low_pulse_hz"), Out.BossLowPulseHz);
	Boss.Num(TEXT("guard_hatch_px"), Out.BossGuardHatchPx);
	Boss.Num(TEXT("guard_fade_s"), Out.BossGuardFadeS);
	Boss.Num(TEXT("guard_open_flash_s"), Out.BossGuardOpenS);

	FHudReader Stagger = H.Child(TEXT("boss_stagger"));
	Stagger.Num(TEXT("width_px"), Out.StaggerWidthPx);
	Stagger.Num(TEXT("height_px"), Out.StaggerHeightPx);
	Stagger.Num(TEXT("label_px"), Out.StaggerLabelPx);

	FHudReader Ability = H.Child(TEXT("ability_icon"));
	Ability.Num(TEXT("seconds_min_s"), Out.AbilitySecondsMin);
	Ability.Num(TEXT("seconds_px"), Out.AbilitySecondsPx);

	FHudReader P{Progression, TEXT("progression.json"), &OutErrors};
	P.Num(TEXT("offer_lock_min"), Out.OfferLockMin);
	P.Num(TEXT("offer_lock_quiet"), Out.OfferLockQuiet);
	P.Num(TEXT("offer_lock_max"), Out.OfferLockMax);
	P.Int(TEXT("rerolls_per_game"), Out.RerollsPerGame);
	FHudReader Band = P.Child(TEXT("offer_band"));
	Band.Num(TEXT("stick_deadzone"), Out.StickDeadzone);
	Band.Num(TEXT("stick_rearm"), Out.StickRearm);
	Band.Num(TEXT("stick_repeat_delay"), Out.StickRepeatDelay);
	Band.Num(TEXT("stick_repeat_every"), Out.StickRepeatEvery);

	return H.bOk && Banner.bOk && Announce.bOk && Kinds.bOk && WaveKind.bOk && BossKind.bOk && Offer.bOk && Forged.bOk && Boss.bOk
		&& Stagger.bOk && Ability.bOk && P.bOk && Band.bOk;
}

void FBSHudDataLoader::AppendTokens(const FString& Key, TArray<FString>& Out)
{
	TArray<FString> Parts;
	Key.ToLower().ParseIntoArray(Parts, TEXT("_"), true);
	for (const FString& Part : Parts)
	{
		Out.Add(Part);
	}
}

bool FBSHudDataLoader::LoadCards(const FString& DataDir, TArray<FBSOfferCard>& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Loot = FBSGameDataLoader::ReadJsonFile(FPaths::Combine(DataDir, TEXT("loot_items.json")), OutErrors);
	return Loot.IsValid() && ParseCards(Loot, Out, OutErrors);
}

bool FBSHudDataLoader::ParseCards(const TSharedPtr<FJsonObject>& LootItems, TArray<FBSOfferCard>& Out, TArray<FString>& OutErrors)
{
	const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
	if (!LootItems.IsValid() || !LootItems->TryGetArrayField(TEXT("items"), Items) || Items == nullptr)
	{
		OutErrors.Add(TEXT("loot_items.json : tableau « items » absent"));
		return false;
	}
	Out.Reset();
	bool bOk = true;
	for (const TSharedPtr<FJsonValue>& Value : *Items)
	{
		const TSharedPtr<FJsonObject> Item = Value.IsValid() ? Value->AsObject() : nullptr;
		FBSOfferCard Card;
		if (!Item.IsValid() || !Item->TryGetStringField(TEXT("id"), Card.Id))
		{
			OutErrors.Add(TEXT("loot_items.json > items : objet sans « id »"));
			bOk = false;
			continue;
		}
		if (!Item->TryGetStringField(TEXT("name"), Card.Name))
		{
			OutErrors.Add(FString::Printf(TEXT("loot_items.json > items > %s : « name » absent"), *Card.Id));
			bOk = false;
		}
		FString Rarity;
		Item->TryGetStringField(TEXT("rarity"), Rarity);
		Card.Rarity = BSOfferMath::RarityFromId(Rarity);
		FString Description;
		Item->TryGetStringField(TEXT("description"), Description);
		TArray<FString> Lines;
		Description.ParseIntoArrayLines(Lines, true);
		for (const FString& Line : Lines)
		{
			const FString Trimmed = Line.TrimStartAndEnd();
			if (!Trimmed.IsEmpty())
			{
				Card.EffectLines.Add(Trimmed);
			}
		}
		const TSharedPtr<FJsonObject>* Stats = nullptr;
		if (Item->TryGetObjectField(TEXT("stats"), Stats) && Stats != nullptr && Stats->IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Stats)->Values)
			{
				AppendTokens(Pair.Key, Card.Tokens);
			}
		}
		FString Special;
		if (Item->TryGetStringField(TEXT("special"), Special))
		{
			AppendTokens(Special, Card.Tokens);
		}
		FString Hero;
		Card.bHeroAugment = Item->TryGetStringField(TEXT("hero"), Hero) && !Hero.IsEmpty();
		Item->TryGetStringField(TEXT("kit"), Card.KitPiece);
		Out.Add(MoveTemp(Card));
	}
	return bOk;
}

namespace
{
	bool ParseRgb(const FString& Hex, FBSRgb& Out)
	{
		const FColor C = FColor::FromHex(Hex);
		const FString Clean = Hex.Replace(TEXT("#"), TEXT(""));
		if (Clean.Len() != 6)
		{
			return false;
		}
		Out = FBSRgb{C.R / 255.f, C.G / 255.f, C.B / 255.f};
		return true;
	}
}

bool FBSHudDataLoader::LoadPalette(const FString& DataDir, FBSDangerPalette& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Feedback = FBSGameDataLoader::ReadJsonFile(FPaths::Combine(DataDir, TEXT("feedback.json")), OutErrors);
	if (!Feedback.IsValid())
	{
		return false;
	}
	FHudReader F{Feedback, TEXT("feedback.json"), &OutErrors};
	FHudReader Cb = F.Child(TEXT("colorblind"));
	Cb.Num(TEXT("match_tolerance"), Out.Tolerance);
	static const TCHAR* Roles[FBSDangerPalette::RoleCount] = {TEXT("melee"), TEXT("ranged"), TEXT("fire"), TEXT("lightning"), TEXT("rift")};
	static const TCHAR* ModeKeys[3] = {TEXT("protanopia"), TEXT("deuteranopia"), TEXT("tritanopia")};
	auto ReadRoles = [&](FHudReader& R, FBSRgb* Dest)
	{
		for (int32 I = 0; I < FBSDangerPalette::RoleCount; ++I)
		{
			FString Hex;
			if (!R.Obj.IsValid() || !R.Obj->TryGetStringField(Roles[I], Hex) || !ParseRgb(Hex, Dest[I]))
			{
				OutErrors.Add(FString::Printf(TEXT("%s : couleur « %s » absente"), *R.Where, Roles[I]));
				R.bOk = false;
			}
		}
	};
	FHudReader Base = Cb.Child(TEXT("base"));
	ReadRoles(Base, Out.Base);
	FHudReader Palettes = Cb.Child(TEXT("palettes"));
	bool bModes = true;
	for (int32 K = 0; K < 3; ++K)
	{
		FHudReader M = Palettes.Child(ModeKeys[K]);
		ReadRoles(M, Out.Modes[K]);
		bModes &= M.bOk;
	}
	return F.bOk && Cb.bOk && Base.bOk && Palettes.bOk && bModes;
}

