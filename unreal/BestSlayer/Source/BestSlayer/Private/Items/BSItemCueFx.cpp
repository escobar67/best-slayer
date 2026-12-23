#include "Items/BSItemCueFx.h"

namespace BSItemCueFxDetail
{
	constexpr double CueCm = 100.0;
	/** Durée (s) pendant laquelle une réaction compte comme récente. */
	constexpr double GateWindowS = 0.3;
	constexpr double SameBurstS = 0.12;
	constexpr double SameSoundS = 0.07;
	constexpr double SameBurstM = 1.4;
	constexpr int32 FullBursts = 3;
	constexpr int32 MaxBursts = 9;

	FString LookKey(const FString& Effect, const TCHAR* Field) { return FString(TEXT("look.")) + Effect + TEXT(".") + Field; }

	/** Nom de la forme dans les données : « pulse », « ready » ou « broken » ; vide pour une zone ou un trait. */
	const TCHAR* MomentOf(EBSItemCue Shape)
	{
		switch (Shape)
		{
		case EBSItemCue::Pulse: return TEXT("pulse_sound");
		case EBSItemCue::Ready: return TEXT("ready_sound");
		case EBSItemCue::Broken: return TEXT("broken_sound");
		default: return TEXT("sound");
		}
	}
}

FBSItemCueGate::FAnswer FBSItemCueGate::Ask(const FBSItemCue& Cue, double NowS)
{
	using namespace BSItemCueFxDetail;
	for (int32 I = Recent.Num() - 1; I >= 0; --I)
	{
		if (NowS - Recent[I].AtS > GateWindowS) { Recent.RemoveAt(I); }
	}
	FAnswer Out;
	int32 Bursts = 0;
	for (const FSeen& Seen : Recent)
	{
		++Bursts;
		if (!(Seen.Effect == Cue.Effect)) { continue; }
		if (Seen.bHeard && NowS - Seen.AtS < SameSoundS) { Out.bSound = false; }
		if (Cue.Shape == EBSItemCue::Burst && NowS - Seen.AtS < SameBurstS && (Seen.At - Cue.From).SizeSquared() < SameBurstM * SameBurstM) { Out.Density = 0.f; }
	}
	// Traits et éclats comptent dans la foule comme les explosions : au-delà du plafond, plus rien ne se lit
	if (Bursts >= MaxBursts)
	{
		Out.Density = 0.f;
	}
	else if (Out.Density > 0.f && Bursts >= FullBursts)
	{
		Out.Density = 0.4f;
	}
	if (Out.Density > 0.f)
	{
		FSeen Mark;
		Mark.Effect = Cue.Effect;
		Mark.At = Cue.From;
		Mark.AtS = NowS;
		Mark.bHeard = Out.bSound;
		Recent.Add(Mark);
	}
	return Out;
}

FLinearColor BSItemCueFx::ColorOf(const FBSVfxConfig& Config, const FString& Effect, const FString& Fallback)
{
	const FString Hex = Config.Items.Json.TextOr(BSItemCueFxDetail::LookKey(Effect, TEXT("color")), Fallback);
	return BSVfxMath::HexToLinear(Hex, FLinearColor(1.f, 1.f, 1.f));
}

FString BSItemCueFx::SoundOf(const FBSVfxConfig& Config, const FBSItemCue& Cue)
{
	return Config.Items.Json.TextOr(BSItemCueFxDetail::LookKey(Cue.Effect, BSItemCueFxDetail::MomentOf(Cue.Shape)), FString());
}

void BSItemCueFx::Play(FBSVfxSim& Sim, const FBSVfxConfig& Config, const FBSItemCue& Cue, float Density)
{
	using namespace BSItemCueFxDetail;
	const FLinearColor Color = ColorOf(Config, Cue.Effect, Cue.Color);
	const FString Style = Config.Items.Json.TextOr(LookKey(Cue.Effect, TEXT("style")), FString());
	const FVector From = Cue.From * CueCm;
	const FVector To = Cue.To * CueCm;
	const float RadiusCm = Cue.Radius * static_cast<float>(CueCm);
	switch (Cue.Shape)
	{
	case EBSItemCue::Burst:
		if (Style == TEXT("whirl")) { BSVfxRecipes::ItemWhirl(Sim, Config, From, RadiusCm, Color); }
		else if (Style == TEXT("rampart")) { BSVfxRecipes::ItemRampart(Sim, Config, From, RadiusCm, Color); }
		else if (Style == TEXT("star")) { BSVfxRecipes::ItemStar(Sim, Config, From, RadiusCm, Color, Density); }
		else if (Style == TEXT("cross")) { BSVfxRecipes::ItemCross(Sim, Config, From, RadiusCm, Color); }
		else if (Style == TEXT("rise"))
		{
			// Retour d'entre les morts : une montée serrée sur le héros, le danger autour reste visible au réveil
			BSVfxRecipes::ItemPulse(Sim, Config, From, Color);
			BSVfxRecipes::ItemPulse(Sim, Config, From + FVector(0, 0, 55), Color);
			BSVfxRecipes::ItemBloom(Sim, Config, From, FMath::Min(RadiusCm, 130.f), Color);
		}
		else if (Style == TEXT("bloom")) { BSVfxRecipes::ItemBloom(Sim, Config, From, RadiusCm, Color); }
		else { BSVfxRecipes::ItemBurst(Sim, Config, From, RadiusCm, Color, Density); }
		break;
	case EBSItemCue::Line:
		if (Style == TEXT("arc")) { BSVfxRecipes::ItemArc(Sim, Config, From, To, Color); }
		else if (Style == TEXT("rail")) { BSVfxRecipes::ItemRail(Sim, Config, From, To, Color); }
		else if (Style == TEXT("shard")) { BSVfxRecipes::ItemShard(Sim, Config, From, To, Color); }
		else { BSVfxRecipes::ItemSlash(Sim, Config, From, To, RadiusCm, Color); }
		break;
	case EBSItemCue::Pulse: BSVfxRecipes::ItemPulse(Sim, Config, From, Color); break;
	case EBSItemCue::Ready: BSVfxRecipes::ItemReady(Sim, Config, From, Color); break;
	case EBSItemCue::Broken: BSVfxRecipes::ItemBroken(Sim, Config, From, Color); break;
	}
}
