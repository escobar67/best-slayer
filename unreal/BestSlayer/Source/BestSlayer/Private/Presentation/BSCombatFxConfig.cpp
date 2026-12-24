// Lecture des réglages des effets de coup (moteur seulement ; la simulation, BSCombatFxSim.cpp, est testée au cloud).
#include "Presentation/BSCombatFxSim.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace BSCombatFxJson
{
	TSharedPtr<FJsonObject> Sub(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		return (Obj.IsValid() && Obj->TryGetObjectField(Key, Found) && Found) ? *Found : nullptr;
	}

	void Read(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float& Out)
	{
		double V = 0.0;
		if (Obj.IsValid() && Obj->TryGetNumberField(Key, V))
		{
			Out = static_cast<float>(V);
		}
	}

	void ReadInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, int32& Out)
	{
		float V = static_cast<float>(Out);
		Read(Obj, Key, V);
		Out = FMath::RoundToInt(V);
	}

	void ReadColor(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FLinearColor& Out)
	{
		FString Hex;
		if (Obj.IsValid() && Obj->TryGetStringField(Key, Hex))
		{
			Out = FLinearColor(FColor::FromHex(Hex));
		}
	}

	void ReadTier(const TSharedPtr<FJsonObject>& Aaa, const TCHAR* Key, FBSImpactTier& Out)
	{
		const TSharedPtr<FJsonObject> T = Sub(Aaa, Key);
		Read(T, TEXT("flare"), Out.FlareM);
		Read(T, TEXT("cut"), Out.Cut);
		ReadInt(T, TEXT("sparks"), Out.Sparks);
		Read(T, TEXT("spark_speed"), Out.SparkSpeed);
	}

	void ReadSlash(const TSharedPtr<FJsonObject>& Slash, const TCHAR* Key, FBSSlashLook& Out)
	{
		const TSharedPtr<FJsonObject> S = Sub(Slash, Key);
		Read(S, TEXT("width"), Out.WidthM);
		Read(S, TEXT("life_s"), Out.LifeS);
	}

	TSharedPtr<FJsonObject> ReadRoot(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (FFileHelper::LoadFileToString(Text, *Path))
		{
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
			if (!FJsonSerializer::Deserialize(Reader, Root))
			{
				Root.Reset();
			}
		}
		return Root;
	}
}

bool FBSCombatFxConfig::Load(const FString& DataDirectory, FBSCombatFxConfig& Out)
{
	using namespace BSCombatFxJson;
	const TSharedPtr<FJsonObject> Root = ReadRoot(DataDirectory / TEXT("feedback.json"));
	const TSharedPtr<FJsonObject> Impact = Sub(Root, TEXT("impact"));
	const TSharedPtr<FJsonObject> Aaa = Sub(Impact, TEXT("aaa"));
	if (!Aaa.IsValid())
	{
		return false;
	}
	// Entaille : coups directs lourds seulement (`hit_impact.gd`)
	float DefaultCut = 0.4f;
	Read(Aaa, TEXT("cut"), DefaultCut);
	Out.Heavy.Cut = Out.Crit.Cut = Out.Finisher.Cut = DefaultCut;
	ReadTier(Aaa, TEXT("light"), Out.Light);
	ReadTier(Aaa, TEXT("heavy"), Out.Heavy);
	ReadTier(Aaa, TEXT("crit"), Out.Crit);
	ReadTier(Aaa, TEXT("finisher"), Out.Finisher);
	ReadTier(Aaa, TEXT("area"), Out.Area);
	Read(Aaa, TEXT("flare_white"), Out.FlareWhite);
	Read(Aaa, TEXT("flare_alpha"), Out.FlareAlpha);
	Read(Aaa, TEXT("life_s"), Out.SparkLifeS);
	Read(Sub(Aaa, TEXT("spread_deg")), TEXT("light"), Out.SpreadLightDeg);
	Read(Sub(Aaa, TEXT("spread_deg")), TEXT("heavy"), Out.SpreadHeavyDeg);
	Read(Impact, TEXT("cut_size"), Out.CutSizeM);
	Read(Sub(Impact, TEXT("heavy")), TEXT("life_s"), Out.FlareLifeS);

	float Boost = 1.f, RangeMult = 1.f, LifeMult = 1.f;
	const TSharedPtr<FJsonObject> LightBoost = Sub(Impact, TEXT("light_boost"));
	Read(LightBoost, TEXT("energy_mult"), Boost);
	Read(LightBoost, TEXT("range_mult"), RangeMult);
	Read(LightBoost, TEXT("life_mult"), LifeMult);
	Read(Sub(Impact, TEXT("light")), TEXT("light_energy"), Out.Light.LightEnergy);
	Read(Sub(Impact, TEXT("heavy")), TEXT("light_energy"), Out.Heavy.LightEnergy);
	Read(Sub(Impact, TEXT("area")), TEXT("light_energy"), Out.Area.LightEnergy);
	Out.Crit.LightEnergy = Out.Finisher.LightEnergy = Out.Heavy.LightEnergy;
	for (FBSImpactTier* T : {&Out.Light, &Out.Heavy, &Out.Crit, &Out.Finisher, &Out.Area})
	{
		T->LightEnergy *= Boost;
	}
	Read(Impact, TEXT("light_range"), Out.LightRangeM);
	Read(Impact, TEXT("light_s"), Out.LightLifeS);
	Out.LightRangeM *= RangeMult;
	Out.LightLifeS *= LifeMult;
	ReadInt(Impact, TEXT("lights_max"), Out.LightsMax);
	ReadColor(Sub(Impact, TEXT("hero_colors")), TEXT("fantassin"), Out.HeroColor);

	const TSharedPtr<FJsonObject> SparksJson = Sub(Root, TEXT("sparks"));
	ReadInt(SparksJson, TEXT("count"), Out.HurtSparks);
	Read(SparksJson, TEXT("speed"), Out.SparkSpeedMS);
	ReadColor(Sub(SparksJson, TEXT("colors")), TEXT("hero_hurt"), Out.HurtColor);
	const TSharedPtr<FJsonObject> Death = Sub(Root, TEXT("death_burst"));
	ReadInt(Death, TEXT("sparks"), Out.DeathSparks);
	Read(Death, TEXT("speed"), Out.DeathSpeedMS);
	Read(Death, TEXT("life_s"), Out.DeathLifeS);
	ReadColor(Death, TEXT("color"), Out.DeathColor);

	const TSharedPtr<FJsonObject> NumbersJson = Sub(Root, TEXT("numbers"));
	FBSDamageNumberConfig& N = Out.Numbers;
	Read(NumbersJson, TEXT("merge_window_s"), N.MergeWindowS);
	Read(NumbersJson, TEXT("merge_window_overload_s"), N.MergeWindowBusyS);
	Read(NumbersJson, TEXT("merge_max_s"), N.MergeMaxS);
	Read(NumbersJson, TEXT("stack_merge_s"), N.StackMergeS);
	Read(NumbersJson, TEXT("max_height_px"), N.MaxHeightPx);
	ReadInt(NumbersJson, TEXT("max_on_screen"), N.MaxOnScreen);
	Read(NumbersJson, TEXT("font"), N.FontPx);
	Read(NumbersJson, TEXT("crit_font"), N.CritFontPx);
	Read(NumbersJson, TEXT("merge_grow_per_hit"), N.GrowPerHit);
	Read(NumbersJson, TEXT("merge_grow_max"), N.GrowMax);
	Read(NumbersJson, TEXT("rise_m"), N.RiseM);
	Read(NumbersJson, TEXT("life_s"), N.LifeS);
	Read(NumbersJson, TEXT("crit_life_s"), N.CritLifeS);
	Read(Sub(NumbersJson, TEXT("crit_pop")), TEXT("from"), N.CritPopFrom);
	Read(Sub(NumbersJson, TEXT("crit_pop")), TEXT("s"), N.CritPopS);
	ReadColor(Sub(NumbersJson, TEXT("colors")), TEXT("physique"), N.Color);
	ReadColor(Sub(NumbersJson, TEXT("colors")), TEXT("crit"), N.CritColor);
	ReadColor(Sub(NumbersJson, TEXT("colors")), TEXT("feu"), N.Fire);
	ReadColor(Sub(NumbersJson, TEXT("colors")), TEXT("foudre"), N.Lightning);
	ReadColor(Sub(NumbersJson, TEXT("colors")), TEXT("faille"), N.Rift);
	ReadColor(Sub(NumbersJson, TEXT("colors")), TEXT("reduced"), N.Reduced);
	Read(NumbersJson, TEXT("reduced_ratio"), N.ReducedRatio);
	// Placement : seulement si les aides de lisibilité du héros sont actives
	const TSharedPtr<FJsonObject> Readable = Sub(Root, TEXT("hero_readability"));
	const TSharedPtr<FJsonObject> LayoutJson = Sub(Readable, TEXT("numbers"));
	bool bReadable = false;
	bool bWanted = true;
	if (Readable.IsValid()) { Readable->TryGetBoolField(TEXT("enabled"), bReadable); }
	if (LayoutJson.IsValid()) { LayoutJson->TryGetBoolField(TEXT("layout"), bWanted); }
	N.bLayout = bReadable && bWanted;
	if (N.bLayout)
	{
		Read(LayoutJson, TEXT("rise_m"), N.RiseM);
		Read(LayoutJson, TEXT("gap_px"), N.GapPx);
		Read(LayoutJson, TEXT("hero_margin_px"), N.HeroMarginPx);
		Read(LayoutJson, TEXT("max_up_px"), N.MaxUpPx);
		Read(LayoutJson, TEXT("max_side_px"), N.MaxSidePx);
		Read(LayoutJson, TEXT("over_hero_transparency"), N.OverHero);
		Read(LayoutJson, TEXT("over_hero_fade_per_s"), N.OverHeroFadePerS);
		Read(Sub(Readable, TEXT("hero")), TEXT("height_m"), N.HeroHeightM);
		Read(Sub(Readable, TEXT("hero")), TEXT("width_m"), N.HeroWidthM);
	}

	// Traînées de lame du Fantassin : heroes/fantassin.json > vfx (`fantassin_fx.gd > slash`)
	const TSharedPtr<FJsonObject> Vfx = Sub(ReadRoot(DataDirectory / TEXT("heroes/fantassin.json")), TEXT("vfx"));
	const TSharedPtr<FJsonObject> Slash = Sub(Vfx, TEXT("slash_aaa"));
	ReadSlash(Slash, TEXT("combo"), Out.SlashCombo);
	ReadSlash(Slash, TEXT("finisher"), Out.SlashFinisher);
	ReadSlash(Slash, TEXT("dash"), Out.SlashDash);
	ReadSlash(Slash, TEXT("spin"), Out.SlashSpin);
	const TArray<TSharedPtr<FJsonValue>>* Tilts = nullptr;
	if (Vfx.IsValid() && Vfx->TryGetArrayField(TEXT("tilt_deg"), Tilts) && Tilts && Tilts->Num() >= 3)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Out.TiltDeg[I] = static_cast<float>((*Tilts)[I]->AsNumber());
		}
	}
	Out.bLoaded = Slash.IsValid();
	return Out.bLoaded;
}
