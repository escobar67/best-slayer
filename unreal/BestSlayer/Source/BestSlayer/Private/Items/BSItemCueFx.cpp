#include "Items/BSItemCueFx.h"

namespace BSItemCueFxDetail
{
	constexpr double CueCm = 100.0;
	/** Durée (s) pendant laquelle une réaction compte comme récente. */
	constexpr double GateWindowS = 0.3;
	constexpr double SameBurstS = 0.12;
	constexpr double SameSoundS = 0.07;
	constexpr double SameBurstM = 1.4;
	constexpr int32 FullBursts = 2;
	constexpr int32 MaxBursts = 6;
	/** Surface (m²) couverte d'effets entiers, puis d'effets tout court, pendant la fenêtre. */
	constexpr float FullAreaM2 = 85.f;
	constexpr float MaxAreaM2 = 260.f;
	constexpr double SameVitalS = 0.2;

	float AreaOf(const FBSItemCue& Cue) { return Cue.Shape == EBSItemCue::Burst ? PI * Cue.Radius * Cue.Radius : 0.f; }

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

bool BSItemCueFx::IsVital(const FBSItemCue& Cue)
{
	return Cue.Shape == EBSItemCue::Pulse || Cue.Shape == EBSItemCue::Ready || Cue.Shape == EBSItemCue::Broken || Cue.Effect == TEXT("last_breath");
}

FBSItemCueGate::FAnswer FBSItemCueGate::Ask(const FBSItemCue& Cue, double NowS)
{
	using namespace BSItemCueFxDetail;
	for (int32 I = Recent.Num() - 1; I >= 0; --I)
	{
		if (NowS - Recent[I].AtS > GateWindowS) { Recent.RemoveAt(I); }
	}
	FAnswer Out;
	const bool bVital = BSItemCueFx::IsVital(Cue);
	int32 Bursts = 0;
	float Area = AreaOf(Cue);
	for (const FSeen& Seen : Recent)
	{
		if (!Seen.bVital)
		{
			++Bursts;
			Area += Seen.AreaM2;
		}
		if (!(Seen.Effect == Cue.Effect)) { continue; }
		if (bVital && Seen.Shape == Cue.Shape && NowS - Seen.AtS < SameVitalS) { Out.Density = 0.f; } // un seul soin montré par rafale
		if (Seen.bHeard && NowS - Seen.AtS < SameSoundS) { Out.bSound = false; }
		if (Cue.Shape == EBSItemCue::Burst && NowS - Seen.AtS < SameBurstS && (Seen.At - Cue.From).SizeSquared() < SameBurstM * SameBurstM) { Out.Density = 0.f; }
	}
	// Traits et éclats comptent dans la foule comme les explosions : au-delà du plafond, plus rien ne se lit
	if (bVital)
	{
		// Rien à alléger
	}
	else if (Bursts >= MaxBursts || (Bursts > 0 && Area > MaxAreaM2))
	{
		Out.Density = 0.f;
	}
	else if (Out.Density > 0.f && (Bursts >= FullBursts || (Bursts > 0 && Area > FullAreaM2)))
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
		Mark.bVital = bVital;
		Mark.Shape = Cue.Shape;
		Mark.AreaM2 = AreaOf(Cue);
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
	const float HoldS = static_cast<float>(Config.Items.Json.NumberOr(LookKey(Cue.Effect, TEXT("hold_s")), 0.8));
	switch (Cue.Shape)
	{
	case EBSItemCue::Burst:
		if (BSVfxRecipes::ItemZone(Sim, Config, Style, From, RadiusCm, Color, Density, HoldS)) { break; }
		if (Style == TEXT("whirl")) { BSVfxRecipes::ItemWhirl(Sim, Config, From, RadiusCm, Color); }
		else if (Style == TEXT("rampart")) { BSVfxRecipes::ItemRampart(Sim, Config, From, RadiusCm, Color); }
		else if (Style == TEXT("star")) { BSVfxRecipes::ItemStar(Sim, Config, From, RadiusCm, Color, Density); }
		else if (Style == TEXT("cross")) { BSVfxRecipes::ItemCross(Sim, Config, From, RadiusCm, Color); }
		else if (Style == TEXT("rise"))
		{
			// Retour d'entre les morts : une montée serrée sur le héros, le danger autour reste visible au réveil
			BSVfxRecipes::ItemPulse(Sim, Config, From, Color);
			BSVfxRecipes::ItemWings(Sim, Config, From, Color);
		}
		else if (Style == TEXT("bloom")) { BSVfxRecipes::ItemBloom(Sim, Config, From, RadiusCm, Color); }
		else { BSVfxRecipes::ItemBurst(Sim, Config, From, RadiusCm, Color, Density); }
		break;
	case EBSItemCue::Line:
		if (BSVfxRecipes::ItemWay(Sim, Config, Style, From, To, RadiusCm, Color)) { break; }
		if (Style == TEXT("dart")) { BSVfxRecipes::ItemDart(Sim, Config, From, To, RadiusCm, Color); }
		else if (Style == TEXT("arc")) { BSVfxRecipes::ItemArc(Sim, Config, From, To, Color); }
		else if (Style == TEXT("rail")) { BSVfxRecipes::ItemRail(Sim, Config, From, To, Color); }
		else if (Style == TEXT("shard")) { BSVfxRecipes::ItemShard(Sim, Config, From, To, Color); }
		else { BSVfxRecipes::ItemSlash(Sim, Config, From, To, RadiusCm, Color); }
		break;
	case EBSItemCue::Pulse: BSVfxRecipes::ItemPulse(Sim, Config, From, Color); break;
	case EBSItemCue::Ready:
		// Un geste à retardement pose un objet, tenu jusqu'à ce qu'il parte ; sinon, l'aspiration commune
		if (!BSVfxRecipes::ItemLaid(Sim, Config, Config.Items.Json.TextOr(LookKey(Cue.Effect, TEXT("laid")), FString()), From, RadiusCm, Color, HoldS)) { BSVfxRecipes::ItemReady(Sim, Config, From, Color); }
		break;
	case EBSItemCue::Broken: BSVfxRecipes::ItemBroken(Sim, Config, From, Color); break;
	}
}
