#include "Arena/BSArenaLayout.h"

#include "BestSlayer.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// ---------------------------------------------------------------------------------------------------------------------
// Repère
// ---------------------------------------------------------------------------------------------------------------------

FVector BSArenaSpace::ToUnreal(const FVector& Godot)
{
	return FVector(-Godot.Z, Godot.X, Godot.Y) * 100.0;
}

FVector BSArenaSpace::GroundToUnreal(const FVector2D& GodotXZ, float GodotY)
{
	return ToUnreal(FVector(GodotXZ.X, GodotY, GodotXZ.Y));
}

float BSArenaSpace::YawToUnreal(float GodotYawDeg)
{
	return -GodotYawDeg;
}

FVector BSArenaSpace::SidePointGodot(int32 Side, float Half, const FVector& Local)
{
	const double A = FMath::DegreesToRadians(SideYawGodotDeg(Side));
	const double X = Local.X;
	const double Z = Local.Z + Half;
	return FVector(X * FMath::Cos(A) + Z * FMath::Sin(A), Local.Y, -X * FMath::Sin(A) + Z * FMath::Cos(A));
}

float BSArenaSpace::SideYawGodotDeg(int32 Side)
{
	return 90.f * static_cast<float>(Side);
}

FVector BSArenaSpace::GodotLightDirectionToUnreal(const FVector& RotationDeg)
{
	// Godot : Basis.from_euler(YXZ) = Ry * Rx * Rz ; la lumière éclaire le long de son -Z local (Rz n'y change rien).
	const double Rx = FMath::DegreesToRadians(RotationDeg.X);
	const double Ry = FMath::DegreesToRadians(RotationDeg.Y);
	const FVector AfterX(0.0, FMath::Sin(Rx), -FMath::Cos(Rx));
	const FVector Godot(AfterX.Z * FMath::Sin(Ry), AfterX.Y, AfterX.Z * FMath::Cos(Ry));
	return FVector(-Godot.Z, Godot.X, Godot.Y).GetSafeNormal();
}

bool BSArenaSpace::ParseHexColor(const FString& Hex, FLinearColor& Out)
{
	FString S = Hex.TrimStartAndEnd();
	if (S.StartsWith(TEXT("#")))
	{
		S.RightChopInline(1);
	}
	if (S.Len() != 6 && S.Len() != 8)
	{
		return false;
	}
	for (const TCHAR C : S)
	{
		if (!FChar::IsHexDigit(C))
		{
			return false;
		}
	}
	Out = FLinearColor::FromSRGBColor(FColor::FromHex(S));
	return true;
}

float BSArenaSpace::MoonShadowAngleForCover(float Cover)
{
	const float T = FMath::Clamp((Cover - 0.3f) / 0.6f, 0.f, 1.f);
	return FMath::Lerp(0.5f, 2.0f, T);
}

int32 FBSArenaLayout::BayCount() const
{
	using namespace BSArenaDecor;
	const float MaxSpan = (WallTop - 1.f - Spring) / FMath::Sqrt(0.85f * 0.85f - 0.35f * 0.35f);
	return FMath::Max(WantedBays, FMath::CeilToInt(Half * 2.f / (MaxSpan + Pier)));
}

// ---------------------------------------------------------------------------------------------------------------------
// Lecture des JSON
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
	TSharedPtr<FJsonObject> ReadJson(const FString& Path, TArray<FString>& Errors)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			Errors.Add(FString::Printf(TEXT("Arène : fichier introuvable %s"), *Path));
			return nullptr;
		}
		TSharedPtr<FJsonObject> Obj;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
		{
			Errors.Add(FString::Printf(TEXT("Arène : JSON illisible %s"), *Path));
			return nullptr;
		}
		return Obj;
	}

	TSharedPtr<FJsonObject> Child(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const FString& Where, TArray<FString>& Errors)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetObjectField(Key, Found) || !Found || !Found->IsValid())
		{
			Errors.Add(FString::Printf(TEXT("%s : objet « %s » absent"), *Where, Key));
			return nullptr;
		}
		return *Found;
	}

	bool Num(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float& Out, const FString& Where, TArray<FString>& Errors)
	{
		double V = 0.0;
		const TSharedPtr<FJsonValue> F = Obj.IsValid() ? Obj->TryGetField(Key) : nullptr;
		if (!F.IsValid() || F->Type != EJson::Number || !F->TryGetNumber(V))
		{
			Errors.Add(FString::Printf(TEXT("%s : nombre « %s » absent"), *Where, Key));
			return false;
		}
		Out = static_cast<float>(V);
		return true;
	}

	bool Int(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, int32& Out, const FString& Where, TArray<FString>& Errors)
	{
		float V = 0.f;
		if (!Num(Obj, Key, V, Where, Errors))
		{
			return false;
		}
		Out = FMath::RoundToInt(V);
		return true;
	}

	bool Color(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FLinearColor& Out, const FString& Where, TArray<FString>& Errors)
	{
		FString S;
		if (!Obj.IsValid() || !Obj->TryGetStringField(Key, S) || !BSArenaSpace::ParseHexColor(S, Out))
		{
			Errors.Add(FString::Printf(TEXT("%s : couleur « %s » absente ou illisible"), *Where, Key));
			return false;
		}
		return true;
	}

	bool NumArray(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, TArray<float>& Out, int32 ExpectedLen, const FString& Where, TArray<FString>& Errors)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, Values) || (ExpectedLen > 0 && Values->Num() != ExpectedLen))
		{
			Errors.Add(FString::Printf(TEXT("%s : liste « %s » absente ou de mauvaise taille"), *Where, Key));
			return false;
		}
		Out.Reset();
		for (const TSharedPtr<FJsonValue>& V : *Values)
		{
			double D = 0.0;
			if (!V.IsValid() || V->Type != EJson::Number || !V->TryGetNumber(D))
			{
				Errors.Add(FString::Printf(TEXT("%s : « %s » contient autre chose qu'un nombre"), *Where, Key));
				return false;
			}
			Out.Add(static_cast<float>(D));
		}
		return true;
	}

	bool Light(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Prefix, FBSArenaLightSpec& Out, const FString& Where, TArray<FString>& Errors)
	{
		bool bOk = Color(Obj, *FString::Printf(TEXT("%s_color"), Prefix), Out.Color, Where, Errors);
		bOk &= Num(Obj, *FString::Printf(TEXT("%s_energy"), Prefix), Out.Energy, Where, Errors);
		bOk &= Num(Obj, *FString::Printf(TEXT("%s_range"), Prefix), Out.RangeM, Where, Errors);
		return bOk;
	}
}

bool FBSArenaLayoutLoader::Load(const FString& DataDir, FName MapId, FBSArenaLayout& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Arena = ReadJson(DataDir / FString::Printf(TEXT("arena_%s.json"), *MapId.ToString()), OutErrors);
	const TSharedPtr<FJsonObject> Maps = ReadJson(DataDir / TEXT("arena_maps.json"), OutErrors);
	if (!Arena.IsValid() || !Maps.IsValid())
	{
		return false;
	}
	const TSharedPtr<FJsonObject> MapsObj = Child(Maps, TEXT("maps"), TEXT("arena_maps.json"), OutErrors);
	const TSharedPtr<FJsonObject> Entry = MapsObj.IsValid()
		? Child(MapsObj, *MapId.ToString(), TEXT("arena_maps.json > maps"), OutErrors) : nullptr;
	if (!Entry.IsValid())
	{
		return false;
	}
	return Parse(Arena, Entry, MapId, Out, OutErrors);
}

bool FBSArenaLayoutLoader::Parse(const TSharedPtr<FJsonObject>& Arena, const TSharedPtr<FJsonObject>& MapEntry, FName MapId,
	FBSArenaLayout& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FString W = FString::Printf(TEXT("arena_%s.json"), *MapId.ToString());
	Out = FBSArenaLayout();
	Out.MapId = MapId;

	Num(Arena, TEXT("half"), Out.Half, W, OutErrors);
	if (const TSharedPtr<FJsonObject> Wall = Child(Arena, TEXT("wall"), W, OutErrors))
	{
		Num(Wall, TEXT("height"), Out.WallHeight, W + TEXT(" > wall"), OutErrors);
		Num(Wall, TEXT("thickness"), Out.WallThickness, W + TEXT(" > wall"), OutErrors);
	}

	const TArray<TSharedPtr<FJsonValue>>* Plinths = nullptr;
	if (Arena->TryGetArrayField(TEXT("plinths"), Plinths))
	{
		for (const TSharedPtr<FJsonValue>& V : *Plinths)
		{
			const TSharedPtr<FJsonObject> P = V.IsValid() ? V->AsObject() : nullptr;
			FBSArenaPlinth Plinth;
			TArray<float> Pos;
			const FString PW = W + TEXT(" > plinths");
			if (NumArray(P, TEXT("pos"), Pos, 2, PW, OutErrors) && Num(P, TEXT("radius"), Plinth.Radius, PW, OutErrors)
				&& Num(P, TEXT("height"), Plinth.Height, PW, OutErrors))
			{
				Plinth.Pos = FVector2D(Pos[0], Pos[1]);
				Out.Plinths.Add(Plinth);
			}
		}
	}
	else
	{
		OutErrors.Add(W + TEXT(" : liste « plinths » absente"));
	}

	if (const TSharedPtr<FJsonObject> Isl = Child(Arena, TEXT("islands"), W, OutErrors))
	{
		const FString IW = W + TEXT(" > islands");
		Num(Isl, TEXT("min_center_dist"), Out.IslandRules.MinCenterDist, IW, OutErrors);
		Num(Isl, TEXT("max_center_dist"), Out.IslandRules.MaxCenterDist, IW, OutErrors);
		Num(Isl, TEXT("max_height"), Out.IslandRules.MaxHeight, IW, OutErrors);
		Num(Isl, TEXT("spawn_clear"), Out.IslandRules.SpawnClear, IW, OutErrors);
		Num(Isl, TEXT("min_passage"), Out.IslandRules.MinPassage, IW, OutErrors);
		const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
		if (Isl->TryGetArrayField(TEXT("items"), Items))
		{
			for (const TSharedPtr<FJsonValue>& V : *Items)
			{
				const TSharedPtr<FJsonObject> I = V.IsValid() ? V->AsObject() : nullptr;
				FBSArenaIsland Island;
				TArray<float> Pos, Size;
				if (NumArray(I, TEXT("pos"), Pos, 2, IW, OutErrors) && NumArray(I, TEXT("size"), Size, 3, IW, OutErrors))
				{
					I->TryGetStringField(TEXT("kind"), Island.Kind);
					double Rot = 0.0;
					I->TryGetNumberField(TEXT("rot_deg"), Rot);
					Island.RotDeg = static_cast<float>(Rot);
					Island.Pos = FVector2D(Pos[0], Pos[1]);
					Island.Size = FVector(Size[0], Size[1], Size[2]);
					Out.Islands.Add(Island);
				}
			}
		}
		else
		{
			OutErrors.Add(IW + TEXT(" : liste « items » absente"));
		}
	}

	if (const TSharedPtr<FJsonObject> Forges = Child(Arena, TEXT("forges"), W, OutErrors))
	{
		const FString FW = W + TEXT(" > forges");
		NumArray(Forges, TEXT("x"), Out.ForgeX, 0, FW, OutErrors);
		Num(Forges, TEXT("z"), Out.ForgeZ, FW, OutErrors);
		Num(Forges, TEXT("base_height"), Out.ForgeBaseHeight, FW, OutErrors);
		Num(Forges, TEXT("light_height"), Out.ForgeLightHeight, FW, OutErrors);
		Num(Forges, TEXT("light_forward"), Out.ForgeLightForward, FW, OutErrors);
		if (const TSharedPtr<FJsonObject> Furnace = Child(Forges, TEXT("furnace"), FW, OutErrors))
		{
			const FString UW = FW + TEXT(" > furnace");
			Int(Furnace, TEXT("side"), Out.FurnaceSide, UW, OutErrors);
			Int(Furnace, TEXT("bay"), Out.FurnaceBay, UW, OutErrors);
			Num(Furnace, TEXT("width"), Out.FurnaceWidth, UW, OutErrors);
			Num(Furnace, TEXT("height"), Out.FurnaceHeight, UW, OutErrors);
			Num(Furnace, TEXT("light_height"), Out.FurnaceLightHeight, UW, OutErrors);
			Num(Furnace, TEXT("light_z"), Out.FurnaceLightZ, UW, OutErrors);
			Color(Furnace, TEXT("mouth_color"), Out.FurnaceMouthColor, UW, OutErrors);
			Num(Furnace, TEXT("mouth_height"), Out.FurnaceMouthHeight, UW, OutErrors);
			Num(Furnace, TEXT("run_width"), Out.FurnaceRunWidth, UW, OutErrors);
			Num(Furnace, TEXT("run_to"), Out.FurnaceRunTo, UW, OutErrors);
		}
	}

	if (const TSharedPtr<FJsonObject> Door = Child(Arena, TEXT("boss_door"), W, OutErrors))
	{
		const FString DW = W + TEXT(" > boss_door");
		Int(Door, TEXT("side"), Out.BossDoorSide, DW, OutErrors);
		Int(Door, TEXT("bay"), Out.BossDoorBay, DW, OutErrors);
		Num(Door, TEXT("z"), Out.BossDoorDepth, DW, OutErrors);
		Color(Door, TEXT("light_color"), Out.Lighting.Door.Color, DW, OutErrors);
		Num(Door, TEXT("light_energy"), Out.Lighting.Door.Energy, DW, OutErrors);
	}

	FBSArenaLighting& L = Out.Lighting;
	if (const TSharedPtr<FJsonObject> Alc = Child(Arena, TEXT("alcoves"), W, OutErrors))
	{
		const FString AW = W + TEXT(" > alcoves");
		Light(Alc, TEXT("light"), L.Alcove, AW, OutErrors);
		Num(Alc, TEXT("light_z"), Out.AlcoveLightZ, AW, OutErrors);
		Num(Alc, TEXT("light_drop"), Out.AlcoveLightDrop, AW, OutErrors);
		L.Door.RangeM = L.Alcove.RangeM;
	}
	if (const TSharedPtr<FJsonObject> Sky = Child(Arena, TEXT("sky"), W, OutErrors))
	{
		const FString SW = W + TEXT(" > sky");
		Num(Sky, TEXT("cover"), L.SkyCover, SW, OutErrors);
		Color(Sky, TEXT("zenith"), L.SkyZenith, SW, OutErrors);
		Color(Sky, TEXT("horizon"), L.SkyHorizon, SW, OutErrors);
		Color(Sky, TEXT("ground"), L.SkyGround, SW, OutErrors);
	}
	if (const TSharedPtr<FJsonObject> Lp = Child(Arena, TEXT("lighting_peint"), W, OutErrors))
	{
		const FString LW = W + TEXT(" > lighting_peint");
		Color(Lp, TEXT("moon_color"), L.MoonColor, LW, OutErrors);
		Num(Lp, TEXT("moon_energy"), L.MoonEnergy, LW, OutErrors);
		TArray<float> Rot;
		if (NumArray(Lp, TEXT("moon_rotation_deg"), Rot, 3, LW, OutErrors))
		{
			L.MoonRotationDeg = FVector(Rot[0], Rot[1], Rot[2]);
		}
		Color(Lp, TEXT("ambient_color"), L.AmbientColor, LW, OutErrors);
		Num(Lp, TEXT("ambient_energy"), L.AmbientEnergy, LW, OutErrors);
		Light(Lp, TEXT("brazier"), L.Brazier, LW, OutErrors);
		Light(Lp, TEXT("focal"), L.Focal, LW, OutErrors);
		Num(Lp, TEXT("fog_density"), L.FogDensity, LW, OutErrors);
		Num(Lp, TEXT("fog_height"), L.FogHeight, LW, OutErrors);
		Num(Lp, TEXT("fog_height_density"), L.FogHeightDensity, LW, OutErrors);
		Num(Lp, TEXT("vol_fog_density"), L.VolFogDensity, LW, OutErrors);
		Color(Lp, TEXT("vol_fog_albedo"), L.VolFogAlbedo, LW, OutErrors);
		Num(Lp, TEXT("vol_fog_anisotropy"), L.VolFogAnisotropy, LW, OutErrors);
		Num(Lp, TEXT("vignette_alpha"), L.VignetteAlpha, LW, OutErrors);
		Num(Lp, TEXT("glow_intensity"), L.GlowIntensity, LW, OutErrors);
		if (const TSharedPtr<FJsonObject> Ph = Child(Lp, TEXT("physique"), LW, OutErrors))
		{
			Ph->TryGetBoolField(TEXT("local_shadows"), L.bLocalShadows);
			Num(Ph, TEXT("min_energy"), L.LocalShadowMinEnergy, LW + TEXT(" > physique"), OutErrors);
			Num(Ph, TEXT("sky_energy"), L.SkyEnergy, LW + TEXT(" > physique"), OutErrors);
		}
	}

	if (MapEntry.IsValid())
	{
		const FString MW = FString::Printf(TEXT("arena_maps.json > maps > %s"), *MapId.ToString());
		if (const TSharedPtr<FJsonObject> Ov = Child(MapEntry, TEXT("arena_overrides"), MW, OutErrors))
		{
			Num(Ov, TEXT("arena_half_size"), Out.GameplayHalf, MW + TEXT(" > arena_overrides"), OutErrors);
			const TArray<TSharedPtr<FJsonValue>>* Gates = nullptr;
			if (Ov->TryGetArrayField(TEXT("gate_points"), Gates))
			{
				for (const TSharedPtr<FJsonValue>& G : *Gates)
				{
					const TArray<TSharedPtr<FJsonValue>>* XZ = nullptr;
					if (G.IsValid() && G->TryGetArray(XZ) && XZ->Num() == 2)
					{
						Out.GatePoints.Add(FVector2D((*XZ)[0]->AsNumber(), (*XZ)[1]->AsNumber()));
					}
					else
					{
						OutErrors.Add(MW + TEXT(" : un gate_point n'est pas une paire [x, z]"));
					}
				}
			}
			else
			{
				OutErrors.Add(MW + TEXT(" > arena_overrides : liste « gate_points » absente"));
			}
		}
	}
	return OutErrors.Num() == ErrorsBefore;
}

// ---------------------------------------------------------------------------------------------------------------------
// Circulation
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
	float PointSegmentDistance(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const double Len2 = AB.SizeSquared();
		const double T = Len2 > UE_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / Len2, 0.0, 1.0) : 0.0;
		return static_cast<float>(FVector2D::Distance(P, A + AB * T));
	}

	bool InsideConvex(const FVector2D& P, const TArray<FVector2D>& Poly)
	{
		bool bPos = false, bNeg = false;
		for (int32 i = 0; i < Poly.Num(); ++i)
		{
			const FVector2D& A = Poly[i];
			const FVector2D& B = Poly[(i + 1) % Poly.Num()];
			const double Cross = FVector2D::CrossProduct(B - A, P - A);
			bPos |= Cross > 0.0;
			bNeg |= Cross < 0.0;
		}
		return !(bPos && bNeg);
	}

	/** Polygone de rayon R centré en C (Count côtés, circonscrit au cercle : prudent pour les passages). */
	TArray<FVector2D> Circle(const FVector2D& C, float R, int32 Count)
	{
		TArray<FVector2D> Out;
		const float Rc = R / FMath::Cos(PI / Count);
		for (int32 k = 0; k < Count; ++k)
		{
			const float A = 2.f * PI * k / Count;
			Out.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Rc);
		}
		return Out;
	}
}

FBSArenaNavigation::FBSArenaNavigation(const FBSArenaLayout& InLayout)
	: Layout(InLayout)
{
	for (int32 i = 0; i < Layout.Plinths.Num(); ++i)
	{
		const FBSArenaPlinth& P = Layout.Plinths[i];
		// Godot : collision en cylindre ; ici un 16-gone circonscrit (un peu plus large, jamais plus étroit)
		Obstacles.Add({FString::Printf(TEXT("socle %d"), i), Circle(P.Pos, P.Radius, 16), P.Height});
	}
	for (const FBSArenaIsland& I : Layout.Islands)
	{
		// Rotation de Godot autour de Y : x' = x cos + z sin ; z' = -x sin + z cos
		const double A = FMath::DegreesToRadians(I.RotDeg);
		const double C = FMath::Cos(A), S = FMath::Sin(A);
		TArray<FVector2D> Poly;
		for (const FVector2D& L : {FVector2D(-1, -1), FVector2D(1, -1), FVector2D(1, 1), FVector2D(-1, 1)})
		{
			const double X = L.X * I.Size.X * 0.5, Z = L.Y * I.Size.Z * 0.5;
			Poly.Add(I.Pos + FVector2D(X * C + Z * S, -X * S + Z * C));
		}
		Obstacles.Add({TEXT("îlot ") + I.Kind, Poly, static_cast<float>(I.Size.Y)});
	}
}

float FBSArenaNavigation::SignedDistanceToPolygon(const FVector2D& P, const TArray<FVector2D>& Poly)
{
	float D = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Poly.Num(); ++i)
	{
		D = FMath::Min(D, PointSegmentDistance(P, Poly[i], Poly[(i + 1) % Poly.Num()]));
	}
	return InsideConvex(P, Poly) ? -D : D;
}

float FBSArenaNavigation::PolygonDistance(const TArray<FVector2D>& A, const TArray<FVector2D>& B)
{
	float D = TNumericLimits<float>::Max();
	for (const FVector2D& P : A)
	{
		D = FMath::Min(D, SignedDistanceToPolygon(P, B));
	}
	for (const FVector2D& P : B)
	{
		D = FMath::Min(D, SignedDistanceToPolygon(P, A));
	}
	return FMath::Max(D, 0.f);
}

float FBSArenaNavigation::Clearance(const FVector2D& P) const
{
	float D = Layout.Half - FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y));
	for (const FBSArenaObstacle& O : Obstacles)
	{
		D = FMath::Min(D, SignedDistanceToPolygon(P, O.Polygon));
	}
	return D;
}

float FBSArenaNavigation::NarrowestPassage(FString& OutBetween) const
{
	float Best = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Obstacles.Num(); ++i)
	{
		float Extent = 0.f;
		for (const FVector2D& V : Obstacles[i].Polygon)
		{
			Extent = FMath::Max(Extent, static_cast<float>(FMath::Max(FMath::Abs(V.X), FMath::Abs(V.Y))));
		}
		const float ToWall = Layout.Half - Extent;
		if (ToWall < Best)
		{
			Best = ToWall;
			OutBetween = Obstacles[i].Name + TEXT(" / muret");
		}
		for (int32 j = i + 1; j < Obstacles.Num(); ++j)
		{
			const float D = PolygonDistance(Obstacles[i].Polygon, Obstacles[j].Polygon);
			if (D < Best)
			{
				Best = D;
				OutBetween = Obstacles[i].Name + TEXT(" / ") + Obstacles[j].Name;
			}
		}
	}
	return Best;
}

void FBSArenaNavigation::BuildGrid(float Radius, TArray<uint8>& OutFree, int32& OutN, float& OutCell, float& OutOrigin) const
{
	OutCell = 0.1f;
	OutOrigin = -Layout.Half;
	OutN = FMath::CeilToInt(Layout.Half * 2.f / OutCell);
	OutFree.SetNumZeroed(OutN * OutN);
	for (int32 y = 0; y < OutN; ++y)
	{
		for (int32 x = 0; x < OutN; ++x)
		{
			const FVector2D P(OutOrigin + (x + 0.5f) * OutCell, OutOrigin + (y + 0.5f) * OutCell);
			OutFree[y * OutN + x] = Clearance(P) >= Radius ? 1 : 0;
		}
	}
}

bool FBSArenaNavigation::IsReachable(const FVector2D& From, const FVector2D& To, float Radius, float* OutLength) const
{
	TArray<uint8> Free;
	int32 N = 0;
	float Cell = 0.f, Origin = 0.f;
	BuildGrid(Radius, Free, N, Cell, Origin);
	auto ToCell = [&](const FVector2D& P) -> int32
	{
		const int32 X = FMath::Clamp(FMath::FloorToInt((P.X - Origin) / Cell), 0, N - 1);
		const int32 Y = FMath::Clamp(FMath::FloorToInt((P.Y - Origin) / Cell), 0, N - 1);
		return Y * N + X;
	};
	const int32 Start = ToCell(From), Goal = ToCell(To);
	if (!Free[Start] || !Free[Goal])
	{
		return false;
	}
	// Dijkstra sur 8 voisins (pas 1 ou √2 cellule)
	TArray<float> Dist;
	Dist.Init(TNumericLimits<float>::Max(), N * N);
	using FNode = TPair<float, int32>;
	TArray<FNode> Heap;
	auto Less = [](const FNode& A, const FNode& B) { return A.Key < B.Key; };
	Dist[Start] = 0.f;
	Heap.HeapPush(FNode(0.f, Start), Less);
	static const int32 DX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
	static const int32 DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
	while (Heap.Num() > 0)
	{
		FNode Cur;
		Heap.HeapPop(Cur, Less);
		if (Cur.Key > Dist[Cur.Value])
		{
			continue;
		}
		if (Cur.Value == Goal)
		{
			if (OutLength)
			{
				*OutLength = Cur.Key * Cell;
			}
			return true;
		}
		const int32 X = Cur.Value % N, Y = Cur.Value / N;
		for (int32 k = 0; k < 8; ++k)
		{
			const int32 NX = X + DX[k], NY = Y + DY[k];
			if (NX < 0 || NY < 0 || NX >= N || NY >= N)
			{
				continue;
			}
			const int32 Id = NY * N + NX;
			if (!Free[Id])
			{
				continue;
			}
			const float Step = k < 4 ? 1.f : UE_SQRT_2;
			if (Cur.Key + Step < Dist[Id])
			{
				Dist[Id] = Cur.Key + Step;
				Heap.HeapPush(FNode(Dist[Id], Id), Less);
			}
		}
	}
	return false;
}

float FBSArenaNavigation::UnreachableShare(float Radius) const
{
	TArray<uint8> Free;
	int32 N = 0;
	float Cell = 0.f, Origin = 0.f;
	BuildGrid(Radius, Free, N, Cell, Origin);
	const int32 X0 = FMath::Clamp(FMath::FloorToInt((Layout.HeroStart.X - Origin) / Cell), 0, N - 1);
	const int32 Y0 = FMath::Clamp(FMath::FloorToInt((Layout.HeroStart.Y - Origin) / Cell), 0, N - 1);
	const int32 Start = Y0 * N + X0;
	int32 FreeCount = 0;
	for (const uint8 F : Free)
	{
		FreeCount += F;
	}
	if (FreeCount == 0 || !Free[Start])
	{
		return 1.f;
	}
	TArray<uint8> Seen;
	Seen.SetNumZeroed(N * N);
	TArray<int32> Stack = {Start};
	Seen[Start] = 1;
	int32 Reached = 0;
	while (Stack.Num() > 0)
	{
		const int32 Id = Stack.Pop(EAllowShrinking::No);
		++Reached;
		const int32 X = Id % N, Y = Id / N;
		const int32 Next[4] = {X > 0 ? Id - 1 : -1, X < N - 1 ? Id + 1 : -1, Y > 0 ? Id - N : -1, Y < N - 1 ? Id + N : -1};
		for (const int32 Nb : Next)
		{
			if (Nb >= 0 && Free[Nb] && !Seen[Nb])
			{
				Seen[Nb] = 1;
				Stack.Add(Nb);
			}
		}
	}
	return 1.f - static_cast<float>(Reached) / FreeCount;
}
