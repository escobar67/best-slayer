#include "Vfx/BSBladeHeat.h"

#include "Combat/BSHeroCombat.h"
#include "Hero/Common/BSFlatJson.h"
#include "Vfx/BSAaaHero.h"
#include "Vfx/BSVfxTypes.h"

namespace BSBladeHeatDetail
{
	/** En dessous, la lame est froide. */
	constexpr float Cold = 0.004f;
	/** Mode photosensible : juste sous le point où la lame blanchit. */
	constexpr float GentleMost = 0.55f;
	/** Demi-vie du blanc qui reste quand un nouveau combo part. */
	constexpr float RestartHalfS = 0.05f;

	float Ramp(float From, float To, float X)
	{
		const float T = FMath::Clamp((X - From) / (To - From), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	float Halve(float Value, float Dt, float HalfS)
	{
		const float Left = Value * FMath::Pow(0.5f, Dt / FMath::Max(HalfS, 0.005f));
		return Left < Cold ? 0.f : Left;
	}

	void List(const FBSFlatJson& Json, const FString& Key, TArray<float>& Out)
	{
		Out.Reset();
		float V = 0.f;
		for (int32 I = 0; Json.Number(Key + TEXT(".") + FString::FromInt(I), V); ++I) { Out.Add(V); }
	}
}

void FBSBladeHeatLook::Load(const FBSFlatJson& Json, const FString& Prefix)
{
	*this = FBSBladeHeatLook();
	const auto Num = [&](const TCHAR* Key, float Default) { return Json.NumberOr(Prefix + Key, Default); };
	BSBladeHeatDetail::List(Json, Prefix + TEXT("levels"), Levels);
	BSBladeHeatDetail::List(Json, Prefix + TEXT("build_up"), BuildUp);
	bEnabled = Json.BoolOr(Prefix + TEXT("enabled"), false) && Levels.Num() > 0;
	Tint = BSVfxMath::HexToLinear(Json.TextOr(Prefix + TEXT("tint"), FString()), Tint);
	AuraAdd = Num(TEXT("aura_add"), AuraAdd);
	WidthAdd = Num(TEXT("aura_width_add"), WidthAdd);
	FillAdd = Num(TEXT("fill_add"), FillAdd);
	FillCm = Num(TEXT("fill_m"), FillCm) * BSVfxMath::CmPerM;
	StrikeFlash = Num(TEXT("strike_flash"), StrikeFlash);
	ReleaseFlash = Num(TEXT("release_flash"), ReleaseFlash);
	FlashHalfS = Num(TEXT("flash_half_s"), FlashHalfS);
	HoldS = Num(TEXT("hold_s"), HoldS);
	CoolHalfS = Num(TEXT("cool_half_s"), CoolHalfS);
	ReleaseHoldS = Num(TEXT("release_hold_s"), ReleaseHoldS);
	ReleaseHalfS = Num(TEXT("release_half_s"), ReleaseHalfS);
	Embers = Json.IntOr(Prefix + TEXT("release_embers"), Embers);
	EmberGapS = Num(TEXT("release_ember_gap_s"), EmberGapS);
	ReboundFloor = Num(TEXT("rebound_floor"), ReboundFloor);
	CalmShare = FMath::Clamp(Num(TEXT("calm_share"), CalmShare), 0.f, 1.f);
}

float FBSBladeHeatLook::At(const TArray<float>& List, int32 Step, float Default)
{
	return List.Num() == 0 ? Default : List[FMath::Clamp(Step, 0, List.Num() - 1)];
}

float FBSBladeHeatLook::Power(int32 Step, bool bGentle) const
{
	const float K = bEnabled ? At(BuildUp, Step, 1.f) : 1.f;
	return bGentle ? FMath::Min(K, 1.f) : K;
}

void FBSBladeHeat::Hear(const FBSCombatEventData& Event)
{
	// Disque de la cible collée : le coup lui-même a déjà parlé
	if (Event.Type != EBSCombatEvent::SwingActive || !Event.IsFirstActive() || Event.bDisc)
	{
		return;
	}
	// Le moulinet remplace le dernier coup : même blanc, mêmes braises
	Strike(Event.bMoulinet ? FMath::Max(Look.Levels.Num() - 1, 0) : Event.Step, Event.bFinisher || Event.bMoulinet);
}

void FBSBladeHeat::Strike(int32 Step, bool bRelease)
{
	using namespace BSBladeHeatDetail;
	if (!Look.bEnabled)
	{
		return;
	}
	const float Level = FBSBladeHeatLook::At(Look.Levels, Step, 0.f);
	Goal = bGentle ? FMath::Min(Level, GentleMost) : Level;
	Heat = FMath::Max(Heat, Goal);
	Flash = bGentle ? 0.f : bRelease ? Look.ReleaseFlash : Look.StrikeFlash;
	Hold = bRelease ? Look.ReleaseHoldS : Look.HoldS;
	Half = bRelease ? Look.ReleaseHalfS : Look.CoolHalfS;
	EmbersLeft = bRelease ? Look.Embers : 0;
	EmberIn = bRelease ? 0.05f : 0.f;
}

void FBSBladeHeat::Tick(float Dt, float Rebound, float Calm)
{
	// L'éclat meurt même pendant que la chaleur tient ; elle ne tombe qu'une fois le temps passé
	Flash = BSBladeHeatDetail::Halve(Flash, Dt, Look.FlashHalfS);
	if (Heat > Goal) { Heat = Goal + BSBladeHeatDetail::Halve(Heat - Goal, Dt, BSBladeHeatDetail::RestartHalfS); }
	const float Late = FMath::Min(Dt, Dt - Hold);
	Hold = FMath::Max(Hold - Dt, 0.f);
	if (Late > 0.f) { Heat = BSBladeHeatDetail::Halve(Heat, Late, Half); }
	// Le rebond ne fait que retenir la chute : jamais le blanc du dernier coup
	Shown = FMath::Max(Heat, Look.bEnabled ? Look.ReboundFloor * FMath::Clamp(Rebound, 0.f, 1.f) : 0.f);
	Soft = 1.f - Look.CalmShare * FMath::Clamp(Calm, 0.f, 1.f);
	if (EmbersLeft > 0 && (EmberIn -= Dt) <= 0.f)
	{
		EmberIn = FMath::Max(Look.EmberGapS, 0.01f);
		--EmbersLeft;
		bEmberDue = true;
	}
}

void FBSBladeHeat::Reset()
{
	const FBSBladeHeatLook Kept = Look;
	const bool bKept = bGentle;
	*this = FBSBladeHeat();
	Look = Kept;
	bGentle = bKept;
}

bool FBSBladeHeat::TakeEmber()
{
	const bool bDue = bEmberDue;
	bEmberDue = false;
	return bDue;
}

FBSBladeFill FBSBladeHeat::Fill(float PearlCm, const FBSAaaAura& Aura) const
{
	const float K = FMath::Clamp(Glow(), 0.f, 1.f);
	FBSBladeFill Out;
	const float Spread = FMath::Pow(K, 0.7f);
	Out.AtCm = FMath::Lerp(PearlCm, 0.5f * (Aura.GlintFromCm + Aura.GlintToCm), Spread);
	Out.WidthCm = FMath::Lerp(Aura.GlintWidthCm, FMath::Max(Look.FillCm, Aura.GlintWidthCm), Spread);
	Out.Force = Aura.Glint * (1.f + Look.FillAdd * Glow());
	return Out;
}

FLinearColor FBSBladeHeat::Warm(const FLinearColor& Rest) const
{
	using namespace BSBladeHeatDetail;
	return BSVfxMath::Mix(BSVfxMath::Mix(Rest, Look.Tint, Ramp(0.f, 0.4f, Shown)), FLinearColor(1.f, 1.f, 1.f), 0.85f * Ramp(0.55f, 1.f, Shown));
}

FLinearColor FBSBladeHeat::Core(const FLinearColor& Rest) const
{
	using namespace BSBladeHeatDetail;
	return BSVfxMath::Mix(Rest, BSVfxMath::Mix(Look.Tint, FLinearColor(1.f, 1.f, 1.f), 0.15f), Ramp(0.f, 0.3f, Shown) * (1.f - 0.85f * Ramp(0.55f, 1.f, Shown)));
}
