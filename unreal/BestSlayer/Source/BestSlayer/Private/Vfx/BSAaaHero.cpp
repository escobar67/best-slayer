#include "Vfx/BSAaaHero.h"

namespace BSAaaHeroDetail
{
	struct FRead
	{
		const FBSFlatJson& J;
		FString Prefix;
		TArray<FString>& Errors;

		float Num(const TCHAR* Key) const
		{
			float V = 0.f;
			if (!J.Number(Prefix + Key, V))
			{
				Errors.Add(Prefix + Key);
			}
			return V;
		}
		float Cm(const TCHAR* Key) const { return Num(Key) * BSVfxMath::CmPerM; }
		bool On(const TCHAR* Key) const { return Num(Key) > 0.5f; }
		FLinearColor Color(const TCHAR* Key) const
		{
			FString Hex;
			FBSRgb C;
			if (!J.Text(Prefix + Key, Hex) || !BSVfxMath::ParseHex(Hex, C))
			{
				Errors.Add(Prefix + Key);
				return FLinearColor(1.f, 1.f, 1.f);
			}
			return BSVfxMath::ToLinear(C);
		}
	};
}

bool FBSAaaScreenBox::Of(const FBSAaaView& View, const FVector& Feet, float HeightCm, float WidthCm, float TanHalf, FBSAaaScreenBox& Out)
{
	bool bFirst = true;
	for (int32 I = 0; I < 4; ++I)
	{
		const FVector P = Feet + View.Right * (I % 2 == 0 ? -WidthCm * 0.5f : WidthCm * 0.5f) + FVector(0, 0, I < 2 ? 0.f : HeightCm);
		const float Z = View.Depth(P);
		if (Z < 1.f)
		{
			return false;
		}
		const float K = 0.5f / (Z * FMath::Max(TanHalf, 0.01f));
		const float X = static_cast<float>(FVector::DotProduct(P - View.At, View.Right)) * K, Y = static_cast<float>(FVector::DotProduct(P - View.At, View.Up)) * K;
		Out.X0 = bFirst ? X : FMath::Min(Out.X0, X);
		Out.X1 = bFirst ? X : FMath::Max(Out.X1, X);
		Out.Y0 = bFirst ? Y : FMath::Min(Out.Y0, Y);
		Out.Y1 = bFirst ? Y : FMath::Max(Out.Y1, Y);
		bFirst = false;
	}
	return true;
}

float FBSAaaScreenBox::CoveredBy(const FBSAaaScreenBox& Other) const
{
	const float W = FMath::Min(X1, Other.X1) - FMath::Max(X0, Other.X0), H = FMath::Min(Y1, Other.Y1) - FMath::Max(Y0, Other.Y0);
	const float Area = Width() * Height();
	return W <= 0.f || H <= 0.f || Area <= 0.f ? 0.f : FMath::Clamp(W * H / Area, 0.f, 1.f);
}

FBSAaaHole FBSAaaHole::Around(const FBSAaaScreenBox& Hero, float TanHalf, float Wider)
{
	// La boîte est en fractions de la hauteur d'image : deux tangentes de demi-champ font cette hauteur
	FBSAaaHole Out;
	Out.X = (Hero.X0 + Hero.X1) * TanHalf;
	Out.Y = (Hero.Y0 + Hero.Y1) * TanHalf;
	Out.W = Hero.Width() * TanHalf * Wider;
	Out.H = Hero.Height() * TanHalf * Wider;
	return Out;
}

float FBSAaaHole::OpenAt(float AtX, float AtY, float AtDepthCm) const
{
	if (AtDepthCm > Depth) { return 0.f; }
	const float Dx = (AtX - X) / FMath::Max(W, 0.0001f), Dy = (AtY - Y) / FMath::Max(H, 0.0001f);
	return 1.f - BSVfxMath::SmoothStep(0.85f, 1.1f, FMath::Sqrt(Dx * Dx + Dy * Dy));
}

bool FBSAaaOcclusion::Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const BSAaaHeroDetail::FRead R{Feedback, TEXT("hero_readability."), OutErrors}, O{Feedback, TEXT("hero_readability.occlusion."), OutErrors};
	bEnabled = R.On(TEXT("enabled")) && O.On(TEXT("enabled"));
	bEnemies = O.On(TEXT("enemies"));
	bDecor = O.On(TEXT("decor"));
	HeroHeightCm = R.Cm(TEXT("hero.height_m"));
	HeroWidthCm = R.Cm(TEXT("hero.width_m"));
	RescanMoveCm = R.Cm(TEXT("rescan_move_m"));
	DepthMarginCm = O.Cm(TEXT("enemy_depth_margin_m"));
	CenterBehindCm = O.Cm(TEXT("enemy_center_behind_m"));
	WindupMax = O.Num(TEXT("windup_max_transparency"));
	EnemyMax = O.Num(TEXT("enemy_max_transparency"));
	CoverageGain = O.Num(TEXT("coverage_gain"));
	Near0Cm = O.Cm(TEXT("enemy_near_camera_m.0"));
	Near1Cm = O.Cm(TEXT("enemy_near_camera_m.1"));
	BossPadCm = O.Cm(TEXT("boss_inside_pad_m"));
	BossInside = O.Num(TEXT("boss_inside_transparency"));
	RadiusScale = O.Num(TEXT("decor_radius_scale"));
	RadiusMin = O.Num(TEXT("decor_radius_min"));
	RadiusMax = O.Num(TEXT("decor_radius_max"));
	Aspect = O.Num(TEXT("decor_aspect"));
	DecorMarginCm = O.Cm(TEXT("decor_depth_margin_m"));
	Feather = O.Num(TEXT("decor_feather"));
	DecorNear0Cm = O.Cm(TEXT("near_camera_m.0"));
	DecorNear1Cm = O.Cm(TEXT("near_camera_m.1"));
	InK = O.Num(TEXT("fade_in_k"));
	OutK = O.Num(TEXT("fade_out_k"));
	return OutErrors.Num() == Before;
}

float FBSAaaOcclusion::EnemyTarget(float EnemyDepthCm, float HeroDepthCm, float Coverage, bool bWindingUp) const
{
	if (EnemyDepthCm >= HeroDepthCm - DepthMarginCm)
	{
		return 0.f;
	}
	float Part = FMath::Clamp(Coverage * CoverageGain, 0.f, 1.f);
	Part = FMath::Max(Part, 1.f - BSVfxMath::SmoothStep(Near0Cm, Near1Cm, EnemyDepthCm));
	// Une attaque qui se prépare reste lisible : le danger compte plus que le confort
	return Part * (bWindingUp ? FMath::Min(EnemyMax, WindupMax) : EnemyMax);
}

bool FBSAaaOcclusion::Blocks(const FVector& Lens, const FVector& HeroFeet, const FVector& Feet, float HeightCm, float RadiusCm) const
{
	// Le tronc suffit : un pied ou une tête cachés ne font pas perdre le héros
	for (const float Part : {0.45f, 0.75f})
	{
		const FVector To = HeroFeet + FVector(0, 0, static_cast<double>(HeroHeightCm * Part));
		const FVector Way = To - Lens;
		const double Long = Way.Size();
		if (Long < 1.0) { return false; }
		// S'arrête avant le héros : un corps à son contact, à côté ou derrière, ne le cache pas
		const double Last = 1.0 - DepthMarginCm / Long;
		constexpr int32 Steps = 24;
		int32 In = 0;
		for (int32 I = 0; I <= Steps; ++I)
		{
			const FVector P = Lens + Way * (Last * I / Steps);
			const double Dx = P.X - Feet.X, Dy = P.Y - Feet.Y;
			In += Dx * Dx + Dy * Dy < static_cast<double>(RadiusCm * RadiusCm) && P.Z > Feet.Z && P.Z < Feet.Z + HeightCm ? 1 : 0;
		}
		if (In == 0) { return false; }
	}
	return true;
}

float FBSAaaOcclusion::BlockNear(const FVector& Lens, const FVector& Center, float HalfCm)
{
	constexpr float FullCm = 180.f, NoneCm = 460.f, Most = 0.72f;
	const FVector Off = Lens - Center;
	const double Half = HalfCm;
	const FVector Out(FMath::Max(FMath::Abs(Off.X) - Half, 0.0), FMath::Max(FMath::Abs(Off.Y) - Half, 0.0), FMath::Max(FMath::Abs(Off.Z) - Half, 0.0));
	return Most * (1.f - BSVfxMath::SmoothStep(FullCm, NoneCm, static_cast<float>(Out.Size())));
}

bool FBSAaaOcclusion::IsOccluder(float FrontCm, float CenterCm, float HeroCm) const
{
	return FrontCm > 0.f && CenterCm <= HeroCm + CenterBehindCm && FrontCm < HeroCm - DepthMarginCm;
}

float FBSAaaOcclusion::Approach(float Current, float Target, float Dt) const
{
	const float Next = FMath::Lerp(Current, Target, 1.f - FMath::Exp(-(Target > Current ? InK : OutK) * Dt));
	return Target <= 0.f && Next < 0.005f ? 0.f : Next;
}

float FBSAaaOcclusion::DecorRadius(float HeroScreenHeight) const
{
	return FMath::Clamp(HeroScreenHeight * 0.5f * RadiusScale, RadiusMin, RadiusMax);
}

bool FBSAaaHeroLights::Load(const FBSFlatJson& Feedback, const FBSFlatJson& Hero, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const BSAaaHeroDetail::FRead K{Feedback, TEXT("hero_key_light."), OutErrors}, A{Feedback, TEXT("hero_accent."), OutErrors}, L{Hero, TEXT("look."), OutErrors};
	bKey = K.On(TEXT("enabled"));
	KeyEnergy = K.Num(TEXT("energy")) * Hero.NumberOr(TEXT("look.key_energy"), 1.f);
	KeyDistanceCm = K.Cm(TEXT("distance_m"));
	KeyRangeCm = K.Cm(TEXT("range"));
	KeyAngleDeg = K.Num(TEXT("angle_deg"));
	KeySideDeg = K.Num(TEXT("side_deg"));
	KeyElevationDeg = FMath::Max(K.Num(TEXT("elevation_deg")), K.Num(TEXT("min_elevation_deg")));
	KeyTargetCm = K.Cm(TEXT("target_height_m"));
	KeySpecular = K.Num(TEXT("specular"));
	bAccent = A.On(TEXT("enabled"));
	AccentEnergy = A.Num(TEXT("energy")) * L.Num(TEXT("accent_energy"));
	AccentRangeCm = A.Cm(TEXT("range"));
	AccentBackCm = A.Cm(TEXT("back_m"));
	AccentUpCm = A.Cm(TEXT("up_m"));
	AccentSideCm = A.Cm(TEXT("side_m"));
	AccentSpecular = A.Num(TEXT("specular"));
	AccentColor = L.Color(TEXT("accent"));
	Glows.Reset();
	const int32 Count = Hero.ArrayNum(TEXT("look.glow_lights"));
	for (int32 I = 0; I < Count; ++I)
	{
		const BSAaaHeroDetail::FRead G{Hero, FBSFlatJson::Key(TEXT("look.glow_lights"), I) + TEXT("."), OutErrors};
		FBSAaaGlowLight Glow;
		Glow.Node = Hero.TextOr(G.Prefix + TEXT("node"), FString());
		Glow.Color = G.Color(TEXT("color"));
		Glow.Energy = G.Num(TEXT("energy"));
		Glow.RangeCm = G.Cm(TEXT("range"));
		Glow.Attenuation = G.Num(TEXT("attenuation"));
		Glow.Specular = G.Num(TEXT("specular"));
		// glTF (x, y, z) → Unreal (x, z, y)
		Glow.OffsetCm = FVector(G.Cm(TEXT("offset.0")), G.Cm(TEXT("offset.2")), G.Cm(TEXT("offset.1")));
		Glows.Add(Glow);
	}
	return OutErrors.Num() == Before;
}

FVector FBSAaaHeroLights::KeyAt(const FVector& Feet, const FVector& CameraFwd) const
{
	const float E = FMath::DegreesToRadians(KeyElevationDeg);
	const FVector Side = BSVfxMath::Yaw(-BSVfxMath::Flat(CameraFwd), KeySideDeg);
	return Feet + FVector(0, 0, KeyTargetCm) + (Side * FMath::Cos(E) + FVector(0, 0, FMath::Sin(E))) * KeyDistanceCm;
}

FVector FBSAaaHeroLights::AccentAt(const FVector& Feet, const FVector& CameraFwd) const
{
	const FVector F = BSVfxMath::Flat(CameraFwd);
	return Feet + F * AccentBackCm + FVector(-F.Y, F.X, 0.0) * AccentSideCm + FVector(0, 0, AccentUpCm);
}

bool FBSAaaAura::Load(const FBSFlatJson& Aaa, const FBSFlatJson& Feedback, const FString& HeroId, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const BSAaaHeroDetail::FRead C{Aaa, TEXT("aura."), OutErrors}, A{Aaa, FString(TEXT("aura.")) + HeroId + TEXT("."), OutErrors}, H{Feedback, TEXT("hero_light."), OutErrors};
	Energy = C.Num(TEXT("energy"));
	PulseS = C.Num(TEXT("pulse_s"));
	Color = A.Color(TEXT("color"));
	Core = A.Color(TEXT("core"));
	WidthCm = A.Cm(TEXT("width"));
	Intensity = A.Num(TEXT("intensity"));
	Speed = A.Num(TEXT("speed"));
	Density = A.Num(TEXT("density"));
	Swell = A.Num(TEXT("swell"));
	const auto LengthCm = [&](const TCHAR* Key, float FallbackM) { return Aaa.NumberOr(A.Prefix + Key, FallbackM) * BSVfxMath::CmPerM; };
	Glint = Aaa.NumberOr(A.Prefix + TEXT("glint"), 0.f);
	GlintSpeed = Aaa.NumberOr(A.Prefix + TEXT("glint_speed"), 0.5f);
	GlintFromCm = LengthCm(TEXT("glint_from"), 0.f);
	GlintToCm = LengthCm(TEXT("glint_to"), 1.f);
	GlintWidthCm = LengthCm(TEXT("glint_width"), 0.07f);
	MaskFromCm = LengthCm(TEXT("mask_from"), -100.f);
	MaskToCm = LengthCm(TEXT("mask_to"), -99.f);
	Mix = H.Num(TEXT("weapon_aura_mix"));
	SwingPeak = H.Num(TEXT("swing_aura_peak"));
	FinisherPeak = H.Num(TEXT("swing_aura_peak_finisher"));
	return OutErrors.Num() == Before;
}

void FBSAaaAura::Pulse(float Peak)
{
	PulsePeak = 1.f + FMath::Max(Peak - 1.f, 0.f) * Mix;
	PulseAge = 0.f;
}

float FBSAaaAura::Now() const
{
	const float T = FMath::Clamp(PulseAge / FMath::Max(PulseS, 0.01f), 0.f, 1.f);
	return Intensity * FMath::Lerp(1.f, PulsePeak, (1.f - T) * (1.f - T));
}
