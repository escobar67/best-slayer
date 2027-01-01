#include "Presentation/BSEndShot.h"

#include <cmath>

namespace BSEndShotDetail
{
	constexpr float ElevMaxDeg = 84.f;
	constexpr float FocusUpCm = 100.f;

	/** Courbe du segment qui arrive à une clé : linéaire, ralentie, accélérée, les deux. */
	int32 EaseOf(const FString& Name)
	{
		return Name == FString(TEXT("out")) ? 1 : (Name == FString(TEXT("in")) ? 2 : (Name == FString(TEXT("inout")) ? 3 : 0));
	}

	float Curve(int32 Ease, float U)
	{
		const float K = FMath::Clamp(U, 0.f, 1.f);
		switch (Ease)
		{
		case 1: return 1.f - (1.f - K) * (1.f - K);
		case 2: return K * K;
		case 3: return K * K * (3.f - 2.f * K);
		default: return K;
		}
	}

	float Wrap(float Deg)
	{
		float D = FMath::Fmod(Deg + 180.f, 360.f);
		if (D < 0.f)
		{
			D += 360.f;
		}
		return D - 180.f;
	}
}

float FBSEndShot::FTrack::At(float T, float Fallback) const
{
	if (Points.Num() == 0)
	{
		return Fallback;
	}
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		if (T <= Points[I].T)
		{
			if (I == 0)
			{
				return Points[0].V;
			}
			const FTrackKey& A = Points[I - 1];
			const FTrackKey& B = Points[I];
			return FMath::Lerp(A.V, B.V, BSEndShotDetail::Curve(B.Ease, (T - A.T) / FMath::Max(B.T - A.T, 0.0001f)));
		}
	}
	return Points.Last().V;
}

FVector FBSEndShot::Orbit(const FVector& Aim, float RefRad, float YawDeg, float ElevDeg, float DistCm)
{
	const float A = RefRad + FMath::DegreesToRadians(YawDeg);
	const float E = FMath::DegreesToRadians(FMath::Clamp(ElevDeg, -BSEndShotDetail::ElevMaxDeg, BSEndShotDetail::ElevMaxDeg));
	const FVector Flat(FMath::Cos(A), FMath::Sin(A), 0.0);
	return Aim + (Flat * FMath::Cos(E) + FVector(0, 0, FMath::Sin(E))) * FMath::Max(DistCm, 5.f);
}

void FBSEndShot::Begin(const FBSVfxSheet& Look, const FVector& Feet, const FVector& Facing, const FVector& Eye, const FVector& EyeDir, float FovDeg)
{
	using namespace BSEndShotDetail;
	Keys.Reset();
	Yaw = Elev = Dist = Fov = AimUp = AimSide = FTrack();
	const int32 Count = Look.Json.ArrayNum(TEXT("shot.keys"));
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Row = FBSFlatJson::Key(FString(TEXT("shot.keys")), I);
		const float T = Look.Json.NumberOr(FBSFlatJson::Key(Row, FString(TEXT("t"))), 0.f);
		const int32 Ease = EaseOf(Look.Json.TextOr(FBSFlatJson::Key(Row, FString(TEXT("ease"))), FString()));
		Keys.Add(T);
		const auto Put = [&](FTrack& Track, const TCHAR* Field)
		{
			float V = 0.f;
			if (Look.Json.Number(FBSFlatJson::Key(Row, FString(Field)), V))
			{
				FTrackKey Key;
				Key.T = T;
				Key.V = V;
				Key.Ease = Ease;
				Track.Points.Add(Key);
			}
		};
		Put(Yaw, TEXT("yaw"));
		Put(Elev, TEXT("elev"));
		Put(Dist, TEXT("dist"));
		Put(Fov, TEXT("fov"));
		Put(AimUp, TEXT("aim_up"));
		Put(AimSide, TEXT("aim_side"));
	}
	DriftDegS = Look.Json.NumberOr(TEXT("shot.drift_deg_s"), 0.f);
	BlendS = FMath::Max(Look.Json.NumberOr(TEXT("shot.blend_in_s"), 1.2f), 0.01f);
	MinHeightCm = Look.Json.NumberOr(TEXT("min_height_m"), 0.3f) * 100.f;
	Anchor = Feet;
	SwingDeg = 0.f;
	LiftDeg = 0.f;

	// Repère du plan : le dos du héros est à 0, son visage à 180. Godot prend le côté de la caméra de jeu, et montre le dos
	// d'un héros qui lui faisait face ; ici le visage est toujours cadré.
	const FVector Back = FVector(-Facing.X, -Facing.Y, 0.0).IsNearlyZero() ? FVector(Eye.X - Feet.X, Eye.Y - Feet.Y, 0.0) : FVector(-Facing.X, -Facing.Y, 0.0);
	RefYaw = static_cast<float>(FMath::Atan2(Back.Y, Back.X));

	// Pose de départ en orbite : le raccord tourne autour du héros au lieu de le traverser
	const FVector Dir = EyeDir.IsNearlyZero() ? FVector(1, 0, 0) : EyeDir.GetSafeNormal();
	const float Reach = FMath::Max(static_cast<float>(FVector::DotProduct(Feet + FVector(0, 0, FocusUpCm) - Eye, Dir)), 50.f);
	From.Eye = Eye;
	From.Aim = Eye + Dir * Reach;
	From.FovDeg = FovDeg;
	FromDist = Reach;
	FromElev = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(static_cast<float>(-Dir.Z), -1.f, 1.f)));
	FromYaw = Wrap(FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(-Dir.Y, -Dir.X))) - FMath::RadiansToDegrees(RefYaw));
	// L'orbite passe du côté où la caméra se trouve déjà
	Side = FromYaw < 0.f ? -1.f : 1.f;
}

FBSEndShot::FValues FBSEndShot::Sample(float T) const
{
	const FValues Rest;
	FValues V;
	const float Last = Keys.Num() > 0 ? Keys.Last() : 0.f;
	V.Yaw = (Yaw.At(T, Rest.Yaw) + DriftDegS * FMath::Max(T - Last, 0.f)) * Side;
	V.Elev = FMath::Clamp(Elev.At(T, Rest.Elev), -BSEndShotDetail::ElevMaxDeg, BSEndShotDetail::ElevMaxDeg);
	V.DistM = Dist.At(T, Rest.DistM) * ReachShare;
	V.AimUpM = AimUp.At(T, Rest.AimUpM);
	V.AimSideM = AimSide.At(T, Rest.AimSideM);
	V.Fov = Fov.At(T, Rest.Fov);
	return V;
}

FBSEndShot::FPose FBSEndShot::At(float T) const
{
	const FValues V = Sample(bStill ? GetLastKey() : T);
	const float W = bStill || bCut ? 1.f : BSEndShotDetail::Curve(3, T / BlendS);
	const FVector Right(-FMath::Sin(RefYaw), FMath::Cos(RefYaw), 0.0);
	const FVector Goal = Anchor + FVector(0, 0, V.AimUpM * 100.f) + Right * (V.AimSideM * 100.f);
	FPose P;
	P.Aim = From.Aim + (Goal - From.Aim) * W;
	P.Eye = Orbit(P.Aim, RefYaw, FMath::Lerp(FromYaw, V.Yaw + SwingDeg, W), FMath::Lerp(FromElev, V.Elev + LiftDeg, W), FMath::Lerp(FromDist, V.DistM * 100.f, W));
	P.Eye.Z = FMath::Max(P.Eye.Z, Anchor.Z + static_cast<double>(FMath::Min(MinHeightCm, static_cast<float>(From.Eye.Z - Anchor.Z))));
	P.FovDeg = FMath::Lerp(From.FovDeg, V.Fov > 0.f ? V.Fov : From.FovDeg, W);
	return P;
}

void FBSEndShot::Follow(const FVector& Feet, float Dt)
{
	Anchor += (Feet - Anchor) * static_cast<double>(1.f - FMath::Exp(-7.f * FMath::Max(Dt, 0.f)));
}

float FBSEndShot::FreeShare(const FVector& Origin, const FVector& Goal, const FVector& BoxMin, const FVector& BoxMax)
{
	const double A[3] = {Origin.X, Origin.Y, Origin.Z};
	const double B[3] = {Goal.X, Goal.Y, Goal.Z};
	const double Lo[3] = {BoxMin.X, BoxMin.Y, BoxMin.Z};
	const double Hi[3] = {BoxMax.X, BoxMax.Y, BoxMax.Z};
	double In = 0.0;
	double Out = 1.0;
	bool bFromInside = true;
	for (int32 I = 0; I < 3; ++I)
	{
		bFromInside &= A[I] >= Lo[I] && A[I] <= Hi[I];
		const double Way = B[I] - A[I];
		if (FMath::Abs(Way) < 1e-6)
		{
			if (A[I] < Lo[I] || A[I] > Hi[I])
			{
				return 1.f;
			}
			continue;
		}
		const double T0 = (Lo[I] - A[I]) / Way;
		const double T1 = (Hi[I] - A[I]) / Way;
		In = FMath::Max(In, FMath::Min(T0, T1));
		Out = FMath::Min(Out, FMath::Max(T0, T1));
	}
	if (In > Out)
	{
		return 1.f;
	}
	if (bFromInside)
	{
		// Le héros est collé au boss : seul compte un objectif encore pris dans le corps
		return Out >= 1.0 ? 0.f : 1.f;
	}
	return static_cast<float>(In);
}

float FBSEndShot::FreePast(const FVector& Origin, const FVector& Goal, const FVector& Ball, float RadiusCm)
{
	const FVector Way = Goal - Origin;
	const double Length = Way.Size();
	const double Radius = static_cast<double>(RadiusCm);
	if (Length < 1.0 || (Ball - Origin).Size() <= Radius)
	{
		return 1.f;
	}
	const double Along = FMath::Clamp(FVector::DotProduct(Ball - Origin, Way) / Length, 0.0, Length);
	if ((Ball - (Origin + Way * (Along / Length))).Size() >= Radius)
	{
		return 1.f;
	}
	return static_cast<float>(FMath::Max(Along - Radius, 0.0) / Length);
}

float FBSEndShot::BoneRadius(const FVector& Origin, const FVector& Bone, float RadiusCm)
{
	return FMath::Min(RadiusCm, static_cast<float>((Bone - Origin).Size()) * 0.85f);
}

float FBSEndShot::Foreground(const FPose& Pose, const TArray<FVector>& Bones, float RadiusCm)
{
	constexpr int32 Columns = 10;
	constexpr double Wide = 16.0 / 9.0;
	const FVector Look = Pose.Aim - Pose.Eye;
	const double Reach = Look.Size();
	const FVector Ahead = Look.GetSafeNormal();
	const FVector Right = FVector::CrossProduct(FVector(0, 0, 1), Ahead).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Ahead, Right);
	const double Half = std::tan(static_cast<double>(FMath::DegreesToRadians(FMath::Clamp(Pose.FovDeg, 5.f, 150.f))) * 0.5);
	bool Hit[Columns] = {};
	for (const FVector& Bone : Bones)
	{
		const FVector To = Bone - Pose.Eye;
		const double Depth = FVector::DotProduct(To, Ahead);
		if (Depth < -static_cast<double>(RadiusCm) || Depth > Reach - 30.0) { continue; } // derrière l'œil ou derrière le héros
		const double Near = FMath::Max(Depth, 40.0);
		const double Size = static_cast<double>(RadiusCm) / (Near * Half);
		if (std::fabs(FVector::DotProduct(To, Up) / (Near * Half)) - Size > 1.0) { continue; } // hors cadre, en haut ou en bas
		const double Mid = FVector::DotProduct(To, Right) / (Near * Half * Wide);
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			const double At = (static_cast<double>(Column) + 0.5) / static_cast<double>(Columns) * 2.0 - 1.0;
			Hit[Column] = Hit[Column] || std::fabs(At - Mid) < Size / Wide;
		}
	}
	int32 Eaten = 0;
	for (const bool bHit : Hit) { Eaten += bHit ? 1 : 0; }
	return static_cast<float>(Eaten) / static_cast<float>(Columns);
}

FVector FBSEndShot::StepOut(const FVector& Feet, const TArray<FVector>& Points, float RadiusCm, TFunctionRef<bool(const FVector&)> Open)
{
	constexpr double StepCm = 40.0;
	constexpr int32 Steps = 30;
	constexpr int32 Ways = 16;
	constexpr double ManCm = 200.0;
	const double Radius = static_cast<double>(RadiusCm);
	const auto Clear = [&](const FVector& At)
	{
		for (const FVector& P : Points)
		{
			// Une pièce qui passe bien au-dessus de sa tête ne le gêne pas
			if (P.Z - Radius > Feet.Z + ManCm) { continue; }
			const double X = P.X - At.X, Y = P.Y - At.Y;
			if (X * X + Y * Y < Radius * Radius) { return false; }
		}
		return true;
	};
	if (Clear(Feet)) { return FVector::ZeroVector; }
	for (int32 S = 1; S <= Steps; ++S)
	{
		for (int32 W = 0; W < Ways; ++W)
		{
			const double A = 2.0 * PI * static_cast<double>(W) / Ways;
			const FVector Go(FMath::Cos(A) * StepCm * S, FMath::Sin(A) * StepCm * S, 0.0);
			if (Clear(Feet + Go) && Open(Go)) { return Go; }
		}
	}
	return FVector::ZeroVector;
}

FVector FBSEndShot::LampAt(const FVector& OffsetM, const FVector& Eye) const
{
	FVector ToEye(Eye.X - Anchor.X, Eye.Y - Anchor.Y, 0.0);
	ToEye = ToEye.IsNearlyZero() ? FVector(1, 0, 0) : ToEye.GetSafeNormal();
	const FVector Across(-ToEye.Y, ToEye.X, 0.0);
	return Anchor + (Across * OffsetM.X + FVector(0, 0, OffsetM.Y) + ToEye * OffsetM.Z) * 100.0;
}

float FBSEndShot::EaseRoom(float Now, float Wanted, float Dt)
{
	return Wanted < Now ? Wanted : Now + (Wanted - Now) * (1.f - FMath::Exp(-2.f * Dt));
}

void FBSEndMotes::Load(const FBSVfxSheet& Look)
{
	Count = Look.I(TEXT("embers.count"), 0);
	LifeS = FMath::Max(Look.N(TEXT("embers.lifetime_s"), 3.5f), 0.1f);
	RadiusCm = Look.N(TEXT("embers.radius_m"), 2.5f) * 100.f;
	HeightCm = Look.N(TEXT("embers.height_m"), 1.f) * 100.f;
	RiseCm = Look.N(TEXT("embers.rise"), 0.5f) * 100.f;
	SpeedMin = Look.N(TEXT("embers.speed_min"), 0.2f) * 100.f;
	SpeedMax = Look.N(TEXT("embers.speed_max"), 0.7f) * 100.f;
	SizeCm = Look.N(TEXT("embers.size_m"), 0.05f) * 50.f;
	ScaleMin = Look.N(TEXT("embers.scale_min"), 0.5f);
	ScaleMax = Look.N(TEXT("embers.scale_max"), 1.f);
	Tint = Look.Color(TEXT("embers.color"));
	// Clé facultative : seules les cendres la donnent
	bAsh = Look.Json.TextOr(TEXT("embers.blend"), FString(TEXT("add"))) == TEXT("mix");
}

void BSEndFx::DrawMotes(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSEndMotes& Air, const FVector& Feet, float TimeS, float Power, const FVector& Eye, float EnergyRef)
{
	const FVector Middle = Feet + FVector(0, 0, static_cast<double>(Air.HeightCm));
	const float Way = Air.RiseCm >= 0.f ? 1.f : -1.f;
	const FVector2D Crisp(0.0, -1.0);
	for (int32 I = 0; I < Air.Count; ++I)
	{
		const float Clock = TimeS / Air.LifeS + BSVfxMath::Hash(I, 201);
		const int32 Turn = FMath::FloorToInt(Clock);
		const float U = Clock - static_cast<float>(Turn);
		const float Age = U * Air.LifeS;
		// Chaque retour naît ailleurs
		const int32 K = I + Turn * 131;
		const float A = 2.f * PI * BSVfxMath::Hash(K, 202);
		const float Up = 2.f * BSVfxMath::Hash(K, 203) - 1.f;
		const float Far = Air.RadiusCm * FMath::Pow(BSVfxMath::Hash(K, 204), 1.f / 3.f);
		const float Flat = FMath::Sqrt(FMath::Max(1.f - Up * Up, 0.f));
		const float Lean = FMath::DegreesToRadians(25.f) * BSVfxMath::Hash(K, 205);
		const float B = 2.f * PI * BSVfxMath::Hash(K, 206);
		const FVector Dir(FMath::Sin(Lean) * FMath::Cos(B), FMath::Sin(Lean) * FMath::Sin(B), Way * FMath::Cos(Lean));
		FVector At = Middle + FVector(Flat * FMath::Cos(A), Flat * FMath::Sin(A), Up) * static_cast<double>(Far)
			+ Dir * static_cast<double>(FMath::Lerp(Air.SpeedMin, Air.SpeedMax, BSVfxMath::Hash(K, 207)) * Age) + FVector(0, 0, 0.5 * Air.RiseCm * Age * Age);
		// L'air tiède les balance
		const float Sway = 9.f * U;
		At += FVector(FMath::Sin(Age * 1.9f + A), FMath::Cos(Age * 1.6f + B), 0.0) * static_cast<double>(Sway);
		if (At.Z < Feet.Z + 1.0)
		{
			continue; // passée sous le sol ou déposée
		}
		const float Shape = U < 0.2f ? U / 0.2f : 1.f - (U - 0.2f) / 0.8f;
		const float Half = Air.SizeCm * FMath::Lerp(Air.ScaleMin, Air.ScaleMax, BSVfxMath::Hash(K, 208)) * Shape;
		const FVector ToEye = Eye - At;
		const double Reach = ToEye.Size();
		if (Half < 0.05f || Reach < 30.0)
		{
			continue; // collée à l'objectif, elle remplirait l'image
		}
		FVector Right, Over;
		BSVfxMath::Basis(ToEye / Reach, Right, Over);
		if (Air.bAsh)
		{
			// Flocon qui tournoie : tantôt de face, tantôt par la tranche
			const float Spin = Age * FMath::Lerp(1.2f, 2.8f, BSVfxMath::Hash(K, 209)) + A;
			const FVector X = (Right * FMath::Cos(Spin) + Over * FMath::Sin(Spin)) * static_cast<double>(Half);
			const FVector Y = (Over * FMath::Cos(Spin) - Right * FMath::Sin(Spin)) * static_cast<double>(Half * (0.35f + 0.65f * FMath::Abs(FMath::Sin(Spin * 0.7f))));
			const FLinearColor C = BSVfxMath::WithAlpha(Air.Tint, FMath::Clamp(Power, 0.f, 1.f));
			Dust.Quad(At - X - Y, At + X - Y, At + X + Y, At - X + Y, C, C, C, C, FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1));
			continue;
		}
		const float Flicker = 0.75f + 0.25f * FMath::Sin(Age * FMath::Lerp(7.f, 13.f, BSVfxMath::Hash(K, 210)) + A);
		const FLinearColor Heart = BSVfxMath::WithAlpha(BSVfxMath::Mix(Air.Tint, FLinearColor(1.f, 1.f, 1.f), 0.35f), Power * Flicker / FMath::Max(EnergyRef, 0.01f));
		const FLinearColor Rim = BSVfxMath::WithAlpha(Air.Tint, 0.f);
		constexpr int32 Sides = 6;
		for (int32 S = 0; S < Sides; ++S)
		{
			const float A0 = 2.f * PI * static_cast<float>(S) / static_cast<float>(Sides);
			const float A1 = 2.f * PI * static_cast<float>(S + 1) / static_cast<float>(Sides);
			Glow.Tri(At, At + (Right * FMath::Cos(A0) + Over * FMath::Sin(A0)) * static_cast<double>(Half),
				At + (Right * FMath::Cos(A1) + Over * FMath::Sin(A1)) * static_cast<double>(Half), Heart, Rim, Rim, Crisp, Crisp, Crisp);
		}
	}
}
