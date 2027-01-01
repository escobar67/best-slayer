#include "Presentation/BSBossFraming.h"

namespace
{
	/** Angle (degrés) d'un point vu à DistanceM et HeightM de la caméra. */
	float FramingElevationDeg(float HeightM, float DistanceM)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(HeightM, FMath::Max(DistanceM, 0.1f)));
	}

	float FramingEdgeDeg(float Screen, float VerticalFovDeg)
	{
		return FMath::RadiansToDegrees(FMath::Atan(Screen * FMath::Tan(FMath::DegreesToRadians(VerticalFovDeg * 0.5f))));
	}

	/** Part du bras que le décor laisse : le moteur ramène l'objectif vers l'attache, épaule et descente comprises. */
	float FramingLeft(const FBSBossFraming::FScene& Scene, const FBSBossFraming::FShot& Shot)
	{
		return FMath::Min(Scene.FreeArmM / FMath::Max(Scene.ArmM + Shot.ExtraArmM, 0.1f), 1.f);
	}

	/** Objectif, vu des pieds du héros : recul (m, vers l'arrière) et hauteur. */
	void FramingLens(const FBSBossFraming::FScene& Scene, const FBSBossFraming::FShot& Shot, float& OutBackM, float& OutHeightM)
	{
		const float Left = FramingLeft(Scene, Shot);
		const float Arm = (Scene.ArmM + Shot.ExtraArmM) * Left;
		const float Down = Shot.DropM * Left;
		const float P = FMath::DegreesToRadians(Scene.PitchDeg);
		OutBackM = Arm * FMath::Cos(P) - Down * FMath::Sin(P);
		OutHeightM = FMath::Max(Scene.PivotHeightM - Arm * FMath::Sin(P) - Down * FMath::Cos(P), Scene.LensFloorM);
	}

	/** Part de A à B parcourue par V, bornée. */
	float FramingRamp(float V, float A, float B)
	{
		return FMath::Clamp((V - A) / FMath::Max(B - A, 0.001f), 0.f, 1.f);
	}

	/** Efforts essayés par dichotomie : 1/4096 de précision, invisible. */
	constexpr int32 FramingSteps = 12;
	constexpr float FramingPeakSlackM = 0.1f;
	/** Sommet d'un boss au repos, en part de sa capsule. */
	constexpr float FramingRestTop = 1.2f;
	/** Place des pieds du héros qui exécute, du centre (0) au bord bas de l'image (1). */
	constexpr float FramingFeetShare = 0.74f;
	/** Jamais plus bas : le haut du boss cède avant les pieds du héros. */
	constexpr float FramingFeetLast = 0.86f;
	/** Haut de la tête d'un boss à genoux, en part de la hauteur de son torse. */
	constexpr float FramingKneelHead = 1.4f;
	/** Sous cette part de bras, la descente n'est plus allongée : elle passerait trop loin sous le sol. */
	constexpr float FramingLeastLeft = 0.3f;
}

float FBSBossFraming::TiltDeg(const FView& View) const
{
	const float TopOffDeg = FramingEdgeDeg(TopScreen, View.VerticalFovDeg);
	const float HeroOffDeg = FramingEdgeDeg(HeroScreen, View.VerticalFovDeg);
	const float Wanted = FramingElevationDeg(View.BossTopM - View.CameraHeightM, View.BossDistanceM) - TopOffDeg - View.PitchDeg;
	const float Allowed = FramingElevationDeg(HeroKeepM - View.CameraHeightM, View.HeroDistanceM) + HeroOffDeg - View.PitchDeg;
	return FMath::Clamp(FMath::Min(Wanted, Allowed), 0.f, MaxTiltDeg);
}

float FBSBossFraming::BetweenDeg(const FScene& Scene, const FShot& Shot, float RiseM, const FPoint& Point)
{
	float Back = 0.f;
	float Height = 0.f;
	FramingLens(Scene, Shot, Back, Height);
	const float Half = FMath::Tan(FMath::DegreesToRadians((Scene.VerticalFovDeg + Shot.FovAddDeg) * 0.5f));
	const auto Edge = [Half](float Share) { return FMath::RadiansToDegrees(FMath::Atan(Half * Share)); };
	// Ses pieds en bas de l'image, le plus d'adversaire possible au-dessus ; puis le point frappé ne sort pas
	const float Feet = FramingElevationDeg(RiseM - Height, Back) + Edge(FramingFeetShare);
	const float There = FramingElevationDeg(Point.HeightM - Height, FMath::Max(Point.AheadM + Back, 0.5f)) - Edge(FramingFeetShare);
	const float Last = FramingElevationDeg(RiseM - Height, Back) + Edge(FramingFeetLast);
	return FMath::Max(Feet, FMath::Min(There, Last)) - Scene.PitchDeg;
}

void FBSBossFraming::Kneel(FScene& Scene, const FPoint& Chest)
{
	FPoint Head = Chest;
	Head.HeightM = Chest.HeightM * FramingKneelHead;
	if (Scene.TallM > 0.f) { Head.HeightM = FMath::Min(Head.HeightM, Scene.TallM); }
	Scene.TallM = Head.HeightM;
	Scene.bWholeHero = true;
	Scene.Points.Reset();
	Scene.Points.Add(Head);
}

bool FBSBossFraming::Project(const FScene& Scene, const FShot& Shot, const FPoint& Point, FVector2D& OutScreen)
{
	float Back = 0.f;
	float Height = 0.f;
	FramingLens(Scene, Shot, Back, Height);
	const float Q = FMath::DegreesToRadians(Scene.PitchDeg + Shot.TiltDeg);
	const float X = Point.AheadM + Back;
	const float Z = Point.HeightM - Height;
	const float Depth = X * FMath::Cos(Q) + Z * FMath::Sin(Q);
	if (Depth < 0.1f) { return false; }
	const float Half = FMath::Tan(FMath::DegreesToRadians((Scene.VerticalFovDeg + Shot.FovAddDeg) * 0.5f));
	OutScreen.X = static_cast<double>((Point.SideM - Scene.ShoulderM * FramingLeft(Scene, Shot) - Shot.ShoulderAddM) / (Depth * Half * Scene.Aspect));
	OutScreen.Y = static_cast<double>((Z * FMath::Cos(Q) - X * FMath::Sin(Q)) / (Depth * Half));
	return true;
}

bool FBSBossFraming::Try(const FScene& Scene, float Effort, FShot& Out) const
{
	// Dans l'ordre : reculer, descendre l'objectif, puis seulement élargir le champ (qui déforme)
	Out.Effort = Effort;
	Out.ExtraArmM = ExtraArmM * FramingRamp(Effort, 0.f, 0.5f);
	const float Widest = FMath::Clamp(FovCeilingDeg - Scene.VerticalFovDeg, 0.f, FovAddDeg);
	Out.FovAddDeg = Widest * FramingRamp(Effort, 0.5f, 1.f);
	Out.DropM = 0.f;
	Out.TiltDeg = 0.f;
	float Back = 0.f;
	float Height = 0.f;
	FramingLens(Scene, Out, Back, Height);
	// Le mur raccourcit aussi la descente : demandée plus longue, l'objectif arrive bien à la hauteur voulue
	const float Left = FramingLeft(Scene, Out);
	Out.DropM = FMath::Min(DropM * FramingRamp(Effort, 0.3f, 0.8f), FMath::Max(Height - FloorM, 0.f)) / FMath::Max(Left, FramingLeastLeft);
	Out.ShoulderAddM = FMath::Max(Scene.ShoulderM * (CornerShoulder - Left), 0.f);
	FramingLens(Scene, Out, Back, Height);

	const float Fov = Scene.VerticalFovDeg + Out.FovAddDeg;
	float Lowest = -180.f; // regard le plus bas qui garde encore le sommet du boss
	for (const FPoint& P : Scene.Points)
	{
		Lowest = FMath::Max(Lowest, FramingElevationDeg(P.HeightM - Height, P.AheadM + Back) - FramingEdgeDeg(TopScreen, Fov));
	}
	if (HeadScreen > -1.f && Scene.TallM > 0.f && Scene.Points.Num() > 0)
	{
		Lowest = FMath::Min(Lowest, FramingElevationDeg(Scene.TallM - Height, Scene.Points[0].AheadM + Back) - FramingEdgeDeg(HeadScreen, Fov));
	}
	const float Highest = FramingElevationDeg(HeroKeepM - Height, Back) + FramingEdgeDeg(HeroScreen, Fov);
	bool bFits = Lowest <= Highest;
	float Look = FMath::Max(Lowest, Scene.PitchDeg);
	if (!bFits)
	{
		// Le héros garde au moins la poitrine et la tête : le sommet du boss cède le reste
		const float Last = FramingElevationDeg(HeroLastKeepM - Height, Back) + FramingEdgeDeg(0.97f, Fov);
		Look = FMath::Max(FMath::Min(Lowest, FMath::Max(Highest, Last)), Scene.PitchDeg);
	}
	if (Scene.bWholeHero) { Look = FMath::Min(Look, FramingElevationDeg(-Height, Back) + FramingEdgeDeg(FramingFeetLast, Fov)); }
	Out.TiltDeg = FMath::Clamp(Look - Scene.PitchDeg, Scene.bWholeHero ? -MaxTiltDeg : 0.f, MaxTiltDeg);
	for (int32 I = 0; bFits && I < Scene.Points.Num(); ++I)
	{
		FVector2D At = FVector2D::ZeroVector;
		bFits = Project(Scene, Out, Scene.Points[I], At) && FMath::Abs(At.X) <= static_cast<double>(SideScreen);
	}
	return bFits;
}

FBSBossFraming FBSBossFraming::Cornered(const FScene& Scene) const
{
	FBSBossFraming Out = *this;
	const float Share = CornerTiltDeg > 0.f ? FramingRamp(Scene.TallM, TallFromM, TallFullM) * FramingRamp(-Scene.FreeArmM, -CornerFromM, -CornerFullM) : 0.f;
	Out.MaxTiltDeg += (CornerTiltDeg - MaxTiltDeg) * Share;
	Out.DropM += (CornerDropM - DropM) * Share;
	// Champ : mouvements réduits l'ont mis à zéro, il y reste
	if (FovAddDeg > 0.f) { Out.FovAddDeg += (CornerFovAddDeg - FovAddDeg) * Share; }
	Out.FovCeilingDeg += (CornerCeilingDeg - FovCeilingDeg) * Share;
	if (CornerShoulder > 0.f) { Out.CornerShoulder = 1.f + (CornerShoulder - 1.f) * FramingRamp(-Scene.FreeArmM, -CornerFromM, -CornerFullM); }
	return Out;
}

FBSBossFraming::FShot FBSBossFraming::Solve(const FScene& Scene) const
{
	FShot Out;
	if (Scene.Points.Num() == 0) { return Out; }
	if (PeakShare > 0.f && Scene.TallM > 0.f)
	{
		FScene Capped = Scene;
		for (FPoint& P : Capped.Points) { P.HeightM = FMath::Min(P.HeightM, Scene.TallM * PeakShare); }
		FBSBossFraming Free = *this;
		Free.PeakShare = 0.f;
		return Free.Solve(Capped);
	}
	const FBSBossFraming Room = Cornered(Scene);
	if (!Room.Try(Scene, 0.f, Out))
	{
		float Low = 0.f;
		float High = 1.f;
		for (int32 I = 0; I < FramingSteps; ++I)
		{
			const float Middle = (Low + High) * 0.5f;
			(Room.Try(Scene, Middle, Out) ? High : Low) = Middle;
		}
		Room.Try(Scene, High, Out);
	}
	// Le joueur baisse les yeux vers le sol : le cadrage lui rend une part de l'image au lieu de la retenir
	const float Lowered = FMath::Max(RestPitchDeg - LookFreeDeg - Scene.PitchDeg, 0.f);
	if (Out.TiltDeg > 0.f) { Out.TiltDeg = FMath::Max(Out.TiltDeg - Lowered * LookShare, 0.f); }
	// Boss sur le côté ou dans le dos : la caméra redevient celle du jeu
	const float Share = 1.f - FramingRamp(FMath::Abs(Scene.AsideDeg), AsideNearDeg, AsideFarDeg);
	const float Soft = Share * Share * (3.f - 2.f * Share);
	Out.ExtraArmM *= Soft;
	Out.DropM *= Soft;
	Out.ShoulderAddM *= Soft;
	Out.TiltDeg *= Soft;
	Out.FovAddDeg *= Soft;
	Out.Effort *= Soft;
	return Out;
}

void FBSCalmSpring::Step(float Target, float K, float MaxSpeed, float Dt)
{
	if (Dt <= 0.f || K <= 0.f) { return; }
	const float Off = Value - Target;
	const float Push = Speed + K * Off;
	const float Fade = FMath::Exp(-K * Dt);
	const float Next = Target + (Off + Push * Dt) * Fade;
	const float NextSpeed = (Speed - Push * K * Dt) * Fade;
	const float Reach = MaxSpeed * Dt;
	if (FMath::Abs(Next - Value) > Reach)
	{
		Speed = Next > Value ? MaxSpeed : -MaxSpeed;
		Value += Next > Value ? Reach : -Reach;
		return;
	}
	Value = Next;
	Speed = NextSpeed;
}

void FBSHeldPeak::Step(float Seen, float HoldS, float FallPerS, float Dt)
{
	// À quelques centimètres du sommet, il y est revenu : un balancement régulier ne relâche jamais la tenue
	if (Seen >= Value - FramingPeakSlackM)
	{
		Value = FMath::Max(Value, Seen);
		BelowS = 0.f;
		return;
	}
	BelowS += Dt;
	if (BelowS > HoldS) { Value = FMath::Max(Value - FallPerS * FMath::Min(Dt, BelowS - HoldS), Seen); }
}

void FBSBossLens::Step(const FBSBossFraming& Rules, const FPace& Pace, const FBSBossFraming::FScene* Scene, float Dt)
{
	FBSBossFraming::FShot Want;
	float Rest = 0.f;
	if (Scene)
	{
		FBSBossFraming::FScene Held = *Scene;
		const float LongestM = Held.ArmM + Rules.ExtraArmM;
		Blocked.Step(FMath::Max(LongestM - Held.FreeArmM, 0.f), Pace.CornerHoldS, Pace.CornerBackMS, Dt);
		if (Blocked.Value > 0.f) { Held.FreeArmM = FMath::Min(Held.FreeArmM, LongestM - Blocked.Value); }
		if (Peaks.Num() != Held.Points.Num())
		{
			Peaks.Reset();
			for (int32 I = 0; I < Held.Points.Num(); ++I) { Peaks.Add(FBSHeldPeak()); }
		}
		for (int32 I = 0; I < Held.Points.Num(); ++I)
		{
			Peaks[I].Step(Held.Points[I].HeightM, Pace.HoldS, Pace.FallMS, Dt);
			Held.Points[I].HeightM = Peaks[I].Value;
		}
		Want = Rules.Solve(Held);
		if (Held.Points.Num() > 0)
		{
			FBSBossFraming::FPoint Top = Held.Points[0];
			Top.HeightM = FMath::Min(Top.HeightM, Held.TallM * FramingRestTop);
			Held.Points.Reset();
			Held.Points.Add(Top);
			Rest = FMath::Min(Rules.Solve(Held).TiltDeg, Want.TiltDeg);
		}
	}
	else
	{
		Forget();
		Blocked.Clear();
	}
	Arm.Step(Want.ExtraArmM, Pace.K, Pace.MaxArmMS, Dt);
	Drop.Step(Want.DropM, Pace.K, Pace.MaxArmMS, Dt);
	Shoulder.Step(Want.ShoulderAddM, Pace.K, Pace.MaxArmMS, Dt);
	Tilt.Step(Want.TiltDeg, Pace.K, Pace.MaxTiltDegS, Dt);
	Steady.Step(Rest, Pace.K, Pace.MaxTiltDegS, Dt);
	Fov.Step(Want.FovAddDeg, Pace.K, Pace.MaxFovDegS, Dt);
}
