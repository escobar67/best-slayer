#include "Hero/Severe/BSSevereCrescents.h"

namespace
{
	constexpr float CrescentTau = 2.f * PI;

	FVector CrescentLerp(const FVector& A, const FVector& B, float T)
	{
		return A + (B - A) * T;
	}

	float CrescentClamp01(float V)
	{
		return FMath::Clamp(V, 0.f, 1.f);
	}

	/** smoothstep de Godot. */
	float CrescentSmoothStep(float From, float To, float X)
	{
		if (X <= From)
		{
			return 0.f;
		}
		if (X >= To)
		{
			return 1.f;
		}
		const float T = (X - From) / (To - From);
		return T * T * (3.f - 2.f * T);
	}

	int32 CrescentPosMod(int32 A, int32 N)
	{
		const int32 M = A % N;
		return M < 0 ? M + N : M;
	}

	float CrescentFPosMod(float A, float N)
	{
		const float M = FMath::Fmod(A, N);
		return M < 0.f ? M + N : M;
	}

	/** Vector3.rotated(UP, a) de Godot (repère Godot, Y en haut). */
	FVector CrescentRotateUp(const FVector& V, float A)
	{
		const double C = FMath::Cos(A);
		const double S = FMath::Sin(A);
		return FVector(V.X * C + V.Z * S, V.Y, -V.X * S + V.Z * C);
	}

	/** Vector3.rotated(RIGHT, a) de Godot (axe X). */
	FVector CrescentRotateRight(const FVector& V, float A)
	{
		const double C = FMath::Cos(A);
		const double S = FMath::Sin(A);
		return FVector(V.X, V.Y * C - V.Z * S, V.Y * S + V.Z * C);
	}

	FVector CrescentRotateYaw(const FVector& V, float Deg)
	{
		const float R = FMath::DegreesToRadians(Deg);
		const double C = FMath::Cos(R);
		const double S = FMath::Sin(R);
		return FVector(V.X * C - V.Y * S, V.X * S + V.Y * C, V.Z);
	}

	/** `dir.cross(UP)` de Godot passé en Unreal : la droite à plat de Dir, de longueur = sa longueur à plat. */
	FVector CrescentRightOf(const FVector& Dir)
	{
		return FVector(-Dir.Y, Dir.X, 0.0);
	}

	bool CrescentNearlySame(const FVector& A, const FVector& B)
	{
		return (A - B).SizeSquared() < 1e-8;
	}

	FVector CrescentPatternPoint(const FBSSevereOrbitPattern& P, float Angle)
	{
		FVector Offset(P.RadiusX * FMath::Cos(Angle), P.WaveAmp * FMath::Sin(P.WaveFreq * Angle), P.RadiusZ * FMath::Sin(P.Lobes * Angle));
		Offset = CrescentRotateRight(Offset, FMath::DegreesToRadians(P.TiltDeg));
		return FVector(0.0, P.Height, 0.0) + Offset;
	}

	bool CrescentRegister(TArray<uint64>& Hits, uint64 Id)
	{
		if (Hits.Contains(Id))
		{
			return false;
		}
		Hits.Add(Id);
		return true;
	}
}

void FBSSevereCrescents::Configure(const FBSSevereConfig& InConfig)
{
	Config = InConfig;
	Fragments.Reset();
	bSplitPending = false;
	bConeActive = false;
	ClockTime = 0.f;
	Lift = Config.HoverHeight;
	Pace = 1.f;
	SetExtraFragments(0);
}

void FBSSevereCrescents::SetBody(const FVector& Feet, float YawDeg)
{
	BodyFeet = Feet;
	BodyYawDeg = YawDeg;
}

void FBSSevereCrescents::SetExtraFragments(int32 Extra)
{
	const int32 Wanted = 2 + FMath::Max(Extra, 0);
	if (Wanted == Fragments.Num())
	{
		return; // une autre stat a changé : les croissants en vol gardent leur course
	}
	Reset();
	while (Fragments.Num() > Wanted)
	{
		Fragments.RemoveAt(Fragments.Num() - 1);
	}
	while (Fragments.Num() < Wanted)
	{
		FFragment F;
		F.Slot = Fragments.Num();
		Fragments.Add(F);
	}
	AssignVolleys();
	SnapToOrbit();
}

void FBSSevereCrescents::SetHaste(float Haste)
{
	const float Wanted = Config.FlightHasteFloor > 0.f ? FMath::Max(1.f / FMath::Max(Haste, 1.f), FMath::Min(Config.FlightHasteFloor, 1.f)) : 1.f;
	if (FMath::Abs(Wanted - Pace) < 1e-4f) { return; }
	// Un croissant déjà parti garde sa place sur sa course : seul le reste du trajet change d'allure
	for (FFragment& F : Fragments)
	{
		if (F.Phase == EPhase::Outbound || F.Phase == EPhase::Split || F.Phase == EPhase::Returning) { F.Elapsed *= Wanted / Pace; }
	}
	Pace = Wanted;
}

void FBSSevereCrescents::SnapToOrbit()
{
	for (FFragment& F : Fragments)
	{
		F.Pos = OrbitPosition(F);
		F.LastPos = F.Pos;
	}
}

void FBSSevereCrescents::AssignVolleys()
{
	for (FFragment& F : Fragments)
	{
		F.Volley = F.Slot % 2;
		F.Rank = F.Slot / 2;
		F.Side = F.Volley == 0 ? -1.f : 1.f;
	}
}

float FBSSevereCrescents::FinisherBonus() const
{
	return static_cast<float>(FMath::Max(0, Fragments.Num() - 2)) * Config.FinisherBonusPerExtra;
}

int32 FBSSevereCrescents::NextStep() const
{
	if (bSplitPending)
	{
		return -1;
	}
	for (const FFragment& F : Fragments)
	{
		if (F.Phase != EPhase::Orbit && F.Phase != EPhase::Outbound && F.Phase != EPhase::Parked)
		{
			return -1;
		}
	}
	for (const FFragment& F : Fragments)
	{
		if (F.Phase == EPhase::Orbit)
		{
			return F.Volley;
		}
	}
	return 2;
}

int32 FBSSevereCrescents::ReadyCount() const
{
	int32 N = 0;
	for (const FFragment& F : Fragments)
	{
		N += F.Phase == EPhase::Orbit ? 1 : 0;
	}
	return N;
}

void FBSSevereCrescents::Reserve(float Duration)
{
	for (FFragment& F : Fragments)
	{
		if (F.Phase == EPhase::Outbound || F.Phase == EPhase::Parked)
		{
			F.Hold = FMath::Max(F.Hold, Duration + FBSSevereConstants::ReserveMargin);
		}
	}
}

bool FBSSevereCrescents::Cast(int32 Step, const FVector& Direction)
{
	if (Step != NextStep())
	{
		return false;
	}
	if (Step == 2)
	{
		bSplitPending = true;
		return true;
	}
	FFragment* Next = nullptr;
	for (FFragment& F : Fragments)
	{
		if (F.Phase == EPhase::Orbit)
		{
			Next = &F;
			break;
		}
	}
	if (Next == nullptr)
	{
		return false;
	}
	FFragment& F = *Next;
	const FVector AimOrigin = BodyFeet + FVector(0, 0, FBSSevereConstants::CastOriginHeight);
	const float Rank = static_cast<float>(F.Rank);
	// Le lancer suit le viseur en hauteur : écart latéral à plat, arrivée jamais sous le sol
	const FVector Lateral = CrescentRightOf(Direction).GetSafeNormal() * F.Side;
	const float Spread = FBSSevereConstants::CastSpreadBase + FBSSevereConstants::CastSpreadPerRank * Rank;
	const FVector Finish = ClampAboveFloor(AimOrigin, Direction, Config.Range - FBSSevereConstants::CastReachLossPerRank * Rank, BodyFeet.Z,
		Config.FloorClearance) + Lateral * Spread;
	Trajectory(F, EPhase::Outbound, F.Pos,
		AimOrigin + Direction * FBSSevereConstants::CastControlForward + Lateral * (FBSSevereConstants::CastControlLateral + FBSSevereConstants::CastControlLateralPerRank * Rank), Finish);
	F.Step = Step;
	F.Direction = Direction;
	F.Hold = Config.HoldTime * Pace;
	F.Hits.Reset();
	Reserve(F.Hold - FBSSevereConstants::ReserveMargin);
	return true;
}

void FBSSevereCrescents::Slam(const FVector& Ground, float Duration)
{
	SlamTime = FMath::Max(Duration, FBSSevereConstants::SlamMinTime);
	const float Yaw = FMath::DegreesToRadians(BodyYawDeg);
	const FVector Right(-FMath::Sin(Yaw), FMath::Cos(Yaw), 0.0);
	for (FFragment& F : Fragments)
	{
		if (F.Phase != EPhase::Orbit)
		{
			continue;
		}
		const FVector Start = F.Pos;
		const FVector Finish = Ground + Right * (F.Side * (FBSSevereConstants::SlamSpreadBase + FBSSevereConstants::SlamSpreadPerRank * static_cast<float>(F.Rank)))
			+ FVector(0, 0, FBSSevereConstants::SlamLandHeight);
		Trajectory(F, EPhase::Slam, Start, Start + FVector(0, 0, FBSSevereConstants::SlamArcHeight) + Right * (F.Side * FBSSevereConstants::SlamControlLateral), Finish);
	}
}

void FBSSevereCrescents::ChargeUltimate()
{
	bSplitPending = false;
	for (FFragment& F : Fragments)
	{
		F.Phase = EPhase::Charging;
		F.Elapsed = 0.f;
		F.Start = F.Pos;
	}
}

void FBSSevereCrescents::ReleaseUltimate(const FVector& Dir, float Distance, float HalfAngleDeg, float TravelTime,
	const FVector& Origin, const IBSHeroWorld& World)
{
	ReleaseCone(Dir, Distance, HalfAngleDeg, TravelTime, Origin);
	const float Last = FMath::Max(static_cast<float>(Fragments.Num() - 1), 1.f);
	for (FFragment& F : Fragments)
	{
		const FVector Start = F.Pos;
		const float Fan = -FBSSevereConstants::UltimateFan + 2.f * FBSSevereConstants::UltimateFan * (static_cast<float>(F.Slot) / Last);
		// Godot : rotated(UP, −fan × demi-angle) ; un angle Godot positif tourne à gauche, donc lacet Unreal +fan × demi-angle
		const FVector Spread = CrescentRotateYaw(Dir, Fan * HalfAngleDeg);
		const FVector Finish = World.ClipPath(Start, Origin + FVector(0, 0, FBSSevereConstants::UltimateFinishHeight) + Spread * Distance);
		Trajectory(F, EPhase::Ultimate, Start, CrescentLerp(Start, Finish, 0.5f) + FVector(0, 0, FBSSevereConstants::UltimateArcHeight), Finish);
	}
}

void FBSSevereCrescents::ReleaseCone(const FVector& Dir, float Distance, float HalfAngleDeg, float TravelTime,
	const FVector& Origin)
{
	bConeActive = true;
	ConeOrigin = Origin;
	ConeDirection = Dir;
	ConeDistance = Distance;
	ConeHalfAngleDeg = HalfAngleDeg;
	ConeTravelTime = FMath::Max(TravelTime, 0.0001f);
	UltimateTravelTime = ConeTravelTime;
	ConeElapsed = 0.f;
	ConeHits.Reset();
}

FBSSevereCrescents::FCone FBSSevereCrescents::ConeState() const
{
	FCone C;
	if (!bConeActive)
	{
		return C;
	}
	C.bActive = true;
	C.Origin = ConeOrigin;
	C.Direction = ConeDirection;
	C.Reach = ConeDistance * CrescentClamp01(ConeElapsed / ConeTravelTime);
	C.HalfAngleDeg = ConeHalfAngleDeg;
	return C;
}

void FBSSevereCrescents::Reset()
{
	bSplitPending = false;
	bConeActive = false;
	for (FFragment& F : Fragments)
	{
		F.Phase = EPhase::Orbit;
	}
}

void FBSSevereCrescents::Recall()
{
	bSplitPending = false;
	bConeActive = false;
	for (FFragment& F : Fragments)
	{
		F.bBurning = false;
		if (F.Phase != EPhase::Orbit && F.Phase != EPhase::Returning)
		{
			BeginReturn(F);
		}
	}
}

void FBSSevereCrescents::UpdateLift(float Dt, bool bDead)
{
	// `roster_animator.gd` : le modèle flotte et se balance, il se pose à la mort ; ses croissants le suivent
	const float LiftTarget = bDead ? 0.f : Config.HoverHeight + FMath::Sin(ClockTime * FBSSevereConstants::HoverBobSpeed) * Config.HoverBob;
	Lift += (LiftTarget - Lift) * (1.f - FMath::Exp(-FBSSevereConstants::HoverFollow * Dt));
}

void FBSSevereCrescents::Tick(float Dt, IBSHeroWorld& World, IBSSevereCrescentHandler& Handler)
{
	ClockTime += Dt;
	UpdateLift(Dt, false);
	if (bConeActive)
	{
		TickCone(Dt, World, Handler);
	}
	if (bSplitPending)
	{
		bool bAllParked = true;
		for (const FFragment& F : Fragments)
		{
			bAllParked &= F.Phase == EPhase::Parked;
		}
		if (bAllParked)
		{
			StartSplit(Handler);
		}
	}
	for (int32 I = 0; I < Fragments.Num(); ++I)
	{
		FFragment& F = Fragments[I];
		F.Elapsed += Dt;
		switch (F.Phase)
		{
		case EPhase::Orbit:
			F.Pos = OrbitPosition(F);
			break;
		case EPhase::Outbound:
			if (F.Elapsed < 0.f)
			{
				F.Start = OrbitPosition(F);
				F.Pos = F.Start;
			}
			else if (Advance(F, Config.OutboundTime * Pace, F.Step, F.Hits, World, Handler))
			{
				F.Phase = EPhase::Parked;
			}
			break;
		case EPhase::Parked:
			if (!bSplitPending)
			{
				F.Hold -= Dt;
				if (F.Hold <= 0.f)
				{
					BeginReturn(F);
					F.CatchStep = Config.ReturnRadius > 0.f ? F.Step : -1;
				}
			}
			break;
		case EPhase::Split:
		{
			bOnEdge = true;
			const bool bArrived = Advance(F, Config.SplitTime * Pace, 2, SplitHits, World, Handler);
			bOnEdge = false;
			if (bArrived)
			{
				BeginReturn(F);
				F.CatchStep = Config.ReturnRadius > 0.f ? 2 : -1;
			}
			break;
		}
		case EPhase::Charging:
		{
			const float E = F.Elapsed;
			const float Spin = E * (FBSSevereConstants::ChargeSpinBase + E * FBSSevereConstants::ChargeSpinAccel);
			// Repère Godot du modèle : RIGHT × cos + UP × sin, devant elle à hauteur de poitrine
			const FVector Offset(FMath::Cos(Spin), FMath::Sin(Spin), 0.0);
			const FVector Local = FVector(0.0, FBSSevereConstants::ChargeHeight, -FBSSevereConstants::ChargeForward) + Offset * (F.Side * FBSSevereConstants::ChargeRadius);
			const FVector Dest = ModelToWorld(Local, ModelFeet(), BodyYawDeg);
			F.Pos = CrescentLerp(F.Start, Dest, FMath::Min(E / FBSSevereConstants::ChargeGatherTime, 1.f));
			break;
		}
		case EPhase::Ultimate:
		{
			const float P = CrescentClamp01(F.Elapsed / UltimateTravelTime);
			F.Pos = Curve(F.Start, F.Control, F.End, P);
			if (P >= 1.f)
			{
				BeginReturn(F);
			}
			break;
		}
		case EPhase::Slam:
		{
			const float P = CrescentClamp01(F.Elapsed / SlamTime);
			// Départ retenu puis piqué : les outils s'arment au-dessus d'elle avant de frapper le sol
			F.Pos = Curve(F.Start, F.Control, F.End, P * P);
			if (P >= 1.f)
			{
				BeginReturn(F);
			}
			break;
		}
		case EPhase::Returning:
		{
			const float P = CrescentClamp01(F.Elapsed / (Config.ReturnTime * Pace));
			const FVector Previous = F.Pos;
			F.Pos = Curve(F.Start, F.Control, OrbitPosition(F), P);
			if (F.CatchStep >= 0) { CatchMissed(F, Previous, World, Handler); }
			if (P >= 1.f)
			{
				F.Phase = EPhase::Orbit;
			}
			break;
		}
		}
	}
}

void FBSSevereCrescents::TickCone(float Dt, IBSHeroWorld& World, IBSSevereCrescentHandler& Handler)
{
	ConeElapsed += Dt;
	const float Progress = CrescentClamp01(ConeElapsed / ConeTravelTime);
	const float Reach = ConeDistance * Progress;
	TArray<uint64> Enemies;
	World.QueryWedge(ConeOrigin, ConeDirection, Reach, ConeHalfAngleDeg, Enemies);
	const FVector Eye = ConeOrigin + FVector(0, 0, FBSSevereConstants::TargetAimHeight);
	for (const uint64 Enemy : Enemies)
	{
		FVector Feet;
		if (!World.TargetFeet(Enemy, Feet))
		{
			continue;
		}
		const FVector Target = Feet + FVector(0, 0, FBSSevereConstants::TargetAimHeight);
		if (CrescentNearlySame(World.ClipPath(Eye, Target), Target) && CrescentRegister(ConeHits, Enemy))
		{
			Handler.OnCrescentHit(Enemy, UltimateHit, ConeOrigin - ConeDirection * FBSSevereConstants::ConeKnockbackBack);
		}
	}
	if (Progress >= 1.f)
	{
		bConeActive = false;
	}
}

void FBSSevereCrescents::StartSplit(IBSSevereCrescentHandler& Handler)
{
	bSplitPending = false;
	SplitHits.Reset();
	FVector Center(0, 0, 0);
	const double N = static_cast<double>(FMath::Max(Fragments.Num(), 1));
	for (FFragment& F : Fragments)
	{
		const FVector Start = F.Pos;
		Center += Start / N;
		const FVector Lateral = CrescentRightOf(F.Direction) * F.Side;
		const FVector Finish = Start + Lateral * Config.SplitWidth + F.Direction * FBSSevereConstants::SplitForward;
		Trajectory(F, EPhase::Split, Start, Start + F.Direction * FBSSevereConstants::SplitControlForward + Lateral * FBSSevereConstants::SplitControlLateral, Finish);
	}
	Handler.OnCrescentSplit(Center);
}

bool FBSSevereCrescents::Advance(FFragment& F, float Duration, int32 Step, TArray<uint64>& Hits, IBSHeroWorld& World,
	IBSSevereCrescentHandler& Handler)
{
	const float Progress = CrescentClamp01(F.Elapsed / FMath::Max(Duration, 0.0001f));
	const FVector Previous = F.Pos;
	const FVector Desired = Curve(F.Start, F.Control, F.End, Progress);
	const FVector Next = World.ClipPath(Previous, Desired);
	F.Pos = Next;
	TArray<uint64> Found;
	World.QuerySweep(Previous, Next, FBSSevereConstants::CrescentSweepRadius, Found);
	for (const uint64 Enemy : Found)
	{
		FVector Feet;
		if (!World.TargetFeet(Enemy, Feet))
		{
			continue;
		}
		const FVector Target = Feet + FVector(0, 0, FBSSevereConstants::TargetAimHeight);
		if (CrescentNearlySame(World.ClipPath(Previous, Target), Target) && CrescentRegister(Hits, Enemy))
		{
			Handler.OnCrescentHit(Enemy, Step, Previous);
		}
	}
	if ((Previous - Next).SizeSquared() > 0.001)
	{
		Found.Reset();
		World.QueryProjectiles(Previous, Next, FBSSevereConstants::CrescentSweepRadius, Found);
		const FVector Out = (Next - Previous).GetSafeNormal();
		for (const uint64 Orb : Found)
		{
			if (CrescentRegister(Hits, Orb) && World.ReflectProjectile(Orb, Out))
			{
				Handler.OnProjectileReflected(Orb);
			}
		}
	}
	return Progress >= 1.f || !CrescentNearlySame(Next, Desired);
}

void FBSSevereCrescents::CatchMissed(FFragment& F, const FVector& Previous, IBSHeroWorld& World, IBSSevereCrescentHandler& Handler)
{
	TArray<uint64> Found;
	World.QuerySweep(Previous, F.Pos, Config.ReturnRadius, Found);
	for (const uint64 Enemy : Found)
	{
		FVector Feet;
		if (!World.TargetFeet(Enemy, Feet)) { continue; }
		const FVector Target = Feet + FVector(0, 0, FBSSevereConstants::TargetAimHeight);
		if (!CrescentNearlySame(World.ClipPath(Previous, Target), Target)) { continue; }
		if (CrescentRegister(F.Hits, Enemy)) { Handler.OnCrescentHit(Enemy, F.Step, Previous); }
		if (F.CatchStep == 2 && CrescentRegister(SplitHits, Enemy)) { Handler.OnCrescentHit(Enemy, 2, Previous); }
	}
}

void FBSSevereCrescents::BeginReturn(FFragment& F)
{
	const FVector Start = F.Pos;
	const FVector Finish = OrbitPosition(F);
	Trajectory(F, EPhase::Returning, Start, CrescentLerp(Start, Finish, 0.5f) + FVector(0, 0, FBSSevereConstants::ReturnArcHeight), Finish);
}

void FBSSevereCrescents::Trajectory(FFragment& F, EPhase Phase, const FVector& Start, const FVector& Control, const FVector& Finish)
{
	F.Phase = Phase;
	F.CatchStep = -1;
	F.Elapsed = 0.f;
	F.Start = Start;
	F.Control = Control;
	F.End = Finish;
}

FVector FBSSevereCrescents::OrbitPosition(const FFragment& F, float Ahead) const
{
	return ModelToWorld(OrbitPointGodot(Config.Orbit, ClockTime + Ahead, F.Slot, Fragments.Num()), ModelFeet(), BodyYawDeg);
}

FVector FBSSevereCrescents::OrbitPointGodot(const FBSSevereOrbit& Orbit, float Time, int32 Slot, int32 Total)
{
	static const FBSSevereOrbitPattern DefaultPattern;
	const int32 N = Orbit.Patterns.Num();
	const float Gap = FMath::Min(Orbit.Gap, CrescentTau / static_cast<float>(FMath::Max(Total, 1)));
	const float Angle = Time * Orbit.Speed - static_cast<float>(Slot) * Gap;
	const float Period = FMath::Max(Orbit.PatternTime, 0.01f);
	const int32 Index = FMath::FloorToInt(Time / Period);
	const FBSSevereOrbitPattern& Current = N > 0 ? Orbit.Patterns[CrescentPosMod(Index, N)] : DefaultPattern;
	const FBSSevereOrbitPattern& Previous = N > 0 ? Orbit.Patterns[CrescentPosMod(Index - 1, N)] : DefaultPattern;
	const float Blend = CrescentSmoothStep(0.f, FMath::Max(Orbit.BlendTime, 0.001f), CrescentFPosMod(Time, Period));
	const FVector Point = CrescentLerp(CrescentPatternPoint(Previous, Angle), CrescentPatternPoint(Current, Angle), Blend);
	// Rotation lente commune à tous les motifs : le fondu ne croise jamais le corps
	return CrescentRotateUp(Point, Orbit.Spin * Time);
}

FVector FBSSevereCrescents::ModelToWorld(const FVector& GodotLocal, const FVector& Feet, float YawDeg)
{
	const FVector Local(-GodotLocal.Z, GodotLocal.X, GodotLocal.Y);
	return Feet + CrescentRotateYaw(Local, YawDeg);
}

FVector FBSSevereCrescents::Curve(const FVector& S, const FVector& C, const FVector& E, float T)
{
	return CrescentLerp(CrescentLerp(S, C, T), CrescentLerp(C, E, T), T);
}

FVector FBSSevereCrescents::ClampAboveFloor(const FVector& Origin, const FVector& Dir, float Reach, float FloorZ, float Clearance)
{
	FVector P = Origin + Dir * Reach;
	const float Lowest = FloorZ + Clearance;
	if (P.Z < Lowest && Dir.Z < -0.0001)
	{
		const float T = static_cast<float>((Origin.Z - Lowest) / -Dir.Z);
		P = Origin + Dir * FMath::Clamp(T, 0.f, Reach);
		P.Z = FMath::Max(static_cast<float>(P.Z), Lowest);
	}
	return P;
}
