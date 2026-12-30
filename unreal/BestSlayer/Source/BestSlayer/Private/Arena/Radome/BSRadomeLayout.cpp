#include "Arena/Radome/BSRadomeLayout.h"

#include <cmath>
#include <vector>

namespace BSRadomeLayoutImpl
{
	constexpr double RadomePi = 3.14159265358979323846;

	double RadomeRad(double Deg) { return Deg * RadomePi / 180.0; }

	int32 RadomeHexDigit(TCHAR C)
	{
		if (C >= TEXT('0') && C <= TEXT('9')) { return static_cast<int32>(C - TEXT('0')); }
		if (C >= TEXT('a') && C <= TEXT('f')) { return static_cast<int32>(C - TEXT('a')) + 10; }
		if (C >= TEXT('A') && C <= TEXT('F')) { return static_cast<int32>(C - TEXT('A')) + 10; }
		return -1;
	}

	/** Couleur « #RRGGBB » ou [r, g, b] à Key ; défaut gardé si la clé manque. */
	void RadomeReadColor(const FBSFlatJson& Json, const FString& File, const FString& Key, FBSRadomeRgb& Out, TArray<FString>& Errors)
	{
		FString Hex;
		if (Json.Text(Key, Hex))
		{
			if (!FBSRadomeRgb::ParseHex(Hex, Out))
			{
				Errors.Add(File + TEXT(" > ") + Key + TEXT(" : couleur illisible"));
			}
			return;
		}
		const TArray<float> C = Json.Numbers(Key);
		if (C.Num() >= 3)
		{
			Out.R = C[0];
			Out.G = C[1];
			Out.B = C[2];
			return;
		}
		Errors.Add(File + TEXT(" > ") + Key + TEXT(" : couleur manquante"));
	}

	FVector RadomeReadVec3(const FBSFlatReader& R, const FString& Key)
	{
		const TArray<float> V = R.Nums(Key, 3);
		return V.Num() >= 3 ? FVector(V[0], V[1], V[2]) : FVector(0, 0, 0);
	}

	/** Triplet facultatif : la valeur par défaut reste si la clé manque. */
	void RadomeOptVec3(const FBSFlatReader& R, const FString& Key, FVector& Value)
	{
		if (R.Raw().ArrayNum(Key) > 0)
		{
			Value = RadomeReadVec3(R, Key);
		}
	}

	TArray<FVector2D> RadomeReadPoints(const FBSFlatReader& R, const FString& Key, TArray<FString>& Errors, const FString& File)
	{
		TArray<FVector2D> Out;
		const int32 Count = R.Raw().ArrayNum(Key);
		for (int32 i = 0; i < Count; ++i)
		{
			const TArray<float> P = R.Nums(FBSFlatJson::Key(Key, i), 2);
			if (P.Num() >= 2)
			{
				Out.Add(FVector2D(P[0], P[1]));
			}
		}
		if (Out.Num() == 0)
		{
			Errors.Add(File + TEXT(" > ") + Key + TEXT(" : aucun point"));
		}
		return Out;
	}

	void RadomeReadDecor(const FBSFlatReader& R, FBSRadomeDecorConfig& D)
	{
		const FBSFlatJson& J = R.Raw();
		auto K = [](const TCHAR* Field) { return FString(TEXT("decor_detail.")) + Field; };
		D.bEnabled = R.OptBool(K(TEXT("enabled")), false);
		// dôme du décor détaillé, sinon celui du blocage (`radome_decor.gd > dome_spec`)
		D.DomeRadius = R.Opt(K(TEXT("dome.radius")), R.Opt(TEXT("dome.radius"), D.DomeRadius));
		D.DomeCenterY = R.Opt(K(TEXT("dome.center_y")), R.Opt(TEXT("dome.center_y"), D.DomeCenterY));
		D.DomeCenterZ = R.Opt(K(TEXT("dome.center_z")), R.Opt(TEXT("dome.center_z"), D.DomeCenterZ));
		D.DomeFrequency = FMath::Clamp(R.OptInt(K(TEXT("dome_frequency")), D.DomeFrequency), 1, 12);
		D.PanelGap = R.Opt(K(TEXT("panel_gap")), D.PanelGap);
		D.PanelThickness = R.Opt(K(TEXT("panel_thickness")), D.PanelThickness);
		D.Strut = R.Opt(K(TEXT("strut")), D.Strut);
		D.BaseHeight = R.Opt(K(TEXT("base_height")), D.BaseHeight);
		D.BaseDepth = R.Opt(K(TEXT("base_depth")), D.BaseDepth);
		D.bBreach = J.HasObject(K(TEXT("breach")));
		D.BreachAzimuth = R.Opt(K(TEXT("breach.azimuth")), D.BreachAzimuth);
		D.BreachHalfWidth = R.Opt(K(TEXT("breach.half_width")), D.BreachHalfWidth);
		D.BreachMinEl = R.Opt(K(TEXT("breach.min_el")), D.BreachMinEl);
		D.BreachMaxEl = R.Opt(K(TEXT("breach.max_el")), D.BreachMaxEl);
		D.TornMarginDeg = R.Opt(K(TEXT("torn_margin_deg")), D.TornMarginDeg);
		D.MastHeight = R.Opt(K(TEXT("mast_height")), D.MastHeight);
		D.FloodAngles = J.Numbers(K(TEXT("floodlights.angles")));
		D.FloodOffset = R.Opt(K(TEXT("floodlights.offset")), D.FloodOffset);
		D.FloodHeight = R.Opt(K(TEXT("floodlights.height")), D.FloodHeight);
		D.FloodLightDrop = R.Opt(K(TEXT("floodlights.light_drop")), D.FloodLightDrop);
		D.FloodLightInward = R.Opt(K(TEXT("floodlights.light_inward")), D.FloodLightInward);
		D.FloodSpecular = R.Opt(K(TEXT("floodlights.specular")), D.FloodSpecular);
		D.Rocks = R.OptInt(K(TEXT("nature.rocks")), D.Rocks);
		D.Boulders = R.OptInt(K(TEXT("nature.boulders")), D.Boulders);
		D.Tufts = R.OptInt(K(TEXT("nature.tufts")), D.Tufts);
		D.Snow = R.OptInt(K(TEXT("nature.snow")), D.Snow);
		D.NatureOuter = R.Opt(K(TEXT("nature.outer")), D.NatureOuter);
		D.PaverInner = R.Opt(K(TEXT("pavers.inner")), D.PaverInner);
		D.PaverWidth = R.Opt(K(TEXT("pavers.width")), D.PaverWidth);
		D.MountainPeaks = FMath::Clamp(R.OptInt(K(TEXT("mountain_peaks")), D.MountainPeaks), 8, 128);
		D.MountainInner = R.Opt(K(TEXT("mountain_inner")), D.MountainInner);
		D.MountainScaleXZ = R.Opt(K(TEXT("mountain_scale.0")), D.MountainScaleXZ);
		D.MountainScaleY = R.Opt(K(TEXT("mountain_scale.1")), D.MountainScaleY);
		// annexes de la planche, sinon celles du blocage
		const FString AnnexKey = J.HasObject(K(TEXT("annexes"))) ? K(TEXT("annexes")) : FString(TEXT("annexes"));
		for (int32 i = 0; i < J.ArrayNum(AnnexKey); ++i)
		{
			const FString A = FBSFlatJson::Key(AnnexKey, i);
			FBSRadomeAnnex& Annex = D.Annexes.AddDefaulted_GetRef();
			Annex.AngleDeg = R.Num(FBSFlatJson::Key(A, FString(TEXT("angle"))));
			Annex.Distance = R.Num(FBSFlatJson::Key(A, FString(TEXT("distance"))));
			Annex.Size = RadomeReadVec3(R, FBSFlatJson::Key(A, FString(TEXT("size"))));
		}
	}

	void RadomeReadLook(const FBSFlatReader& R, const FBSFlatReader& Gr, FBSRadomeLook& L, TArray<FString>& Errors)
	{
		const FBSFlatJson& J = R.Raw();
		const FString Tod = J.TextOr(TEXT("time_of_day"), TEXT("day"));
		const bool bKnown = Tod == TEXT("dusk") || Tod == TEXT("night");
		L.TimeOfDay = bKnown ? Tod : FString(TEXT("day"));
		const FString Over = FString(TEXT("look_")) + L.TimeOfDay + TEXT(".");
		const FString Base(TEXT("look_aaa."));
		// `radome_look.gd > merged_look` : la clé de l'heure l'emporte, sinon celle du jour
		auto K = [&J, &Over, &Base](const TCHAR* Field)
		{
			const FString O = Over + Field;
			return J.Has(O) || J.HasObject(O) ? O : Base + Field;
		};
		const FString File(TEXT("arena_radome.json"));
		L.SunEnergy = R.Num(K(TEXT("sun_energy")));
		RadomeReadColor(J, File, K(TEXT("sun_color")), L.SunColor, Errors);
		L.SunRotationDeg = RadomeReadVec3(R, K(TEXT("sun_rotation_deg")));
		L.SunSoftDeg = R.Opt(K(TEXT("sun_soft_deg")), L.SunSoftDeg);
		L.RimEnergy = R.Opt(K(TEXT("rim_energy")), 0.f);
		RadomeReadColor(J, File, K(TEXT("rim_color")), L.RimColor, Errors);
		L.RimRotationDeg = RadomeReadVec3(R, K(TEXT("rim_rotation_deg")));
		L.RimSpecular = R.Opt(K(TEXT("rim_specular")), L.RimSpecular);
		RadomeReadColor(J, File, K(TEXT("accent_color")), L.AccentColor, Errors);
		L.AccentRange = R.Num(K(TEXT("accent_range")));
		L.AccentEnergy = R.Num(K(TEXT("accent_energy")));
		L.AmbientEnergy = R.Num(K(TEXT("ambient_energy")));
		L.Contrast = R.Num(K(TEXT("contrast")));
		L.Saturation = R.Num(K(TEXT("saturation")));
		L.GlowIntensity = R.Num(K(TEXT("glow_intensity")));
		L.GlowThreshold = R.Num(K(TEXT("glow_threshold")));
		L.SsaoRadius = R.Opt(K(TEXT("ssao_radius")), L.SsaoRadius);
		L.SsaoIntensity = R.Opt(K(TEXT("ssao_intensity")), L.SsaoIntensity);
		L.VolFogAnisotropy = R.Opt(K(TEXT("vol_fog_anisotropy")), L.VolFogAnisotropy);
		L.VolFogLength = R.Opt(K(TEXT("vol_fog_length")), L.VolFogLength);
		L.SunFogEnergy = R.Opt(K(TEXT("sun_fog_energy")), L.SunFogEnergy);
		RadomeReadColor(J, File, K(TEXT("vol_fog_albedo")), L.VolFogAlbedo, Errors);

		const FString Atmosphere = K(TEXT("atmosphere"));
		for (int32 i = 0; i < J.ArrayNum(Atmosphere); ++i)
		{
			const FString S = FBSFlatJson::Key(Atmosphere, i);
			auto Field = [&S](const TCHAR* Name) { return FBSFlatJson::Key(S, FString(Name)); };
			FBSRadomeMotes& M = L.Atmosphere.AddDefaulted_GetRef();
			M.Name = J.TextOr(Field(TEXT("node")), TEXT("Particules"));
			M.Amount = R.OptInt(Field(TEXT("amount")), M.Amount);
			M.Lifetime = R.Opt(Field(TEXT("lifetime")), M.Lifetime);
			// facultatifs, comme dans arena_atmosphere.gd : un décor incomplet ne doit pas vider l'arène
			RadomeOptVec3(R, Field(TEXT("center")), M.Center);
			RadomeOptVec3(R, Field(TEXT("extents")), M.Extents);
			RadomeOptVec3(R, Field(TEXT("drift")), M.Drift);
			M.SpreadDeg = R.Opt(Field(TEXT("spread")), M.SpreadDeg);
			M.Turbulence = R.Opt(Field(TEXT("turbulence")), M.Turbulence);
		}

		// étalonnage : `grade_profile_<heure>`, sinon `grade_profile`
		const FString DayProfile = J.TextOr(TEXT("grade_profile"), TEXT("day"));
		L.GradeProfile = bKnown ? J.TextOr(FString(TEXT("grade_profile_")) + L.TimeOfDay, DayProfile) : DayProfile;
		const FBSFlatJson& G = Gr.Raw();
		const FString P = FString(TEXT("profiles.")) + L.GradeProfile;
		if (!G.HasObject(P))
		{
			Errors.Add(FString(TEXT("arena_grade.json > ")) + P + TEXT(" : profil manquant"));
			return;
		}
		L.bDayZones = G.TextOr(P + TEXT(".telegraph_profile"), L.GradeProfile) == TEXT("day");
		L.Exposure = Gr.Opt(TEXT("tonemap.exposure"), L.Exposure);
		L.Saturation = FMath::Min(L.Saturation, Gr.Opt(P + TEXT(".saturation_cap"), 1.f));
		L.FogDensity = Gr.Opt(P + TEXT(".fog_density_min"), L.FogDensity);
		const FString FogKey = P + TEXT(".fog_color");
		if (G.Has(FogKey))
		{
			RadomeReadColor(G, TEXT("arena_grade.json"), FogKey, L.FogColor, Errors);
		}
		else if (J.Has(K(TEXT("fog_light_color"))))
		{
			RadomeReadColor(J, File, K(TEXT("fog_light_color")), L.FogColor, Errors);
		}
		const FString AlbedoKey = P + TEXT(".vol_fog_albedo");
		if (G.Has(AlbedoKey))
		{
			RadomeReadColor(G, TEXT("arena_grade.json"), AlbedoKey, L.VolFogAlbedo, Errors);
		}
	}
}

// --- Repère ---------------------------------------------------------------------------------------------------------

FVector BSRadomeSpace::ToUnreal(const FVector& Godot)
{
	return DirToUnreal(Godot) * 100.0;
}

FVector BSRadomeSpace::DirToUnreal(const FVector& Godot)
{
	return FVector(-Godot.Z, Godot.X, Godot.Y);
}

FVector2D BSRadomeSpace::Dir(double AngleDeg)
{
	const double A = BSRadomeLayoutImpl::RadomeRad(AngleDeg);
	return FVector2D(std::cos(A), std::sin(A));
}

FVector BSRadomeSpace::RotateY(const FVector& Local, double YawRad)
{
	const double C = std::cos(YawRad), S = std::sin(YawRad);
	return FVector(Local.X * C + Local.Z * S, Local.Y, -Local.X * S + Local.Z * C);
}

double BSRadomeSpace::Hash(double V)
{
	const double H = std::sin(V * 12.9898) * 43758.5453;
	return H - std::floor(H);
}

// --- Couleur --------------------------------------------------------------------------------------------------------

bool FBSRadomeRgb::ParseHex(const FString& Hex, FBSRadomeRgb& Out)
{
	const TCHAR* S = *Hex;
	const int32 Start = Hex.StartsWith(TEXT("#")) ? 1 : 0;
	if (Hex.Len() - Start != 6)
	{
		return false;
	}
	float C[3] = {0.f, 0.f, 0.f};
	for (int32 i = 0; i < 3; ++i)
	{
		const int32 Hi = BSRadomeLayoutImpl::RadomeHexDigit(S[Start + i * 2]);
		const int32 Lo = BSRadomeLayoutImpl::RadomeHexDigit(S[Start + i * 2 + 1]);
		if (Hi < 0 || Lo < 0)
		{
			return false;
		}
		C[i] = static_cast<float>(Hi * 16 + Lo) / 255.f;
	}
	Out.R = C[0];
	Out.G = C[1];
	Out.B = C[2];
	return true;
}

float FBSRadomeRgb::ToLinear(float Channel)
{
	return Channel <= 0.04045f ? Channel / 12.92f : static_cast<float>(std::pow((Channel + 0.055) / 1.055, 2.4));
}

// --- Règles ---------------------------------------------------------------------------------------------------------

double FBSRadomeDecorConfig::GroundRadius() const
{
	const double D = static_cast<double>(DomeRadius) * DomeRadius - static_cast<double>(DomeCenterY) * DomeCenterY;
	return std::sqrt(D > 1.0 ? D : 1.0);
}

double FBSRadomeLayout::WallSegmentLength() const
{
	const double Mid = PlayRadius + WallThickness * 0.5;
	return 2.0 * Mid * std::tan(BSRadomeLayoutImpl::RadomePi / WallSegments) + 0.05;
}

double FBSRadomeLayout::FootprintDistance(const FVector2D& P, const FVector2D& Center, double RotRad, const FVector& Size)
{
	const double Dx = P.X - Center.X, Dy = P.Y - Center.Y;
	const double C = std::cos(RotRad), S = std::sin(RotRad);
	const double Lx = std::fabs(Dx * C - Dy * S) - Size.X * 0.5;
	const double Ly = std::fabs(Dx * S + Dy * C) - Size.Z * 0.5;
	return std::hypot(Lx > 0.0 ? Lx : 0.0, Ly > 0.0 ? Ly : 0.0);
}

double FBSRadomeLayout::BarrierDistance(const FVector2D& P) const
{
	double Best = 1.0e9;
	for (const FBSRadomeBarrier& B : Barriers)
	{
		Best = FMath::Min(Best, FootprintDistance(P, B.Pos, B.RotRad, B.Size));
	}
	return Best;
}

double FBSRadomeLayout::IslandDistance(const FVector2D& P) const
{
	double Best = 1.0e9;
	for (const FBSRadomeIsland& I : Islands)
	{
		Best = FMath::Min(Best, FootprintDistance(P, I.Pos, I.RotRad, I.Size));
	}
	return Best;
}

bool FBSRadomeLayout::IsOpen(const FVector2D& P, double Radius, bool bWithIslands) const
{
	return P.Size() + Radius <= PlayRadius && BarrierDistance(P) >= Radius && (!bWithIslands || IslandDistance(P) >= Radius);
}

double FBSRadomeLayout::PlayArea() const
{
	double Area = BSRadomeLayoutImpl::RadomePi * PlayRadius * PlayRadius;
	for (const FBSRadomeBarrier& B : Barriers)
	{
		Area -= B.Size.X * B.Size.Z;
	}
	return Area;
}

bool FBSRadomeLayout::IsCorridorClear(const FVector2D& From, const FVector2D& To, double Radius) const
{
	const FVector2D Way = To - From;
	const int32 Steps = static_cast<int32>(std::ceil(Way.Size() / 0.1)) + 1;
	for (int32 i = 0; i <= Steps; ++i)
	{
		const double T = static_cast<double>(i) / Steps;
		if (!IsOpen(FVector2D(From.X + Way.X * T, From.Y + Way.Y * T), Radius, true))
		{
			return false;
		}
	}
	return true;
}

FVector2D FBSRadomeLayout::BossEntry() const
{
	const FVector2D Middle(0, 0);
	FVector2D Best(0, -BossArenaEdge);
	bool bFound = false;
	for (const FVector2D& G : GatePoints)
	{
		if ((!bFound || G.Y < Best.Y) && IsCorridorClear(G, Middle, BossBodyRadius))
		{
			Best = G;
			bFound = true;
		}
	}
	return Best;
}

double FBSRadomeLayout::ReachableRatio(const FVector2D& Start, double Cell, double Radius, bool bWithIslands) const
{
	const int32 N = static_cast<int32>(std::ceil(PlayRadius / Cell));
	const int32 Side = 2 * N + 1;
	std::vector<uint8> Open(static_cast<size_t>(Side) * Side, 0);
	auto At = [Side](int32 X, int32 Y) { return static_cast<size_t>(Y) * Side + X; };
	int32 Total = 0;
	for (int32 y = 0; y < Side; ++y)
	{
		for (int32 x = 0; x < Side; ++x)
		{
			if (IsOpen(FVector2D((x - N) * Cell, (y - N) * Cell), Radius, bWithIslands))
			{
				Open[At(x, y)] = 1;
				++Total;
			}
		}
	}
	const int32 Sx = static_cast<int32>(std::lround(Start.X / Cell)) + N;
	const int32 Sy = static_cast<int32>(std::lround(Start.Y / Cell)) + N;
	if (Total == 0 || Sx < 0 || Sy < 0 || Sx >= Side || Sy >= Side || Open[At(Sx, Sy)] == 0)
	{
		return 0.0;
	}
	std::vector<int32> Stack = {Sy * Side + Sx};
	Open[At(Sx, Sy)] = 2;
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
			if (Q[0] >= 0 && Q[1] >= 0 && Q[0] < Side && Q[1] < Side && Open[At(Q[0], Q[1])] == 1)
			{
				Open[At(Q[0], Q[1])] = 2;
				Stack.push_back(Q[1] * Side + Q[0]);
			}
		}
	}
	return static_cast<double>(Seen) / Total;
}

// --- Lecture --------------------------------------------------------------------------------------------------------

bool FBSRadomeLayout::Parse(const FBSFlatJson& Arena, const FBSFlatJson& Maps, const FBSFlatJson& Grade,
	FBSRadomeLayout& Out, TArray<FString>& OutErrors)
{
	using namespace BSRadomeLayoutImpl;
	const int32 ErrorsBefore = OutErrors.Num();
	const FString File(TEXT("arena_radome.json"));
	const FString MapsFile(TEXT("arena_maps.json"));
	const FBSFlatReader R(Arena, File, OutErrors);
	const FBSFlatReader M(Maps, MapsFile, OutErrors);
	const FBSFlatReader Gr(Grade, TEXT("arena_grade.json"), OutErrors);
	Out = FBSRadomeLayout();

	Out.PlayRadius = R.Num(TEXT("play_radius"));
	Out.WallHeight = R.Num(TEXT("wall.height"));
	Out.WallThickness = R.Num(TEXT("wall.thickness"));
	Out.WallBlockHeight = R.Num(TEXT("wall.block_height"));
	Out.WallSegments = FMath::Max(R.Int(TEXT("wall.segments")), 8);
	Out.RailHeight = R.Opt(TEXT("wall.rail_height"), 0.f);
	Out.DrainInner = R.Num(TEXT("drain.inner"));
	Out.DrainWidth = R.Num(TEXT("drain.width"));
	Out.CenterClear = R.Num(TEXT("barriers.center_clear"));

	const FVector BlockSize = RadomeReadVec3(R, TEXT("barriers.size"));
	const FString Rings(TEXT("barriers.rings"));
	for (int32 i = 0; i < Arena.ArrayNum(Rings); ++i)
	{
		const FString Ring = FBSFlatJson::Key(Rings, i);
		const double Radius = R.Num(FBSFlatJson::Key(Ring, FString(TEXT("radius"))));
		for (const float Angle : R.Nums(FBSFlatJson::Key(Ring, FString(TEXT("angles"))), 1))
		{
			FBSRadomeBarrier& B = Out.Barriers.AddDefaulted_GetRef();
			B.Pos = BSRadomeSpace::Dir(Angle) * Radius;
			B.RotRad = -RadomeRad(Angle) + RadomePi * 0.5;
			B.Size = BlockSize;
		}
	}

	const FString Items(TEXT("islands.items"));
	for (int32 i = 0; i < Arena.ArrayNum(Items); ++i)
	{
		const FString Item = FBSFlatJson::Key(Items, i);
		const TArray<float> Pos = R.Nums(FBSFlatJson::Key(Item, FString(TEXT("pos"))), 2);
		FBSRadomeIsland& I = Out.Islands.AddDefaulted_GetRef();
		I.Kind = Arena.TextOr(FBSFlatJson::Key(Item, FString(TEXT("kind"))), TEXT("caisses"));
		I.Pos = Pos.Num() >= 2 ? FVector2D(Pos[0], Pos[1]) : FVector2D(0, 0);
		I.RotRad = RadomeRad(R.Opt(FBSFlatJson::Key(Item, FString(TEXT("rot_deg"))), 0.f));
		I.Size = RadomeReadVec3(R, FBSFlatJson::Key(Item, FString(TEXT("size"))));
	}
	Out.IslandMinCenter = R.Opt(TEXT("islands.min_center_dist"), Out.IslandMinCenter);
	Out.IslandMaxCenter = R.Opt(TEXT("islands.max_center_dist"), Out.IslandMaxCenter);
	Out.IslandMaxHeight = R.Opt(TEXT("islands.max_height"), Out.IslandMaxHeight);
	Out.IslandSpawnClear = R.Opt(TEXT("islands.spawn_clear"), Out.IslandSpawnClear);
	Out.IslandMinPassage = R.Opt(TEXT("islands.min_passage"), Out.IslandMinPassage);
	Out.IslandDebris = static_cast<int32>(R.Opt(TEXT("islands.debris"), static_cast<float>(Out.IslandDebris)));

	Out.HeroSpawns = RadomeReadPoints(R, TEXT("hero_spawns"), OutErrors, File);
	// anneau d'apparition : chaque point s'écarte de 4 puis 8 degrés tant qu'un bloc le gêne (`_enemy_spawns`)
	const double SpawnRadius = R.Num(TEXT("enemy_spawns.radius"));
	const int32 SpawnCount = R.Int(TEXT("enemy_spawns.count"));
	const double Clearance = R.Opt(TEXT("enemy_spawns.clearance"), 1.5f);
	for (int32 i = 0; i < SpawnCount; ++i)
	{
		for (const double Offset : {0.0, 4.0, -4.0, 8.0, -8.0})
		{
			const FVector2D P = BSRadomeSpace::Dir(360.0 * i / SpawnCount + Offset) * SpawnRadius;
			if (Out.BarrierDistance(P) >= Clearance)
			{
				Out.EnemySpawns.Add(P);
				break;
			}
		}
	}

	const FString Map(TEXT("maps.radome.arena_overrides."));
	Out.GatePoints = RadomeReadPoints(M, Map + TEXT("gate_points"), OutErrors, MapsFile);
	Out.BossArenaEdge = M.Num(Map + TEXT("boss_arena_edge"));
	Out.ArenaRadius = M.Num(Map + TEXT("arena_radius"));
	Out.bGateSlabs = M.OptBool(Map + TEXT("gate_slabs.enabled"), false);
	Out.SlabMinRadius = M.Opt(Map + TEXT("gate_slabs.min_radius"), Out.SlabMinRadius);
	Out.SlabSize = FVector(M.Opt(Map + TEXT("gate_slabs.width"), 3.2f), M.Opt(Map + TEXT("gate_slabs.height"), 0.06f),
		M.Opt(Map + TEXT("gate_slabs.depth"), 1.6f));

	Out.GateAngle = R.Opt(TEXT("gate.angle"), Out.GateAngle);
	Out.GateWidth = R.Opt(TEXT("gate.width"), Out.GateWidth);
	Out.GateHeight = R.Opt(TEXT("gate.height"), Out.GateHeight);
	RadomeReadDecor(R, Out.Decor);
	RadomeReadLook(R, Gr, Out.Look, OutErrors);
	return OutErrors.Num() == ErrorsBefore;
}

FBSRadomeCalibration FBSRadomeCalibration::Parse(const FBSFlatJson& Json)
{
	FBSRadomeCalibration C;
	C.ExposureEV = Json.NumberOr(TEXT("exposure_ev"), C.ExposureEV);
	C.SunLuxPerEnergy = Json.NumberOr(TEXT("sun_lux_per_energy"), C.SunLuxPerEnergy);
	C.RimLuxPerEnergy = Json.NumberOr(TEXT("rim_lux_per_energy"), C.RimLuxPerEnergy);
	C.ColdFillLux = Json.NumberOr(TEXT("cold_fill_lux"), C.ColdFillLux);
	C.ColdFillTint.R = Json.NumberOr(TEXT("cold_fill_tint.0"), C.ColdFillTint.R);
	C.ColdFillTint.G = Json.NumberOr(TEXT("cold_fill_tint.1"), C.ColdFillTint.G);
	C.ColdFillTint.B = Json.NumberOr(TEXT("cold_fill_tint.2"), C.ColdFillTint.B);
	C.ColdFillElevationDeg = Json.NumberOr(TEXT("cold_fill_elevation_deg"), C.ColdFillElevationDeg);
	C.SkyLightTint.R = Json.NumberOr(TEXT("sky_light_tint.0"), C.SkyLightTint.R);
	C.SkyLightTint.G = Json.NumberOr(TEXT("sky_light_tint.1"), C.SkyLightTint.G);
	C.SkyLightTint.B = Json.NumberOr(TEXT("sky_light_tint.2"), C.SkyLightTint.B);
	C.AccentCdPerEnergy = Json.NumberOr(TEXT("accent_cd_per_energy"), C.AccentCdPerEnergy);
	C.DomeCdPerEnergy = Json.NumberOr(TEXT("dome_cd_per_energy"), C.DomeCdPerEnergy);
	C.LampCdPerEnergy = Json.NumberOr(TEXT("lamp_cd_per_energy"), C.LampCdPerEnergy);
	C.SkyLightPerEnergy = Json.NumberOr(TEXT("sky_light_per_energy"), C.SkyLightPerEnergy);
	C.FogDensityScale = Json.NumberOr(TEXT("fog_density_scale"), C.FogDensityScale);
	C.FogHeightFalloff = Json.NumberOr(TEXT("fog_height_falloff"), C.FogHeightFalloff);
	C.VolumetricExtinctionScale = Json.NumberOr(TEXT("volumetric_extinction_scale"), C.VolumetricExtinctionScale);
	C.BloomScale = Json.NumberOr(TEXT("bloom_scale"), C.BloomScale);
	C.VignetteIntensity = Json.NumberOr(TEXT("vignette_intensity"), C.VignetteIntensity);
	C.DustAmountScale = Json.NumberOr(TEXT("dust_amount_scale"), C.DustAmountScale);
	C.ModuleMeshYawDeg = Json.NumberOr(TEXT("module_mesh_yaw_deg"), C.ModuleMeshYawDeg);
	return C;
}
