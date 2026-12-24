// Données propres à l'Astrarique : bosses.json > astrarique > attacks > orbits > rings, guard > shell_color, et
// feedback.json > boss_impacts. Lecture seule des JSON du jeu Godot (seule source des valeurs).

#include "Bosses/Astrarique/BSAstrariqueData.h"

#include "Data/BSGameDataLoader.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/Paths.h"

namespace
{
	using FAstraJson = TSharedPtr<FJsonObject>;

	/** Objet imbriqué, ou nul. */
	FAstraJson AstraObject(const FAstraJson& Parent, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		return Parent.IsValid() && Parent->TryGetObjectField(Key, Found) && Found ? *Found : FAstraJson();
	}

	void AstraNumber(const FAstraJson& Parent, const TCHAR* Key, float& Out)
	{
		double Value = 0.0;
		if (Parent.IsValid() && Parent->TryGetNumberField(Key, Value))
		{
			Out = static_cast<float>(Value);
		}
	}

	FBSAstrariqueRing AstraRing(const FAstraJson& Json)
	{
		FBSAstrariqueRing Ring;
		float Count = 0.f;
		float Gaps = 0.f;
		AstraNumber(Json, TEXT("radius"), Ring.Radius);
		AstraNumber(Json, TEXT("count"), Count);
		AstraNumber(Json, TEXT("gaps"), Gaps);
		AstraNumber(Json, TEXT("speed_deg"), Ring.SpeedDeg);
		Ring.Count = FMath::RoundToInt(Count);
		Ring.Gaps = FMath::RoundToInt(Gaps);
		return Ring;
	}
}

TArray<FBSAstrariqueRing> FBSAstrariqueData::RingsOf(int32 Phase) const
{
	TArray<FBSAstrariqueRing> Out = Rings;
	if (Phase >= 2 && Phase2Ring.Count > 0)
	{
		Out.Add(Phase2Ring);
	}
	return Out;
}

bool FBSAstrariqueData::Load(const FString& DataDir, TArray<FString>& OutErrors)
{
	const FAstraJson Root = AstraObject(FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("bosses.json"), OutErrors), TEXT("astrarique"));
	const FAstraJson OrbitsJson = AstraObject(AstraObject(Root, TEXT("attacks")), TEXT("orbits"));
	Rings.Reset();
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (OrbitsJson.IsValid() && OrbitsJson->TryGetArrayField(TEXT("rings"), List) && List)
	{
		for (const TSharedPtr<FJsonValue>& Item : *List)
		{
			const TSharedPtr<FJsonObject>* RingJson = nullptr;
			if (Item.IsValid() && Item->TryGetObject(RingJson) && RingJson)
			{
				Rings.Add(AstraRing(*RingJson));
			}
		}
	}
	if (Rings.Num() == 0)
	{
		OutErrors.Add(TEXT("bosses.json : astrarique > attacks > orbits > rings absent"));
	}
	Phase2Ring = AstraRing(AstraObject(OrbitsJson, TEXT("ring_phase2")));

	FString Hex;
	const FAstraJson GuardJson = AstraObject(Root, TEXT("guard"));
	if (GuardJson.IsValid() && GuardJson->TryGetStringField(TEXT("shell_color"), Hex))
	{
		ShellColor = FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
	}

	const FAstraJson ShatterJson = AstraObject(AstraObject(Root, TEXT("model")), TEXT("shatter"));
	if (ShatterJson.IsValid())
	{
		ShatterJson->TryGetStringField(TEXT("sound"), ShatterSound);
		ShatterJson->TryGetStringField(TEXT("sound_2"), ShatterSound2);
	}

	// Chocs : son de la signature du boss, remplacé par celui de l'attaque s'il y en a un (boss_impact_fx.gd > _feel).
	const FAstraJson ImpactsJson = AstraObject(FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("feedback.json"), OutErrors), TEXT("boss_impacts"));
	const FAstraJson AttacksJson = AstraObject(ImpactsJson, TEXT("attacks"));
	const FAstraJson BossesJson = AstraObject(ImpactsJson, TEXT("bosses"));
	AstraNumber(ImpactsJson, TEXT("min_share"), ImpactMinShare);
	FString Signature;
	FString SignatureSound;
	if (BossesJson.IsValid() && BossesJson->TryGetStringField(TEXT("astrarique"), Signature))
	{
		const FAstraJson LookJson = AstraObject(AstraObject(ImpactsJson, TEXT("signatures")), *Signature);
		if (LookJson.IsValid())
		{
			LookJson->TryGetStringField(TEXT("sound"), SignatureSound);
		}
	}
	Impacts.Reset();
	const TCHAR* const Hitting[] = {TEXT("pendulum"), TEXT("alignment"), TEXT("dial")};
	for (const TCHAR* Attack : Hitting)
	{
		const FString Key = FString(TEXT("astrarique.")) + Attack;
		const FAstraJson One = AstraObject(AttacksJson, *Key);
		FBSAstrariqueImpact Impact;
		Impact.Sound = SignatureSound;
		AstraNumber(One, TEXT("trauma"), Impact.Trauma);
		AstraNumber(One, TEXT("radius_m"), Impact.RadiusM);
		if (One.IsValid())
		{
			One->TryGetStringField(TEXT("sound"), Impact.Sound);
		}
		Impacts.Add(FName(Attack), Impact);
	}
	return Rings.Num() > 0;
}
