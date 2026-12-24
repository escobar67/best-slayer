#include "Vfx/BSAaaFlip.h"

namespace BSAaaFlipDetail
{
	/** Lecteur d'un bloc : clés obligatoires nommées en erreur, comme BSVfxConfig. */
	struct FBlock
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
		float Or(const TCHAR* Key, float Fallback) const { return J.NumberOr(Prefix + Key, Fallback); }
		FString Str(const TCHAR* Key, const TCHAR* Fallback) const { return J.TextOr(Prefix + Key, FString(Fallback)); }
		void Pair(const TCHAR* Key, float& A, float& B, float Scale) const
		{
			const FString Base = Prefix + Key;
			A = J.NumberOr(Base + TEXT(".0"), A / Scale) * Scale;
			B = J.NumberOr(Base + TEXT(".1"), B / Scale) * Scale;
		}
		bool Color(const TCHAR* Key, FLinearColor& Out) const
		{
			FString Hex;
			FBSRgb C;
			if (!J.Text(Prefix + Key, Hex) || !BSVfxMath::ParseHex(Hex, C))
			{
				return false;
			}
			Out = BSVfxMath::ToLinear(C);
			return true;
		}
	};

	FBSAaaLayer ReadLayer(const FBlock& B, const FBSAaaFlipConfig& Config, const FString& SheetName)
	{
		FBSAaaLayer L;
		L.Sheet = Config.SheetOf(SheetName);
		if (L.Sheet < 0)
		{
			B.Errors.Add(B.Prefix + TEXT("sheet : planche inconnue ") + SheetName);
			L.Sheet = 0;
		}
		const FBSAaaSheet Sheet = Config.Sheets.IsValidIndex(L.Sheet) ? Config.Sheets[L.Sheet] : FBSAaaSheet();
		constexpr float M = BSVfxMath::CmPerM;
		L.Count = FMath::Max(FMath::RoundToInt(B.Or(TEXT("count"), 1.f)), 1);
		L.Life = FMath::Max(B.Num(TEXT("life_s")), 0.02f);
		B.Pair(TEXT("size"), L.Size0, L.Size1, M);
		B.Pair(TEXT("speed"), L.Speed0, L.Speed1, M);
		B.Pair(TEXT("ring"), L.Ring0, L.Ring1, M);
		B.Pair(TEXT("grow"), L.Grow0, L.Grow1, 1.f);
		B.Pair(TEXT("erode"), L.Erode0, L.Erode1, 1.f);
		L.Gravity = B.Or(TEXT("gravity"), 0.f) * M;
		L.SpreadDeg = B.Or(TEXT("spread"), 30.f);
		L.Damp = B.Or(TEXT("damping"), 2.f) * M; // Godot freine en m/s²
		L.Radius = B.Or(TEXT("radius"), 0.1f) * M;
		L.Up = B.Or(TEXT("up"), 0.f) * M;
		L.Back = B.Or(TEXT("back"), 0.f) * M;
		L.Energy = B.Or(TEXT("energy"), 1.f);
		L.Alpha = B.Or(TEXT("alpha"), 1.f);
		L.White = B.Or(TEXT("white"), 0.f);
		L.Cold = B.Or(TEXT("cold"), Sheet.Cold);
		L.CoreWhite = B.Or(TEXT("core_white"), Sheet.CoreWhite);
		L.bRot = B.Or(TEXT("rot"), 1.f) > 0.5f;
		L.bFlash = B.Or(TEXT("flash"), 0.f) > 0.5f;
		L.bOwnColor = B.Color(TEXT("color"), L.Color);
		FLinearColor Under;
		if (B.Color(TEXT("underglow"), Under))
		{
			L.UnderEnergy = B.Or(TEXT("underglow_energy"), 1.f);
			L.UnderUntil = B.Or(TEXT("underglow_until"), 0.4f);
		}
		const FString Way = B.Str(TEXT("dir"), TEXT("up"));
		L.Dir = Way == TEXT("hit") ? FBSAaaLayer::EDir::Hit : Way == TEXT("back") ? FBSAaaLayer::EDir::Back : FBSAaaLayer::EDir::Up;
		return L;
	}

	/** Noms des enfants directs de Prefix (« prefix.<nom>.… » ou « prefix.<nom> »), dans l'ordre du fichier. */
	TArray<FString> Children(const FBSFlatJson& J, const FString& Prefix)
	{
		TArray<FString> Names;
		for (const FBSFlatJson::FEntry& E : J.Entries)
		{
			if (!E.Key.StartsWith(Prefix))
			{
				continue;
			}
			FString Name;
			for (int32 I = Prefix.Len(); I < E.Key.Len() && E.Key.Mid(I, 1) != TEXT("."); ++I)
			{
				Name = Name + E.Key.Mid(I, 1);
			}
			if (!Names.Contains(Name))
			{
				Names.Add(Name);
			}
		}
		return Names;
	}
}

// --- Outils ----------------------------------------------------------------------------------------------------------

FBSAaaView FBSAaaView::LookAt(const FVector& Eye, const FVector& Target)
{
	FBSAaaView V;
	V.At = Eye;
	V.Fwd = (Target - Eye).GetSafeNormal();
	V.Right = FVector::CrossProduct(FVector(0, 0, 1), V.Fwd).GetSafeNormal();
	V.Up = FVector::CrossProduct(V.Fwd, V.Right);
	return V;
}

void FBSAaaQuads::Reset()
{
	Vertices.Reset();
	Triangles.Reset();
	Colors.Reset();
	UV0.Reset();
	UV1.Reset();
	UV2.Reset();
	UV3.Reset();
}

void FBSAaaQuads::Pad(int32 Capacity)
{
	const FVector Last = Vertices.Num() > 0 ? Vertices[Vertices.Num() - 1] : FVector::ZeroVector;
	while (Vertices.Num() < Capacity)
	{
		Quad(Last, Last, Last, Last, FCorner());
	}
}

void FBSAaaQuads::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FCorner& Data)
{
	const int32 First = Vertices.Num();
	const FVector Corners[4] = {A, B, C, D};
	const FVector2D Cell[4] = {FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1)};
	for (int32 I = 0; I < 4; ++I)
	{
		Vertices.Add(Corners[I]);
		Colors.Add(Data.Color);
		UV0.Add(Cell[I]);
		UV1.Add(Data.Frame);
		UV2.Add(Data.Look);
		UV3.Add(Data.Fade);
	}
	const int32 Order[6] = {0, 1, 2, 0, 2, 3};
	for (const int32 Corner : Order)
	{
		Triangles.Add(First + Corner);
	}
}

// --- Réglages --------------------------------------------------------------------------------------------------------

int32 FBSAaaFlipConfig::SheetOf(const FString& Name) const
{
	for (int32 I = 0; I < Sheets.Num(); ++I)
	{
		if (Sheets[I].Name == Name)
		{
			return I;
		}
	}
	return -1;
}

const FBSAaaFlipConfig::FEffect* FBSAaaFlipConfig::Find(const FString& Name) const
{
	for (const FEffect& E : Effects)
	{
		if (E.Name == Name)
		{
			return &E;
		}
	}
	return nullptr;
}

bool FBSAaaFlipConfig::Load(const FBSFlatJson& Feedback, const FBSFlatJson& Aaa, TArray<FString>& OutErrors)
{
	using namespace BSAaaFlipDetail;
	const int32 Before = OutErrors.Num();
	Sheets.Reset();
	Effects.Reset();
	const FBlock Root{Feedback, TEXT("flipbooks."), OutErrors};
	const FBlock Own{Aaa, TEXT("flip."), OutErrors};
	bEnabled = Root.Or(TEXT("enabled"), 1.f) > 0.5f;
	PoolMax = FMath::Max(FMath::RoundToInt(Root.Num(TEXT("pool_max"))), 1);
	Root.Pair(TEXT("near_fade_m"), Near0, Near1, BSVfxMath::CmPerM);
	PhotoEnergy = Root.Num(TEXT("photosensitive_energy"));
	CoverFade = Root.Num(TEXT("hero_cover.fade"));
	CoverRadius = Root.Num(TEXT("hero_cover.radius_m")) * BSVfxMath::CmPerM;
	CoverChest = Root.Num(TEXT("hero_cover.chest_m")) * BSVfxMath::CmPerM;
	ExplosionRef = Root.Num(TEXT("explosion_ref_radius")) * BSVfxMath::CmPerM;
	ZoneRef = Root.Num(TEXT("zone_ref_radius")) * BSVfxMath::CmPerM;
	ZoneRefreshS = Root.Num(TEXT("zone_refresh_s"));
	OrbRef = Root.Num(TEXT("orb.ref_radius")) * BSVfxMath::CmPerM;
	OrbMax = FMath::RoundToInt(Root.Num(TEXT("orb.max_alive")));
	if (!Root.Color(TEXT("explosion_color"), ExplosionColor))
	{
		OutErrors.Add(TEXT("flipbooks.explosion_color"));
	}
	Gain = Own.Num(TEXT("gain"));
	MixGlow = Own.Num(TEXT("mix_glow"));
	if (!Own.Color(TEXT("underglow"), Underglow))
	{
		OutErrors.Add(TEXT("flip.underglow"));
	}
	Elements.Take(Feedback, TEXT("flipbooks.element_effects"), TEXT("element_effects"));
	Zones.Take(Feedback, TEXT("flipbooks.zone_effects"), TEXT("zone_effects"));

	for (const FString& Name : Children(Feedback, TEXT("flipbooks.sheets.")))
	{
		const FBlock B{Feedback, FString(TEXT("flipbooks.sheets.")) + Name + TEXT("."), OutErrors};
		FBSAaaSheet S;
		S.Name = Name;
		S.bAdd = B.Str(TEXT("blend"), TEXT("add")) == TEXT("add");
		S.Loops = B.Or(TEXT("loops"), 1.f);
		S.Cap = FMath::Max(FMath::RoundToInt(B.Or(TEXT("amount"), 6.f)), 1);
		S.Cold = B.Or(TEXT("cold"), 0.35f);
		S.CoreWhite = B.Or(TEXT("core_white"), 0.6f);
		Sheets.Add(S);
	}
	const TArray<FString> Skip = Aaa.Texts(TEXT("flip.skip"));
	const TArray<FString> ZoneSkip = Aaa.Texts(TEXT("flip.zone_skip"));
	const TArray<FString> Covered = Feedback.Texts(TEXT("flipbooks.hero_effects"));
	// Nos propres planches (vfx_aaa.json > flip.effects) s'ajoutent à celles du jeu Godot, ou les remplacent au même nom
	const TArray<FString> Mine = Children(Aaa, TEXT("flip.effects."));
	TArray<FString> Names = Mine;
	for (const FString& Name : Children(Feedback, TEXT("flipbooks.effects.")))
	{
		if (!Names.Contains(Name)) { Names.Add(Name); }
	}
	for (const FString& Name : Names)
	{
		const bool bMine = Mine.Contains(Name);
		const FBSFlatJson& From = bMine ? Aaa : Feedback;
		FEffect E;
		E.Name = Name;
		E.bHeroCover = Covered.Contains(Name);
		const FString Base = FString(bMine ? TEXT("flip.effects.") : TEXT("flipbooks.effects.")) + Name;
		const int32 Rows = From.ArrayNum(Base);
		for (int32 I = 0; I < Rows; ++I)
		{
			const FBlock B{From, FBSFlatJson::Key(Base, I) + TEXT("."), OutErrors};
			const FString SheetName = B.Str(TEXT("sheet"), TEXT(""));
			const FBSAaaLayer L = ReadLayer(B, *this, SheetName);
			if (Skip.Contains(SheetName))
			{
				FBSAaaRing R;
				R.At = FVector(0, 0, L.Up);
				R.DiameterCm = L.Size1;
				R.LifeS = L.Life;
				E.Rings.Add(R);
				continue;
			}
			if (Name.StartsWith(TEXT("zone_")) && ZoneSkip.Contains(SheetName))
			{
				continue;
			}
			E.Layers.Add(L);
		}
		Effects.Add(E);
	}
	const FBlock Core{Feedback, TEXT("flipbooks.orb.core."), OutErrors};
	OrbCore = ReadLayer(Core, *this, Root.Str(TEXT("orb.sheet"), TEXT("")));
	const FBlock Trail{Feedback, TEXT("flipbooks.orb.trail."), OutErrors};
	OrbTrail = ReadLayer(Trail, *this, Root.Str(TEXT("orb.trail_sheet"), TEXT("")));
	if (Sheets.IsEmpty()) { bEnabled = false; } // feedback.json absent : les effets citent des planches qui n'existent pas
	return OutErrors.Num() == Before;
}

const TCHAR* FBSAaaFlipConfig::HitEffect(bool bAreaHit, bool bCrit, bool bFinisher, bool bHeavy)
{
	// Le final d'abord : critique ou de zone, il ne doit jamais paraître plus petit qu'un final ordinaire
	return bFinisher ? (bAreaHit && !bCrit ? TEXT("hit_heavy") : TEXT("hit_finisher")) : bAreaHit ? TEXT("hit_area") : bCrit ? TEXT("hit_crit") : bHeavy ? TEXT("hit_heavy") : TEXT("hit_light");
}

float FBSAaaFlipConfig::ZoneScale(float RadiusCm) const
{
	return FMath::Clamp(RadiusCm / FMath::Max(ZoneRef, 10.f), 0.4f, 3.f);
}

// --- Simulation ------------------------------------------------------------------------------------------------------

float FBSAaaFlip::Rand(int32 Channel) const
{
	return BSVfxMath::Hash(Serial, Channel);
}

float FBSAaaFlip::Ramp(float Age01)
{
	return FMath::Clamp(Age01 / 0.06f, 0.f, 1.f) * FMath::Clamp((1.f - Age01) / 0.2f, 0.f, 1.f);
}

void FBSAaaFlip::Born(const FBSAaaLayer& L, const FVector& At, const FVector& Flat, const FLinearColor& Color, float SizeMult, bool bCover)
{
	++Serial;
	FParticle P;
	P.Sheet = L.Sheet;
	P.Life = L.Life;
	P.Size = FMath::Lerp(L.Size0, L.Size1, Rand(1)) * SizeMult;
	P.Gravity = L.Gravity;
	P.Damp = L.Damp * FMath::Lerp(0.6f, 1.f, Rand(2));
	P.Grow0 = L.Grow0;
	P.Grow1 = L.Grow1;
	P.RotDeg = L.bRot ? 360.f * Rand(3) - 180.f : 0.f;
	P.Energy = L.Energy * (bPhotosensitive && L.bFlash ? Config.PhotoEnergy : 1.f);
	P.UnderEnergy = L.UnderEnergy * (bPhotosensitive ? Config.PhotoEnergy : 1.f);
	P.UnderUntil = L.UnderUntil;
	P.Alpha = L.Alpha;
	P.Erode0 = L.Erode0;
	P.Erode1 = L.Erode1;
	P.Cold = L.Cold;
	P.CoreWhite = L.CoreWhite;
	P.Color = BSVfxMath::Mix(L.bOwnColor ? L.Color : Color, FLinearColor(1.f, 1.f, 1.f), L.White);
	P.bCover = bCover;
	P.bFree = true;

	FVector Axis(0, 0, 1);
	if (L.Dir != FBSAaaLayer::EDir::Up)
	{
		Axis = (L.Dir == FBSAaaLayer::EDir::Hit ? Flat + FVector(0, 0, 0.35) : -Flat + FVector(0, 0, 0.3)).GetSafeNormal();
	}
	FVector U, V;
	BSVfxMath::Basis(Axis, U, V);
	const float Tilt = FMath::DegreesToRadians(L.SpreadDeg) * FMath::Sqrt(Rand(4));
	const float Turn = 2.f * PI * Rand(5);
	const FVector Way = Axis * FMath::Cos(Tilt) + (U * FMath::Cos(Turn) + V * FMath::Sin(Turn)) * FMath::Sin(Tilt);
	P.Vel = Way * (FMath::Lerp(L.Speed0, L.Speed1, Rand(6)) * SizeMult);

	FVector Place = FVector::ZeroVector;
	if (L.Ring1 > 0.f)
	{
		// Réparties autour du centre : trois flammes ne naissent jamais du même côté
		const float Angle = 137.5f * static_cast<float>(Serial) + 40.f * Rand(7);
		Place = BSVfxMath::Yaw(FVector(1, 0, 0), Angle) * (FMath::Lerp(L.Ring0, L.Ring1, Rand(8)) * SizeMult);
	}
	else if (L.Radius > 0.f)
	{
		const float Sin = 2.f * Rand(7) - 1.f;
		const float Flatness = FMath::Sqrt(FMath::Max(1.f - Sin * Sin, 0.f));
		Place = (BSVfxMath::Yaw(FVector(1, 0, 0), 360.f * Rand(8)) * Flatness + FVector(0, 0, Sin)) * (L.Radius * SizeMult * Rand(9));
	}
	P.Pos = At + FVector(0, 0, L.Up * SizeMult) - Flat * L.Back + Place;
	Particles.Add(P);
}

int32 FBSAaaFlip::Play(const FString& Effect, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Scale, float SizeMult, TArray<FBSAaaRing>* OutRings)
{
	const FBSAaaFlipConfig::FEffect* E = Config.bEnabled && Scale > 0.f ? Config.Find(Effect) : nullptr;
	if (!E)
	{
		return 0;
	}
	const FVector Flat = BSVfxMath::Flat(Dir);
	const bool bHit = Effect.StartsWith(TEXT("hit_"));
	const float Part = bHit ? HitShare.Take(At) : 1.f;
	int32 Total = 0;
	for (const FBSAaaLayer& L : E->Layers)
	{
		const FBSAaaSheet& Sheet = Config.Sheets[L.Sheet];
		const int32 Count = FMath::Min(FMath::Max(FMath::RoundToInt(static_cast<float>(L.Count) * Scale), 1), Sheet.Cap);
		if (CountOf(Sheet.Name) + Count > Config.PoolMax * Sheet.Cap)
		{
			continue; // réserve pleine : la foule ne doit ni ramer ni blanchir
		}
		for (int32 I = 0; I < Count; ++I)
		{
			Born(L, At, Flat, Color, SizeMult, E->bHeroCover);
			FParticle& P = Particles[Particles.Num() - 1];
			P.bYields = bHit;
			P.Energy *= Part;
		}
		Total += Count;
	}
	if (OutRings)
	{
		for (FBSAaaRing R : E->Rings)
		{
			R.At = At + R.At * SizeMult;
			R.DiameterCm *= SizeMult;
			OutRings->Add(R);
		}
	}
	return Total;
}

void FBSAaaFlip::FeedOrb(int32 Key, const FVector& At, float RadiusCm, const FLinearColor& Color, float Dt)
{
	int32 Found = -1;
	for (int32 I = 0; I < Orbs.Num(); ++I)
	{
		if (Orbs[I].Key == Key)
		{
			Found = I;
		}
	}
	if (Found < 0)
	{
		if (Orbs.Num() >= Config.OrbMax || !Config.bEnabled)
		{
			return;
		}
		FOrbState Fresh;
		Fresh.Key = Key;
		Fresh.At = At;
		Fresh.Clock = BSVfxMath::Hash(Key, 3); // deux orbes ne tournent pas à l'unisson
		Orbs.Add(Fresh);
		Found = Orbs.Num() - 1;
	}
	FOrbState& O = Orbs[Found];
	const FVector From = O.At;
	O.At = At;
	if (!(At - From).IsNearlyZero()) { O.Way = (At - From).GetSafeNormal(); }
	O.Color = Color;
	O.RadiusCm = RadiusCm;
	O.bFed = true;
	if (bFrozen)
	{
		return;
	}
	O.Clock += Dt / FMath::Max(Config.OrbCore.Life, 0.05f);
	O.Debt += Dt * static_cast<float>(Config.OrbTrail.Count) / FMath::Max(Config.OrbTrail.Life, 0.05f);
	const float K = RadiusCm / FMath::Max(Config.OrbRef, 1.f);
	while (O.Debt >= 1.f)
	{
		O.Debt -= 1.f;
		const float Back = BSVfxMath::Hash(Serial, 11);
		Born(Config.OrbTrail, At + (From - At) * Back, FVector(1, 0, 0), Color, K, false);
	}
}

void FBSAaaFlip::SetFrozen(bool bOn)
{
	if (bOn && !bFrozen)
	{
		for (FParticle& P : Particles)
		{
			P.bFree = P.Age <= 1.f / 60.f + 0.001f;
		}
	}
	bFrozen = bOn;
}

void FBSAaaFlip::Step(float Dt)
{
	HitShare.Step(Dt);
	for (FParticle& P : Particles)
	{
		if (bFrozen && !P.bFree)
		{
			continue;
		}
		P.Age += Dt;
		P.Vel.Z += P.Gravity * Dt;
		const double Speed = P.Vel.Size();
		if (Speed > 0.01)
		{
			P.Vel = P.Vel * (FMath::Max(Speed - P.Damp * Dt, 0.0) / Speed);
		}
		P.Pos += P.Vel * Dt;
	}
	Particles.RemoveAll([](const FParticle& P) { return P.Age >= P.Life; });
	Orbs.RemoveAll([](const FOrbState& O) { return !O.bFed; });
	for (FOrbState& O : Orbs)
	{
		O.bFed = false;
	}
}

void FBSAaaFlip::Clear()
{
	Particles.Reset();
	Orbs.Reset();
	HitShare.Reset();
	bFrozen = false;
}

int32 FBSAaaFlip::CountOf(const FString& SheetName) const
{
	const int32 Sheet = Config.SheetOf(SheetName);
	int32 N = 0;
	for (const FParticle& P : Particles)
	{
		N += P.Sheet == Sheet ? 1 : 0;
	}
	return N;
}

void FBSAaaFlip::Emit(const FParticle& P, const FBSAaaView& View, const FVector* HeroFeet, FBSAaaQuads& Out) const
{
	const FBSAaaSheet& Sheet = Config.Sheets[P.Sheet];
	const float T = FMath::Clamp(P.Age / FMath::Max(P.Life, 0.01f), 0.f, 0.9999f);
	const float HalfCm = 0.5f * P.Size * FMath::Lerp(P.Grow0, P.Grow1, T);
	float A = P.Alpha * (P.bNoRamp ? 1.f : Ramp(T));
	const float Depth = View.Depth(P.Pos);
	A *= BSVfxMath::SmoothStep(Config.Near0, Config.Near1, Depth);
	if (P.bCover && HeroFeet && Config.CoverFade > 0.f)
	{
		// Entre la caméra et le buste du héros, l'effet s'efface : on ne perd jamais son personnage
		const FVector Axis = *HeroFeet + FVector(0, 0, Config.CoverChest) - View.At;
		const double Len2 = FMath::Max(Axis.SizeSquared(), 1.0);
		const float Along = static_cast<float>(FVector::DotProduct(P.Pos - View.At, Axis) / Len2);
		const float Gap = static_cast<float>((P.Pos - View.At - Axis * Along).Size()) - HalfCm;
		A *= 1.f - Config.CoverFade * (1.f - BSVfxMath::SmoothStep(0.95f, 1.05f, Along)) * (1.f - BSVfxMath::SmoothStep(Config.CoverRadius * 0.5f, Config.CoverRadius, Gap));
	}
	if (A < 0.004f || HalfCm < 0.5f || Depth <= 0.f)
	{
		return;
	}
	const float Rad = FMath::DegreesToRadians(P.RotDeg);
	FVector X = (View.Right * FMath::Cos(Rad) + View.Up * FMath::Sin(Rad)) * HalfCm;
	FVector Y = (View.Up * FMath::Cos(Rad) - View.Right * FMath::Sin(Rad)) * HalfCm;
	if (P.Stretch > 1.f)
	{
		// Vue de face, la vitesse n'a pas de sens à l'écran : l'orbe redevient ronde
		const float Rx = static_cast<float>(FVector::DotProduct(P.Vel, View.Right)), Ry = static_cast<float>(FVector::DotProduct(P.Vel, View.Up));
		const float Seen = FMath::Clamp(FMath::Sqrt(Rx * Rx + Ry * Ry), 0.f, 1.f);
		if (Seen > 0.05f)
		{
			const FVector Go = (View.Right * Rx + View.Up * Ry) * (1.f / Seen);
			const FVector Off = View.Right * (-Ry / Seen) + View.Up * (Rx / Seen);
			const float Long = FMath::Lerp(1.f, P.Stretch, FMath::Clamp(Seen * 1.6f, 0.f, 1.f));
			X = Go * (HalfCm * Long);
			Y = Off * (HalfCm / FMath::Sqrt(Long));
		}
	}
	FBSAaaQuads::FCorner Data;
	Data.Color = BSVfxMath::WithAlpha(P.Color, FMath::Min(A, 1.f));
	const float Frame = (T * Sheet.Loops - static_cast<float>(FMath::FloorToInt(T * Sheet.Loops))) * 63.f;
	Data.Frame = FVector2D(Frame, P.UnderEnergy * (1.f - BSVfxMath::SmoothStep(0.f, FMath::Max(P.UnderUntil, 0.01f), T)));
	const float Left = P.bYields ? FBSVfxFoeBlow::Left(FoeBlows, P.Pos) : 1.f;
	Data.Look = FVector2D(P.Cold, P.CoreWhite * Left);
	Data.Fade = FVector2D(FMath::Lerp(P.Erode0, P.Erode1, BSVfxMath::SmoothStep(0.2f, 1.f, T)), P.Energy * Left);
	Out.Quad(P.Pos - X + Y, P.Pos + X + Y, P.Pos + X - Y, P.Pos - X - Y, Data);
}

void FBSAaaFlip::Build(const FBSAaaView& View, const FVector* HeroFeet, TArray<FBSAaaQuads>& Out) const
{
	while (Out.Num() < Config.Sheets.Num())
	{
		Out.Add(FBSAaaQuads());
	}
	for (FBSAaaQuads& Q : Out)
	{
		Q.Reset();
	}
	// Fumées triées de loin en près ; l'additif s'en moque
	struct FFar
	{
		double Depth = 0.0;
		int32 Index = 0;
	};
	TArray<FFar> Order;
	for (int32 I = 0; I < Particles.Num(); ++I)
	{
		const FParticle& P = Particles[I];
		if (Config.Sheets[P.Sheet].bAdd)
		{
			Emit(P, View, HeroFeet, Out[P.Sheet]);
		}
		else
		{
			Order.Add(FFar{static_cast<double>(View.Depth(P.Pos)), I});
		}
	}
	Order.Sort([](const FFar& A, const FFar& B) { return A.Depth > B.Depth; });
	for (const FFar& Far : Order)
	{
		const FParticle& P = Particles[Far.Index];
		Emit(P, View, HeroFeet, Out[P.Sheet]);
	}
	for (const FOrbState& O : Orbs)
	{
		const FBSAaaLayer& L = Config.OrbCore;
		FParticle Core;
		Core.Sheet = L.Sheet;
		Core.Pos = O.At;
		Core.Life = 1.f;
		Core.Age = O.Clock - static_cast<float>(FMath::FloorToInt(O.Clock));
		Core.Size = L.Size1 * O.RadiusCm / FMath::Max(Config.OrbRef, 1.f);
		Core.Energy = L.Energy;
		Core.Erode0 = L.Erode0;
		Core.Erode1 = L.Erode1;
		Core.Cold = L.Cold;
		Core.CoreWhite = L.CoreWhite;
		Core.Color = O.Color;
		Core.bNoRamp = true;
		// Une goutte qui file, pas une cible : elle s'allonge vers où elle va
		Core.Vel = O.Way;
		Core.Stretch = 1.45f;
		Emit(Core, View, nullptr, Out[L.Sheet]);
		// Traîne de comète : trois échos plus petits et plus sombres disent d'où elle vient
		for (int32 I = 1; I <= 3; ++I)
		{
			FParticle Echo = Core;
			const float Back = static_cast<float>(I);
			Echo.Pos = O.At - O.Way * static_cast<double>(O.RadiusCm * 1.15f * Back);
			Echo.Size = Core.Size * (1.f - 0.24f * Back);
			Echo.Energy = Core.Energy * (0.5f - 0.13f * Back);
			Echo.CoreWhite = 0.f;
			Echo.Stretch = 2.1f;
			Echo.Age = FMath::Fmod(Core.Age + 0.23f * Back, 1.f);
			Emit(Echo, View, nullptr, Out[L.Sheet]);
		}
	}
}
