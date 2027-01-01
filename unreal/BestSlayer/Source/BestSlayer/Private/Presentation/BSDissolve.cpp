#include "Presentation/BSDissolve.h"

#include "Vfx/BSVfxSim.h"

void FBSDissolveLook::Load(const FBSFlatJson& Feedback, const FBSFlatJson& Presentation)
{
	const FString Block(TEXT("enemy_dissolve"));
	const auto Num = [&](const TCHAR* Field, float Default) { return Feedback.NumberOr(FBSFlatJson::Key(Block, FString(Field)), Default); };
	// Forme propre à Unreal quand elle est donnée
	const auto Shape = [&](const TCHAR* Field, float Default) { return Presentation.NumberOr(FBSFlatJson::Key(FString(TEXT("dissolve")), FString(Field)), Num(Field, Default)); };
	const auto Tone = [&](const TCHAR* Field, const TCHAR* Default)
	{
		return BSVfxMath::HexToLinear(Feedback.TextOr(FBSFlatJson::Key(Block, FString(Field)), FString(Default)), FLinearColor(1.f, 1.f, 1.f));
	};
	bEnabled = Feedback.BoolOr(TEXT("enemy_dissolve.enabled"), bEnabled);
	StartFrac = Shape(TEXT("start_frac"), StartFrac);
	DurationS = Num(TEXT("duration_s"), DurationS);
	EdgeWidth = Shape(TEXT("edge_width"), EdgeWidth);
	CharWidth = Shape(TEXT("char_width"), CharWidth);
	CharStrength = Num(TEXT("char_strength"), CharStrength);
	EdgeEnergy = Shape(TEXT("edge_energy"), EdgeEnergy);
	NoiseScale = Shape(TEXT("noise_scale"), NoiseScale);
	HeightBias = Shape(TEXT("height_bias"), HeightBias);
	HeightM = Num(TEXT("height_m"), HeightM);
	InsideDim = Num(TEXT("inside_dim"), InsideDim);
	BodyMix = Num(TEXT("body_mix"), BodyMix);
	Edge = Tone(TEXT("edge_color"), TEXT("#FFE9C4"));
	Hot = Tone(TEXT("hot_color"), TEXT("#FFF1DA"));
	Char = Tone(TEXT("char_color"), TEXT("#120E0D"));
	SmokeColor = Tone(TEXT("smoke_color"), TEXT("#2B2523"));
	Embers = FMath::RoundToInt(Num(TEXT("embers"), static_cast<float>(Embers)));
	Smoke = FMath::RoundToInt(Num(TEXT("smoke"), static_cast<float>(Smoke)));
	EmberSize = Num(TEXT("ember_size"), EmberSize);
	SinkM = Num(TEXT("sink_m"), SinkM);
	Sound = Presentation.TextOr(TEXT("dissolve.sound"), FString());
	SmokeAlpha = Num(TEXT("smoke_alpha"), SmokeAlpha);
	HotTint = Presentation.NumberOr(TEXT("dissolve.hot_tint"), 0.f);
	const auto Colors = [&Presentation](const TCHAR* Name, TArray<FTint>& Out)
	{
		Out.Reset();
		const FString Prefix = FString(TEXT("dissolve.")) + Name + TEXT(".");
		for (const FBSFlatJson::FEntry& Entry : Presentation.Entries)
		{
			if (!Entry.bIsNumber && Entry.Key.StartsWith(Prefix))
			{
				FTint Tint;
				Tint.Id = Entry.Key.Mid(Prefix.Len(), Entry.Key.Len() - Prefix.Len());
				Tint.Color = BSVfxMath::HexToLinear(Entry.Text, FLinearColor(1.f, 1.f, 1.f));
				Out.Add(Tint);
			}
		}
	};
	Colors(TEXT("body_colors"), Tints);
	Colors(TEXT("ember_colors"), Coals);
}

FLinearColor FBSDissolveLook::TintOf(const FString& EnemyId) const
{
	for (const FTint& Coal : Coals)
	{
		if (Coal.Id == EnemyId) { return Coal.Color; }
	}
	for (const FTint& Tint : Tints)
	{
		if (Tint.Id == EnemyId)
		{
			return BSVfxMath::Mix(Edge, Tint.Color, FMath::Clamp(BodyMix, 0.f, 1.f));
		}
	}
	return Edge;
}

void BSDissolve::Ash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSDissolveLook& Look, const FVector& Middle, float SizeCm, const FLinearColor& Tint, float Share)
{
	const FVector Up(0, 0, 1);
	const auto Part = [Share](int32 Whole) { return Whole > 0 && Share > 0.f ? FMath::Max(FMath::RoundToInt(static_cast<float>(Whole) * Share), 1) : 0; };
	if (Part(Look.Embers) > 0)
	{
		FBSVfxEmit E;
		E.Count = Part(Look.Embers);
		E.Size = Look.EmberSize;
		E.Speed = 0.6f;
		E.Life = 1.4f;
		E.Radius = SizeCm * 0.5f;
		Sim.Burst(Cfg.Bursts.Embers, E, Middle, Up, BSVfxMath::Mix(Tint, Look.HotOf(Tint), 0.5f));
	}
	if (Part(Look.Smoke) > 0)
	{
		FBSVfxEmit E;
		E.Count = Part(Look.Smoke);
		E.Speed = 0.35f;
		E.Life = 1.6f;
		E.Alpha = Look.SmokeAlpha;
		E.Radius = SizeCm * 0.4f;
		Sim.Burst(Cfg.Bursts.Smoke, E, Middle, Up, Look.SmokeColor);
	}
}
