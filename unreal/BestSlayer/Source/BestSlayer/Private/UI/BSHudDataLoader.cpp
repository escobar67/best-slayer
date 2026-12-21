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
	return Parse(Hud, Prog, Out, OutErrors);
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

	FHudReader Announce = H.Child(TEXT("announce"));
	Announce.Num(TEXT("fade_s"), Out.BannerFadeS);
	Announce.Num(TEXT("pop_s"), Out.BannerPopS);
	FHudReader Kinds = Announce.Child(TEXT("kinds"));
	FHudReader WaveKind = Kinds.Child(TEXT("wave"));
	WaveKind.Num(TEXT("seconds"), Out.WaveBannerSeconds);
	FHudReader BossKind = Kinds.Child(TEXT("boss"));
	BossKind.Num(TEXT("seconds"), Out.BossBannerSeconds);

	FHudReader Offer = H.Child(TEXT("offer_screen"));
	Offer.Num(TEXT("fade_out_s"), Out.OfferFadeOutS);
	Offer.Num(TEXT("fade_in_s"), Out.OfferFadeInS);

	FHudReader Forged = H.Child(TEXT("forged_hud"));
	float Vitals[3] = {Out.VitalsLeftPx, Out.VitalsTopPx, Out.VitalsWidthPx};
	Forged.Nums(TEXT("vitals"), 3, Vitals);
	Out.VitalsLeftPx = Vitals[0];
	Out.VitalsTopPx = Vitals[1];
	Out.VitalsWidthPx = Vitals[2];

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

	return H.bOk && Banner.bOk && Announce.bOk && Kinds.bOk && WaveKind.bOk && BossKind.bOk && Offer.bOk && Forged.bOk
		&& P.bOk && Band.bOk;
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
			for (const auto& Pair : (*Stats)->Values)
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
