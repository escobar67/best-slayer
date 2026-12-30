#include "Arena/Cour/BSCourLayout.h"

#include "Progression/BSGameRng.h"

#include <cmath>
#include <vector>

namespace BSCourLayoutImpl
{
	constexpr double CourPi = 3.14159265358979323846;
	constexpr double CourTau = 2.0 * CourPi;

	double CourRad(double Deg) { return Deg * CourPi / 180.0; }
	double CourDeg(double Rad) { return Rad * 180.0 / CourPi; }

	/** Le JSON aplati garde des float : cinq décimales rendent le nombre écrit dans le fichier (26.2, pas 26.200000763). */
	double CourExact(float V) { return std::round(static_cast<double>(V) * 1.0e5) / 1.0e5; }

	// Vector2 de Godot : composantes et longueurs en simple précision. Le relief n'est le même qu'à ce prix.
	FVector2D CourPolar(double Angle, double Radius)
	{
		const float R = static_cast<float>(Radius);
		return FVector2D(static_cast<float>(std::cos(Angle)) * R, static_cast<float>(std::sin(Angle)) * R);
	}

	double CourLength(const FVector2D& P)
	{
		const float X = static_cast<float>(P.X), Y = static_cast<float>(P.Y);
		return std::sqrt(X * X + Y * Y);
	}

	double CourDistance(const FVector2D& A, const FVector2D& B)
	{
		const float X = static_cast<float>(A.X) - static_cast<float>(B.X), Y = static_cast<float>(A.Y) - static_cast<float>(B.Y);
		return std::sqrt(X * X + Y * Y);
	}

	struct FCourPlaced
	{
		FVector2D Pos;
		double Footprint;
	};

	/** `_fits` : hors du centre, dans l'aire de jeu, loin des terrasses et de tout autre élément. */
	bool CourFits(const FVector2D& Pos, double Fp, const std::vector<FCourPlaced>& Placed, const FBSCourRules& R)
	{
		if (CourLength(Pos) - Fp < R.CenterClear)
		{
			return false;
		}
		const double XLimit = (R.bTerraces ? R.TerraceInner : R.HalfSize) - R.MinGap;
		if (std::fabs(Pos.X) + Fp > XLimit || std::fabs(Pos.Y) + Fp > R.HalfSize - R.MinGap)
		{
			return false;
		}
		for (const FCourPlaced& Other : Placed)
		{
			if (CourDistance(Pos, Other.Pos) < Fp + Other.Footprint + R.MinGap)
			{
				return false;
			}
		}
		return true;
	}

	/** `_place` : position libre dans l'anneau ; faux si aucun essai ne tient. */
	bool CourPlace(FBSGameRng& Rng, double Fp, const std::vector<FCourPlaced>& Placed, const FBSCourRules& R, FVector2D& Out)
	{
		const double RMin = R.CenterClear + Fp;
		for (int32 Attempt = 0; Attempt < R.Attempts; ++Attempt)
		{
			const double A = Rng.RangeF(0.0, CourTau);
			const double Radius = Rng.RangeF(RMin, std::fmax(RMin, R.RingMax));
			const FVector2D Pos = CourPolar(A, Radius);
			if (CourFits(Pos, Fp, Placed, R))
			{
				Out = Pos;
				return true;
			}
		}
		return false;
	}

	/** Écart d'un point au plateau d'un dais le long de la normale la plus proche (≤ 0 : sur le plateau). */
	double CourDaisExcess(const FBSCourFeature& F, const FVector2D& P)
	{
		const int32 Sides = F.bOcto ? 8 : 4;
		double Best = -1.0e9;
		for (int32 k = 0; k < Sides; ++k)
		{
			const double A = F.Rot + CourTau * k / Sides;
			Best = std::fmax(Best, (P.X - F.Pos.X) * std::cos(A) + (P.Y - F.Pos.Y) * std::sin(A));
		}
		return Best - F.TopHalf;
	}

	double CourRamp(double Excess, double Run, double Height)
	{
		return Excess >= Run ? 0.0 : Height * (1.0 - FMath::Clamp(Excess / std::fmax(Run, 1.0e-6), 0.0, 1.0));
	}

	void CourColor(const FBSFlatJson& Json, const FString& Key, const TCHAR* Fallback, FBSRadomeRgb& Out)
	{
		FString Hex;
		if (!Json.Text(Key, Hex) || !FBSRadomeRgb::ParseHex(Hex, Out))
		{
			FBSRadomeRgb::ParseHex(Fallback, Out);
		}
	}

	FVector CourVec3(const FBSFlatJson& Json, const FString& Key, const FVector& Default)
	{
		const TArray<float> V = Json.Numbers(Key);
		return V.Num() >= 3 ? FVector(CourExact(V[0]), CourExact(V[1]), CourExact(V[2])) : Default;
	}

	TArray<FVector2D> CourPoints(const FBSFlatJson& Json, const FString& Key)
	{
		TArray<FVector2D> Out;
		for (int32 i = 0; i < Json.ArrayNum(Key); ++i)
		{
			const TArray<float> P = Json.Numbers(FBSFlatJson::Key(Key, i));
			if (P.Num() >= 2)
			{
				Out.Add(FVector2D(CourExact(P[0]), CourExact(P[1])));
			}
		}
		return Out;
	}

	void CourReadRules(const FBSFlatReader& R, FBSCourRules& C)
	{
		const FBSFlatJson& J = R.Raw();
		auto Need = [&R](const TCHAR* Key) { return CourExact(R.Num(Key)); };
		C.HalfSize = Need(TEXT("half_size"));
		C.GridStep = Need(TEXT("grid_step"));
		C.CenterClear = Need(TEXT("center_clear_radius"));
		C.RingMax = Need(TEXT("feature_ring_max"));
		C.MinGap = Need(TEXT("min_gap"));
		C.MaxSlopeDeg = Need(TEXT("max_slope_deg"));
		C.Attempts = R.Int(TEXT("attempts"));
		C.DaisMin = R.Int(TEXT("daises.count_min"));
		C.DaisMax = R.Int(TEXT("daises.count_max"));
		C.DaisSteps = FMath::Max(R.Int(TEXT("daises.steps")), 1);
		C.DaisTopMin = Need(TEXT("daises.top_min"));
		C.DaisTopMax = Need(TEXT("daises.top_max"));
		C.DaisHeightMin = Need(TEXT("daises.height_min"));
		C.DaisHeightMax = Need(TEXT("daises.height_max"));
		C.DaisTread = Need(TEXT("daises.tread"));
		C.PitMin = R.Int(TEXT("pits.count_min"));
		C.PitMax = R.Int(TEXT("pits.count_max"));
		C.PitRadiusMin = Need(TEXT("pits.radius_min"));
		C.PitRadiusMax = Need(TEXT("pits.radius_max"));
		C.PitDepthMin = Need(TEXT("pits.depth_min"));
		C.PitDepthMax = Need(TEXT("pits.depth_max"));
		C.PitRim = Need(TEXT("pits.rim"));
		C.PlinthCount = R.Int(TEXT("plinths.count"));
		C.PlinthSize = CourVec3(J, TEXT("plinths.size"), C.PlinthSize);
		C.PlinthRadiusMin = Need(TEXT("plinths.radius_min"));
		C.PlinthRadiusMax = Need(TEXT("plinths.radius_max"));
		C.StumpMin = R.Int(TEXT("stumps.count_min"));
		C.StumpMax = R.Int(TEXT("stumps.count_max"));
		C.StumpRadius = Need(TEXT("stumps.radius"));
		C.StumpHeightMin = Need(TEXT("stumps.height_min"));
		C.StumpHeightMax = Need(TEXT("stumps.height_max"));
		C.bTerraces = J.HasObject(TEXT("terraces"));
		C.TerraceSteps = FMath::Max(R.OptInt(TEXT("terraces.steps"), C.TerraceSteps), 1);
		C.TerraceHeight = CourExact(R.Opt(TEXT("terraces.height"), static_cast<float>(C.TerraceHeight)));
		C.TerraceTread = CourExact(R.Opt(TEXT("terraces.tread"), static_cast<float>(C.TerraceTread)));
		C.TerraceInner = CourExact(R.Opt(TEXT("terraces.inner_edge"), static_cast<float>(C.TerraceInner)));
		C.TerraceHalfLength = CourExact(R.Opt(TEXT("terraces.half_length"), static_cast<float>(C.TerraceHalfLength)));
	}

	/** Lumière peinte de la Cour (`_apply_painted`), puis ambiance et profil communs (`ArenaGrade.apply`). */
	void CourReadLook(const FBSFlatReader& R, const FBSFlatJson& Grade, const FBSFlatJson& Render, FBSCourLook& L)
	{
		const FBSFlatJson& J = R.Raw();
		const FString P = L.bDay ? TEXT("lighting_peint_jour.") : TEXT("lighting_peint.");
		auto K = [&P](const TCHAR* Field) { return P + Field; };
		// La nuit donne l'astre dans son profil peint ; le jour, dans lighting_jour
		L.StarRotationDeg = CourVec3(J, K(TEXT("moon_rotation_deg")),
			CourVec3(J, TEXT("lighting_jour.sun_rotation_deg"), L.StarRotationDeg));
		CourColor(J, K(TEXT("moon_color")), TEXT("#C2D2FF"), L.StarColor);
		L.StarEnergy = R.Num(K(TEXT("moon_energy")));
		L.StarSoftDeg = R.Opt(K(TEXT("moon_soft_deg")), L.StarSoftDeg);
		CourColor(J, K(TEXT("ambient_color")), TEXT("#5E6B85"), L.AmbientColor);
		L.AmbientEnergy = R.Num(K(TEXT("ambient_energy")));
		CourColor(J, K(TEXT("rim_color")), TEXT("#FFDDB8"), L.RimColor);
		L.RimEnergy = R.Num(K(TEXT("rim_energy")));
		L.RimElevationDeg = R.Opt(K(TEXT("rim_elevation_deg")), L.RimElevationDeg);
		CourColor(J, K(TEXT("hero_light_color")), TEXT("#DCE6FF"), L.HeroColor);
		L.HeroEnergy = R.Num(K(TEXT("hero_light_energy")));
		L.HeroRange = R.Opt(K(TEXT("hero_light_range")), L.HeroRange);
		L.HeroOffset = CourVec3(J, K(TEXT("hero_light_offset")), L.HeroOffset);
		CourColor(J, K(TEXT("brazier_color")), TEXT("#FF9A4D"), L.BrazierColor);
		L.BrazierEnergy = R.Num(K(TEXT("brazier_energy")));
		L.BrazierRange = R.Opt(K(TEXT("brazier_range")), L.BrazierRange);
		CourColor(J, K(TEXT("focal_color")), TEXT("#A8E6FF"), L.FocalColor);
		L.FocalEnergy = R.Num(K(TEXT("focal_energy")));
		L.FocalRange = R.Opt(K(TEXT("focal_range")), L.FocalRange);
		L.CandleEnergy = R.Num(K(TEXT("candle_energy")));
		L.VignetteAlpha = R.Opt(K(TEXT("vignette_alpha")), L.VignetteAlpha);
		CourColor(J, K(TEXT("vol_fog_albedo")), TEXT("#8C9ABF"), L.VolFogAlbedo);

		// ambiance commune à toutes les arènes, surchargée par le profil du moment
		const FString Id = L.bDay ? TEXT("profiles.day.") : TEXT("profiles.night.");
		auto Mood = [&Grade, &Id](const TCHAR* Field, float Default)
		{
			return Grade.NumberOr(Id + TEXT("ambiance.") + Field, Grade.NumberOr(FString(TEXT("ambiance.")) + Field, Default));
		};
		L.GlowIntensity = Mood(TEXT("glow_intensity"), L.GlowIntensity);
		L.GlowThreshold = Mood(TEXT("glow_threshold"), L.GlowThreshold);
		L.SsaoRadius = Mood(TEXT("ssao_radius"), L.SsaoRadius);
		L.SsaoIntensity = Mood(TEXT("ssao_intensity"), L.SsaoIntensity);
		L.VolFogAnisotropy = Mood(TEXT("vol_fog_anisotropy"), L.VolFogAnisotropy);
		L.VolFogLength = Mood(TEXT("vol_fog_length"), L.VolFogLength);
		L.Contrast = Mood(TEXT("contrast"), L.Contrast);
		L.Exposure = Grade.NumberOr(TEXT("tonemap.exposure"), L.Exposure);
		if (Grade.Has(Id + TEXT("vol_fog_albedo")))
		{
			CourColor(Grade, Id + TEXT("vol_fog_albedo"), TEXT("#A7BFDC"), L.VolFogAlbedo);
		}
		// brume : le jour a la sienne dans les données ; celle de la nuit est écrite dans arena_look.gd (_dress_environment)
		if (L.bDay)
		{
			CourColor(Render, TEXT("jour.fog_color"), TEXT("#A2ADBF"), L.FogColor);   // les données de Godot tirent sur le mauve, réservé à la Faille
			L.StarRotationDeg = CourVec3(Render, TEXT("jour.sun_rotation_deg"), L.StarRotationDeg);
			L.StarEnergy = Render.NumberOr(TEXT("jour.moon_energy"), L.StarEnergy);
			L.StarSoftDeg = Render.NumberOr(TEXT("jour.moon_soft_deg"), L.StarSoftDeg);
			L.FogStartM = Render.NumberOr(TEXT("jour.fog_start_m"), L.FogStartM);
			L.VolFogScale = Render.NumberOr(TEXT("jour.vol_fog_scale"), L.VolFogScale);
			L.FogDensity = FMath::Max(R.Opt(TEXT("lighting_jour.fog_density"), 0.0018f), Grade.NumberOr(Id + TEXT("fog_density_min"), 0.f));
		}
		else
		{
			CourColor(Render, TEXT("nuit.fog_color"), TEXT("#30333D"), L.FogColor);
			L.FogDensity = Render.NumberOr(TEXT("nuit.fog_density"), L.FogDensity);
		}
		L.FogTopM = Render.NumberOr(TEXT("fog_top_m"), L.FogTopM);
	}

	/** Observatoire : sa lumière et ses points sont dans sa scène Godot, recopiés dans arena_render_cour.json. */
	void CourReadObservatory(const FBSFlatReader& Rr, const FBSFlatJson& Grade, FBSCourLayout& Out, TArray<FString>& Errors)
	{
		const FBSFlatJson& J = Rr.Raw();
		const FString P(TEXT("observatoire."));
		auto K = [&P](const TCHAR* Field) { return P + Field; };
		FBSCourLook& L = Out.Look;
		L.StarRotationDeg = CourVec3(J, K(TEXT("moon_rotation_deg")), FVector(-50, 35, 0));
		CourColor(J, K(TEXT("moon_color")), TEXT("#D6D4FF"), L.StarColor);
		L.StarEnergy = Rr.Num(K(TEXT("moon_energy")));
		CourColor(J, K(TEXT("ambient_color")), TEXT("#8C8AB0"), L.AmbientColor);
		L.AmbientEnergy = Rr.Num(K(TEXT("ambient_energy")));
		CourColor(J, K(TEXT("rim_color")), TEXT("#C9C6E8"), L.RimColor);
		L.RimEnergy = Rr.Opt(K(TEXT("rim_energy")), 0.5f);
		CourColor(J, K(TEXT("hero_light_color")), TEXT("#DCE6FF"), L.HeroColor);
		L.HeroEnergy = Rr.Opt(K(TEXT("hero_light_energy")), 1.2f);
		CourColor(J, K(TEXT("focal_color")), TEXT("#A8E6FF"), L.FocalColor);
		L.FocalEnergy = Rr.Opt(K(TEXT("focal_energy")), 0.f);
		L.FocalRange = Rr.Opt(K(TEXT("focal_range")), 30.f);
		CourColor(J, K(TEXT("brazier_color")), TEXT("#FF9A4D"), L.BrazierColor);
		L.BrazierEnergy = Rr.Opt(K(TEXT("brazier_energy")), 0.f);
		L.BrazierRange = Rr.Opt(K(TEXT("brazier_range")), 12.f);
		CourColor(J, K(TEXT("fog_color")), TEXT("#474761"), L.FogColor);
		L.FogDensity = Rr.Num(K(TEXT("fog_density")));
		L.VolFogAlbedo = L.FogColor;
		L.Exposure = Rr.Num(K(TEXT("exposure")));
		L.GlowIntensity = Rr.Opt(K(TEXT("glow_intensity")), 0.6f);
		L.Contrast = Grade.NumberOr(TEXT("ambiance.contrast"), L.Contrast);
		L.VignetteAlpha = Rr.Opt(K(TEXT("vignette_alpha")), 0.35f);
		L.FogTopM = J.NumberOr(TEXT("fog_top_m"), L.FogTopM);
		Out.ObsHalf = CourExact(Rr.Num(K(TEXT("inner_half"))));
		Out.ObsPlinths = CourPoints(J, K(TEXT("plinths")));
		Out.ObsPlinthRadius = CourExact(Rr.Num(K(TEXT("plinth_radius"))));
		Out.ObsPlinthHeight = CourExact(Rr.Num(K(TEXT("plinth_height"))));
		Out.HeroSpawns = CourPoints(J, K(TEXT("hero_spawns")));
		Out.EnemySpawns = CourPoints(J, K(TEXT("enemy_spawns")));
		if (Out.HeroSpawns.Num() == 0 || Out.EnemySpawns.Num() == 0)
		{
			Errors.Add(TEXT("arena_render_cour.json > observatoire : points de départ manquants"));
		}
	}
}

// --- Éléments -------------------------------------------------------------------------------------------------------

double FBSCourFeature::Footprint() const
{
	switch (Kind)
	{
	case EBSCourFeature::Dais: return (TopHalf + Run) * (bOcto ? 1.0 : std::sqrt(2.0));
	case EBSCourFeature::Pit: return Radius + Rim;
	case EBSCourFeature::Plinth: return BSCourLayoutImpl::CourLength(FVector2D(Size.X, Size.Z)) * 0.5;
	case EBSCourFeature::Stump: return Radius;
	default: return 0.0;
	}
}

double FBSCourFeature::SlopeDeg() const
{
	switch (Kind)
	{
	case EBSCourFeature::Dais:
	case EBSCourFeature::Terrace: return BSCourLayoutImpl::CourDeg(std::atan2(Height, Run));
	case EBSCourFeature::Pit: return BSCourLayoutImpl::CourDeg(std::atan2(Depth, Rim));
	default: return 0.0;
	}
}

TArray<FVector2D> FBSCourFeature::DaisOutline(double Offset) const
{
	using namespace BSCourLayoutImpl;
	TArray<FVector2D> Pts;
	const double Half = TopHalf + Offset;
	const int32 Sides = bOcto ? 8 : 4;
	// sommets d'un polygone régulier d'apothème Half ; le carré commence comme Godot au coin (−1, −1)
	const double R = Half / std::cos(CourPi / Sides);
	const double First = bOcto ? CourPi / 8.0 : -CourPi * 0.75;
	for (int32 k = 0; k < Sides; ++k)
	{
		const double A = Rot + First + CourTau * k / Sides;
		Pts.Add(FVector2D(Pos.X + std::cos(A) * R, Pos.Y + std::sin(A) * R));
	}
	return Pts;
}

TArray<FVector2D> FBSCourFeature::TerraceOutline(double InSide, double XIn, double XOut, double HalfZ)
{
	const double A = std::fmin(InSide * XIn, InSide * XOut), B = std::fmax(InSide * XIn, InSide * XOut);
	return {FVector2D(A, -HalfZ), FVector2D(B, -HalfZ), FVector2D(B, HalfZ), FVector2D(A, HalfZ)};
}

// --- Tirage du relief -------------------------------------------------------------------------------------------------

uint64 FBSCourLayout::ReliefSeedOf(uint64 MasterSeed)
{
	return FBSRngStreams::DeriveSeed(MasterSeed, TEXT("arena"), 0);
}

void FBSCourLayout::Generate(uint64 InReliefSeed)
{
	using namespace BSCourLayoutImpl;
	Features.Reset();
	ReliefSeed = InReliefSeed;
	if (IsObservatory())
	{
		return;
	}
	const FBSCourRules& R = Rules;
	FBSGameRng Rng(InReliefSeed);
	std::vector<FCourPlaced> Placed;
	if (R.bTerraces)
	{
		for (const double S : {-1.0, 1.0})
		{
			FBSCourFeature& F = Features.AddDefaulted_GetRef();
			F.Kind = EBSCourFeature::Terrace;
			F.Side = S;
			F.InnerEdge = R.TerraceInner;
			F.Height = R.TerraceHeight;
			F.Steps = R.TerraceSteps;
			F.Run = R.TerraceSteps * R.TerraceTread;
			F.HalfLength = R.TerraceHalfLength;
		}
	}
	// Chaque tirage est rangé dans une variable : l'ordre des appels est celui de Godot, quel que soit le compilateur
	const double BaseAngle = Rng.RangeF(0.0, CourTau);
	const double PlinthFp = CourLength(FVector2D(R.PlinthSize.X, R.PlinthSize.Z)) * 0.5;
	for (int32 i = 0; i < R.PlinthCount; ++i)
	{
		for (int32 Attempt = 0; Attempt < R.Attempts; ++Attempt)
		{
			const double Sway = Rng.RangeF(-0.35, 0.35);
			const double A = BaseAngle + CourPi * i + Sway;
			const double Radius = Rng.RangeF(R.PlinthRadiusMin, R.PlinthRadiusMax);
			const FVector2D Pos = CourPolar(A, Radius);
			if (!CourFits(Pos, PlinthFp, Placed, R))
			{
				continue;
			}
			const double Twist = Rng.RangeF(-0.2, 0.2);
			FBSCourFeature& F = Features.AddDefaulted_GetRef();
			F.Kind = EBSCourFeature::Plinth;
			F.Pos = Pos;
			F.Size = R.PlinthSize;
			F.Rot = -A + CourPi * 0.5 + Twist;
			Placed.push_back({Pos, PlinthFp});
			break;
		}
	}
	const double SlopeTan = std::tan(CourRad(R.MaxSlopeDeg));
	const int32 Daises = Rng.IntRange(R.DaisMin, R.DaisMax);
	for (int32 i = 0; i < Daises; ++i)
	{
		FBSCourFeature F;
		F.Kind = EBSCourFeature::Dais;
		F.Steps = R.DaisSteps;
		F.Run = R.DaisSteps * R.DaisTread;
		F.TopHalf = Rng.RangeF(R.DaisTopMin, R.DaisTopMax) * 0.5;
		F.Height = std::fmin(Rng.RangeF(R.DaisHeightMin, R.DaisHeightMax), F.Run * SlopeTan);
		F.bOcto = Rng.Chance(0.5);
		F.Rot = Rng.RangeF(0.0, CourPi * 0.5);
		if (CourPlace(Rng, F.Footprint(), Placed, R, F.Pos))
		{
			Features.Add(F);
			Placed.push_back({F.Pos, F.Footprint()});
		}
	}
	const int32 Pits = Rng.IntRange(R.PitMin, R.PitMax);
	for (int32 i = 0; i < Pits; ++i)
	{
		FBSCourFeature F;
		F.Kind = EBSCourFeature::Pit;
		F.Radius = Rng.RangeF(R.PitRadiusMin, R.PitRadiusMax);
		F.Depth = Rng.RangeF(R.PitDepthMin, R.PitDepthMax);
		F.Rim = std::fmax(R.PitRim, F.Depth / SlopeTan);
		if (CourPlace(Rng, F.Footprint(), Placed, R, F.Pos))
		{
			Features.Add(F);
			Placed.push_back({F.Pos, F.Footprint()});
		}
	}
	const int32 Stumps = Rng.IntRange(R.StumpMin, R.StumpMax);
	for (int32 i = 0; i < Stumps; ++i)
	{
		FBSCourFeature F;
		F.Kind = EBSCourFeature::Stump;
		F.Radius = R.StumpRadius;
		F.Height = Rng.RangeF(R.StumpHeightMin, R.StumpHeightMax);
		F.Rot = Rng.RangeF(0.0, CourTau);
		if (CourPlace(Rng, F.Radius, Placed, R, F.Pos))
		{
			Features.Add(F);
			Placed.push_back({F.Pos, F.Radius});
		}
	}
}

int32 FBSCourLayout::ClearBossWay()
{
	if (!Door.bPresent)
	{
		return 0;
	}
	// le boss sort droit devant lui et combat toujours à la même place : on retire le peu de relief qui se trouve sous son corps
	constexpr double Body = 2.55, StepM = 0.1;
	FBSCourLayout Alone = *this;
	int32 Removed = 0;
	for (int32 i = Features.Num() - 1; i >= 0; --i)
	{
		if (Features[i].Kind == EBSCourFeature::Terrace)
		{
			continue;
		}
		Alone.Features.Reset();
		Alone.Features.Add(Features[i]);
		bool bBlocks = false;
		for (double X = Rules.TerraceInner; !bBlocks && X > Door.FightX - StepM; X -= StepM)
		{
			const FVector2D P(FMath::Max(X, Door.FightX), Door.AlongM);
			bBlocks = !Alone.IsOpen(P, Body) || !Alone.CanStand(P, Body);
		}
		if (bBlocks)
		{
			Features.RemoveAt(i);
			++Removed;
		}
	}
	return Removed;
}

// --- Sol et passages --------------------------------------------------------------------------------------------------

double FBSCourLayout::GroundHeight(const FVector2D& P) const
{
	double Y = 0.0;
	for (const FBSCourFeature& F : Features)
	{
		if (F.Kind != EBSCourFeature::Pit)
		{
			continue;
		}
		const double D = BSCourLayoutImpl::CourDistance(P, F.Pos);
		if (D < F.Radius + F.Rim)
		{
			Y = std::fmin(Y, -F.Depth * (1.0 - FMath::Clamp((D - F.Radius) / F.Rim, 0.0, 1.0)));
		}
	}
	return Y;
}

double FBSCourLayout::WalkHeight(const FVector2D& P) const
{
	using namespace BSCourLayoutImpl;
	const double Ground = GroundHeight(P);
	double Y = 0.0;
	for (const FBSCourFeature& F : Features)
	{
		if (F.Kind == EBSCourFeature::Dais)
		{
			Y = std::fmax(Y, CourRamp(CourDaisExcess(F, P), F.Run, F.Height));
		}
		else if (F.Kind == EBSCourFeature::Terrace)
		{
			const double In = F.InnerEdge + F.Run - F.Side * P.X;
			const double End = std::fabs(P.Y) - F.HalfLength;
			Y = std::fmax(Y, CourRamp(std::fmax(In, End), F.Run, F.Height));
		}
	}
	// Hors d'une rampe, le sol nu : un dais ailleurs dans la cour ne comble pas le bassin
	return Y > 0.0 ? Y : Ground;
}

bool FBSCourLayout::IsOpen(const FVector2D& P, double Radius) const
{
	const double Limit = InnerHalf() - Radius;
	if (std::fabs(P.X) > Limit || std::fabs(P.Y) > Limit)
	{
		return false;
	}
	for (const FVector2D& C : ObsPlinths)
	{
		if ((P - C).Size() < ObsPlinthRadius + Radius)
		{
			return false;
		}
	}
	for (const FBSCourFeature& F : Features)
	{
		if (F.Kind == EBSCourFeature::Plinth && FBSRadomeLayout::FootprintDistance(P, F.Pos, F.Rot, F.Size) < Radius)
		{
			return false;
		}
		if (F.Kind == EBSCourFeature::Stump && (P - F.Pos).Size() < F.Radius + Radius)
		{
			return false;
		}
	}
	return true;
}

double FBSCourLayout::ReachableRatio(double Cell, double Radius) const
{
	const int32 N = static_cast<int32>(std::floor(InnerHalf() / Cell));
	const int32 Side = 2 * N + 1;
	std::vector<uint8> Open(static_cast<size_t>(Side) * Side, 0);
	int32 Total = 0;
	for (int32 i = 0; i < Side * Side; ++i)
	{
		if (IsOpen(FVector2D((i % Side - N) * Cell, (i / Side - N) * Cell), Radius))
		{
			Open[static_cast<size_t>(i)] = 1;
			++Total;
		}
	}
	const int32 Start = N * Side + N;
	if (Total == 0 || Open[static_cast<size_t>(Start)] == 0)
	{
		return 0.0;
	}
	std::vector<int32> Stack = {Start};
	Open[static_cast<size_t>(Start)] = 2;
	int32 Seen = 0;
	while (!Stack.empty())
	{
		const int32 C = Stack.back();
		Stack.pop_back();
		++Seen;
		const int32 Cx = C % Side, Cy = C / Side;
		const int32 Next[4][2] = {{Cx + 1, Cy}, {Cx - 1, Cy}, {Cx, Cy + 1}, {Cx, Cy - 1}};
		for (const auto& Q : Next)
		{
			const int32 At = Q[1] * Side + Q[0];
			if (Q[0] >= 0 && Q[1] >= 0 && Q[0] < Side && Q[1] < Side && Open[static_cast<size_t>(At)] == 1)
			{
				Open[static_cast<size_t>(At)] = 2;
				Stack.push_back(At);
			}
		}
	}
	return static_cast<double>(Seen) / Total;
}

TArray<FVector2D> FBSCourLayout::SlabPoints() const
{
	TArray<FVector2D> Out;
	if (!bGateSlabs)
	{
		return Out;
	}
	const double Corner = std::sqrt(SlabSize.X * SlabSize.X + SlabSize.Z * SlabSize.Z) * 0.5;
	for (const FVector2D& G : GatePoints)
	{
		if (G.Size() < SlabMinRadius || std::fabs(G.X) > InnerHalf() - 1.0 || std::fabs(G.Y) > InnerHalf() - 1.0)
		{
			continue;
		}
		bool bFlat = true;
		for (const FBSCourFeature& F : Features)
		{
			bFlat = bFlat && (F.Kind == EBSCourFeature::Terrace || (G - F.Pos).Size() >= F.Footprint() + Corner);
		}
		if (bFlat)
		{
			Out.Add(G);
		}
	}
	return Out;
}

FVector2D FBSCourLayout::BossEntry() const
{
	if (!Door.bPresent)
	{
		return FVector2D(0.0, -InnerHalf() + 8.0);
	}
	// corps entier d'abord ; si une estrade serre trop la terrasse, les pieds au moins à plat
	constexpr double Body = 2.55, Feet = 1.2, StepM = 0.25;
	for (const double Clear : {Body, Feet})
	{
		for (int32 k = 0; k < 40; ++k)   // au pire 10 m plus près du centre
		{
			const FVector2D P(Door.FightX - k * StepM, Door.AlongM);
			if (IsOpen(P, Body) && CanStand(P, Clear))
			{
				return P;
			}
		}
	}
	return FVector2D(Door.FightX, Door.AlongM);
}

bool FBSCourLayout::CanStand(const FVector2D& P, double Radius) const
{
	constexpr double Feet = 1.2, Slack = 0.05, Rim = 0.25;   // au bord du corps, un bas de rampe passe sous lui
	if (std::fabs(WalkHeight(P)) > Slack)
	{
		return false;
	}
	for (int32 k = 0; k < 24; ++k)
	{
		const double A = 6.283185307179586 * k / 24.0;
		const FVector2D Dir(std::cos(A), std::sin(A));
		if (std::fabs(WalkHeight(P + Dir * Feet)) > Slack || WalkHeight(P + Dir * (Radius * 0.7)) > Slack || WalkHeight(P + Dir * Radius) > Rim)
		{
			return false;
		}
	}
	return true;
}

// --- Lecture ----------------------------------------------------------------------------------------------------------

const TCHAR* FBSCourLayout::MapIdOf(EBSCourPlace InPlace)
{
	return InPlace == EBSCourPlace::Nuit ? TEXT("cour") : (InPlace == EBSCourPlace::Jour ? TEXT("cour_jour") : TEXT("astres_morts"));
}

bool FBSCourLayout::PlaceOf(const FString& MapId, EBSCourPlace& Out)
{
	for (const EBSCourPlace P : {EBSCourPlace::Nuit, EBSCourPlace::Jour, EBSCourPlace::Observatoire})
	{
		if (MapId == MapIdOf(P))
		{
			Out = P;
			return true;
		}
	}
	return false;
}

bool FBSCourLayout::Parse(EBSCourPlace InPlace, const FBSFlatJson& Arena, const FBSFlatJson& Waves, const FBSFlatJson& Maps,
	const FBSFlatJson& Grade, const FBSFlatJson& Render, FBSCourLayout& Out, TArray<FString>& OutErrors)
{
	using namespace BSCourLayoutImpl;
	const int32 Before = OutErrors.Num();
	Out = FBSCourLayout();
	Out.Place = InPlace;
	const FBSFlatReader R(Arena, TEXT("arena_layout.json"), OutErrors);
	const FBSFlatReader Rr(Render, TEXT("arena_render_cour.json"), OutErrors);
	CourReadRules(R, Out.Rules);

	// portes des vagues : base de la Cour, surcharge de la carte si elle en a une
	const FString Over = FString(TEXT("maps.")) + MapIdOf(InPlace) + TEXT(".arena_overrides.");
	auto Wave = [&Waves, &Maps, &Over](const TCHAR* Key, float Default)
	{
		return CourExact(Maps.NumberOr(Over + Key, Waves.NumberOr(Key, Default)));
	};
	Out.GatePoints = CourPoints(Maps, Over + TEXT("gate_points"));
	if (Out.GatePoints.Num() == 0)
	{
		Out.GatePoints = CourPoints(Waves, TEXT("gate_points"));
	}
	if (Out.GatePoints.Num() == 0)
	{
		OutErrors.Add(TEXT("arena_waves.json > gate_points : aucun point"));
	}
	Out.ArenaHalf = Wave(TEXT("arena_half_size"), 27.f);
	Out.bGateSlabs = Wave(TEXT("gate_slabs.enabled"), 0.f) > 0.0;
	Out.SlabMinRadius = Wave(TEXT("gate_slabs.min_radius"), 18.f);
	Out.SlabSize = FVector(Wave(TEXT("gate_slabs.width"), 3.2f), FMath::Clamp(Wave(TEXT("gate_slabs.height"), 0.06f), 0.01, 0.09),
		Wave(TEXT("gate_slabs.depth"), 1.6f));
	CourColor(Waves, TEXT("gate_slabs.tint"), TEXT("#4a4d52"), Out.SlabTint);
	CourColor(Waves, TEXT("gate_slabs.inlay_color"), TEXT("#6b5a3e"), Out.SlabInlay);

	Out.Look.bDay = InPlace == EBSCourPlace::Jour;
	if (InPlace == EBSCourPlace::Observatoire)
	{
		CourReadObservatory(Rr, Grade, Out, OutErrors);
		return OutErrors.Num() == Before;
	}
	CourReadLook(R, Grade, Render, Out.Look);
	// arena.tscn : le héros part au centre ; la coopération l'entoure à 2 m
	Out.HeroSpawns = CourPoints(Render, TEXT("hero_spawns"));
	if (Out.HeroSpawns.Num() == 0)
	{
		Out.HeroSpawns.Add(FVector2D(0, 0));
	}
	const FString Gallery = Arena.TextOr(TEXT("boss_door.gallery"), FString());
	if (Gallery == TEXT("Est"))
	{
		constexpr double BayM = 6.0, GalleryM = 54.0;
		Out.Door.bPresent = true;
		// repère de la galerie Est (tournée de +90°) : x local de Godot = −z du monde
		Out.Door.AlongM = -(-GalleryM * 0.5 + (Arena.IntOr(TEXT("boss_door.bay"), 0) + 0.5) * BayM);
		Out.Door.SillX = CourExact(Render.NumberOr(TEXT("door.sill_x"), 39.3f));
		Out.Door.FightX = CourExact(Render.NumberOr(TEXT("door.fight_x"), 23.6f));
	}
	else if (!Gallery.IsEmpty())
	{
		OutErrors.Add(TEXT("arena_layout.json > boss_door.gallery : seule la galerie Est a son portail dans Unreal"));
	}
	return OutErrors.Num() == Before;
}

FBSCourCalibration FBSCourCalibration::Parse(const FBSFlatJson& Json)
{
	FBSCourCalibration C;
	C.ExposureEV = Json.NumberOr(TEXT("exposure_ev"), C.ExposureEV);
	C.StarLuxPerEnergy = Json.NumberOr(TEXT("star_lux_per_energy"), C.StarLuxPerEnergy);
	C.RimLuxPerEnergy = Json.NumberOr(TEXT("rim_lux_per_energy"), C.RimLuxPerEnergy);
	C.HeroCdPerEnergy = Json.NumberOr(TEXT("hero_cd_per_energy"), C.HeroCdPerEnergy);
	C.BrazierCdPerEnergy = Json.NumberOr(TEXT("brazier_cd_per_energy"), C.BrazierCdPerEnergy);
	C.FocalCdPerEnergy = Json.NumberOr(TEXT("focal_cd_per_energy"), C.FocalCdPerEnergy);
	C.CandleCdPerEnergy = Json.NumberOr(TEXT("candle_cd_per_energy"), C.CandleCdPerEnergy);
	C.SkyLightPerEnergy = Json.NumberOr(TEXT("sky_light_per_energy"), C.SkyLightPerEnergy);
	C.DaySkyGain = Json.NumberOr(TEXT("day_sky_gain"), C.DaySkyGain);
	C.StarSpecular = Json.NumberOr(TEXT("star_specular"), C.StarSpecular);
	C.DaySkyTint.R = Json.NumberOr(TEXT("day_sky_tint.0"), C.DaySkyTint.R);
	C.DaySkyTint.G = Json.NumberOr(TEXT("day_sky_tint.1"), C.DaySkyTint.G);
	C.DaySkyTint.B = Json.NumberOr(TEXT("day_sky_tint.2"), C.DaySkyTint.B);
	C.NightSkyGain = Json.NumberOr(TEXT("night_sky_gain"), C.NightSkyGain);
	C.NightFillLux = Json.NumberOr(TEXT("night_fill_lux"), C.NightFillLux);
	C.DayFillLux = Json.NumberOr(TEXT("day_fill_lux"), C.DayFillLux);
	C.NightCharacterFillLux = Json.NumberOr(TEXT("night_character_fill_lux"), C.NightCharacterFillLux);
	C.DayCharacterFillLux = Json.NumberOr(TEXT("day_character_fill_lux"), C.DayCharacterFillLux);
	C.bBrazierShadows = Json.NumberOr(TEXT("brazier_shadows"), C.bBrazierShadows ? 1.f : 0.f) > 0.5f;
	C.FillElevationDeg = Json.NumberOr(TEXT("fill_elevation_deg"), C.FillElevationDeg);
	C.GalleryCd = Json.NumberOr(TEXT("gallery_cd"), C.GalleryCd);
	C.DayGalleryCd = Json.NumberOr(TEXT("day_gallery_cd"), C.DayGalleryCd);
	C.LastStarCd = Json.NumberOr(TEXT("last_star_cd"), C.LastStarCd);
	C.FogDensityScale = Json.NumberOr(TEXT("fog_density_scale"), C.FogDensityScale);
	C.FogHeightFalloff = Json.NumberOr(TEXT("fog_height_falloff"), C.FogHeightFalloff);
	C.VolumetricExtinctionScale = Json.NumberOr(TEXT("volumetric_extinction_scale"), C.VolumetricExtinctionScale);
	C.BloomScale = Json.NumberOr(TEXT("bloom_scale"), C.BloomScale);
	C.DoorMeshYawDeg = Json.NumberOr(TEXT("door_mesh_yaw_deg"), C.DoorMeshYawDeg);
	C.DoorSpillCd = Json.NumberOr(TEXT("door_spill_cd"), C.DoorSpillCd);
	return C;
}
