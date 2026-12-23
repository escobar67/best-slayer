#include "Enemies/BSEnemySpecialBrains.h"

// Mêmes décisions que fissureur.gd, soigneur.gd et volant.gd. Compilé tel quel par Unreal et par les tests du cloud.

namespace BSSpecialBrains
{
	/** Sous 10 cm, la direction vers la cible n'a plus de sens (Godot : 0,1 m). */
	constexpr double MinAim = 10.0;

	FVector Flat(const FVector& V) { return FVector(V.X, V.Y, 0.0); }
	FVector Perp(const FVector& Dir) { return FVector(-Dir.Y, Dir.X, 0.0); }
}

// ---------------------------------------------------------------- Fissureur

void FBSFissureurBrain::Begin(IBSEnemyDice& Dice)
{
	StrafeSign = Dice.Chance(0.5f) ? 1.f : -1.f;
	Cooldown = Dice.Range(T.FirstAttackMin, T.FirstAttackMax);
	Windup = T.Burrow;
}

FBSEnemyIntent FBSFissureurBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	const FVector To = S.ToTarget;
	const double Dist = To.Size();
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
	{
		if (!S.bHasTarget || Dist < BSSpecialBrains::MinAim)
		{
			return I;
		}
		I.FaceDir = To;
		Cooldown -= Dt;
		if (Cooldown <= 0.f && Dist < T.TriggerRange && S.bDecisionTick)
		{
			Windup = PrepTime(T.Burrow, Dice);
			I.WindupDuration = Windup;
			I.Go(EBSEnemyPhase::Windup);
			return I;
		}
		const FVector Dir = To / Dist;
		if (Dist > T.MaxDistance)
		{
			I.Velocity = Dir * S.MoveSpeed;
		}
		else if (Dist < T.MinDistance)
		{
			I.Velocity = Dir * (-0.8 * S.MoveSpeed);
		}
		else
		{
			I.Velocity = BSSpecialBrains::Perp(Dir) * (0.4 * StrafeSign * S.MoveSpeed);
		}
		break;
	}
	case EBSEnemyPhase::Windup:
		if (S.bHasTarget && Dist > BSSpecialBrains::MinAim)
		{
			I.FaceDir = To;
			I.FaceRate = 0.6f;
		}
		I.SetTelegraph(S.PhaseTime / Windup);
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			Opened = 0;
			I.Go(EBSEnemyPhase::Active);
		}
		break;
	case EBSEnemyPhase::Active:
		if (Opened < T.ZoneCount && BSEnemyRules::Reached(S.PhaseTime, static_cast<float>(Opened) * T.ZoneInterval))
		{
			++Opened;
			I.Action = EBSEnemyAction::OpenFissure;
			I.ActionDir = S.Forward;
		}
		if (BSEnemyRules::Reached(S.PhaseTime, T.UndergroundTime()))
		{
			I.Go(EBSEnemyPhase::Recover);
			return I;
		}
		if (S.bHasTarget && Dist >= T.TunnelStopDistance)
		{
			I.FaceDir = To;
			I.FaceRate = 2.f;
			I.Velocity = To / Dist * T.TunnelSpeed;
		}
		break;
	case EBSEnemyPhase::Recover:
		if (BSEnemyRules::Reached(S.PhaseTime, S.Recover))
		{
			Cooldown = T.AttackCooldown * Dice.Range(0.85f, 1.15f);
			if (Dice.Chance(0.3f))
			{
				StrafeSign = -StrafeSign;
			}
			I.Go(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return I;
}

FBSFissure FBSFissure::Make(const FBSFissureurTuning& T, const FVector& At, const FVector& InDir)
{
	FBSFissure F;
	F.Dir = BSSpecialBrains::Flat(InDir).GetSafeNormal();
	F.LengthCm = T.ZoneLength;
	F.HalfWidthCm = T.ZoneWidth * 0.5f;
	F.Telegraph = T.ZoneTelegraph;
	F.Rush = T.FissureRush;
	F.BurnTime = T.BurnTime;
	F.BurnTick = T.BurnTick;
	F.Origin = At + F.Dir * (T.ZoneLead - T.ZoneLength * 0.5f);
	return F;
}

float FBSFissure::Reach(float Seconds, float RushS, float InLengthCm)
{
	return InLengthCm * FMath::Clamp(Seconds / FMath::Max(RushS, 0.001f), 0.f, 1.f);
}

bool FBSFissure::Contains(const FVector& P, float ReachCm) const
{
	const FVector Rel = BSSpecialBrains::Flat(P - Origin);
	const double Along = FVector::DotProduct(Rel, Dir);
	return ReachCm > 0.f && Along >= 0.0 && Along <= ReachCm && FMath::Abs(FVector::DotProduct(Rel, BSSpecialBrains::Perp(Dir))) <= HalfWidthCm;
}

FBSFissure::FEvents FBSFissure::Step(float Dt)
{
	FEvents E;
	Age += Dt;
	const float Since = Age - Telegraph;
	if (Since < 0.f)
	{
		return E;
	}
	E.bOpened = !bOpen;
	bOpen = true;
	if (Since <= Rush + Dt)
	{
		E.StrikeReach = Reach(Since, Rush, LengthCm);
		if (Since <= Rush)
		{
			return E;
		}
	}
	if (Since >= Rush + BurnTime)
	{
		E.bDone = true;
		return E;
	}
	BurnNext -= Dt;
	if (BurnNext <= 0.f)
	{
		BurnNext = BurnTick;
		E.bBurn = true;
	}
	return E;
}

// ---------------------------------------------------------------- Soigneur

float BSHealRules::Amount(const FBSPatient& P, const FBSSoigneurTuning& T)
{
	const float Raw = P.MaxHealth * T.HealFraction * (P.bElite ? T.EliteTargetMult : 1.f);
	return FMath::Max(FMath::Min(Raw, FMath::Min(T.CapFraction * P.MaxHealth - P.Healed, P.MaxHealth - P.Health)), 0.f);
}

bool BSHealRules::IsValid(const FVector& From, const FBSPatient& P, const FBSSoigneurTuning& T)
{
	return !P.bExcluded && P.MaxHealth > 0.f && (P.MaxHealth - P.Health) / P.MaxHealth >= T.MinMissing - 1.e-6f
		&& Amount(P, T) > 0.f && BSSpecialBrains::Flat(P.Pos - From).Size() <= T.HealRadius + 1.e-4;
}

TArray<FBSPatient> BSHealRules::Select(const FVector& From, const TArray<FBSPatient>& All, const FBSSoigneurTuning& T)
{
	TArray<FBSPatient> Out;
	for (const FBSPatient& P : All)
	{
		if (IsValid(From, P, T))
		{
			Out.Add(P);
		}
	}
	Out.Sort([&From](const FBSPatient& A, const FBSPatient& B)
	{
		const float Ma = (A.MaxHealth - A.Health) / A.MaxHealth;
		const float Mb = (B.MaxHealth - B.Health) / B.MaxHealth;
		if (Ma != Mb)
		{
			return Ma > Mb;
		}
		const double Da = BSSpecialBrains::Flat(A.Pos - From).SizeSquared();
		const double Db = BSSpecialBrains::Flat(B.Pos - From).SizeSquared();
		if (Da != Db)
		{
			return Da < Db;
		}
		return A.Pos.X != B.Pos.X ? A.Pos.X < B.Pos.X : A.Pos.Y < B.Pos.Y;
	});
	while (Out.Num() > FMath::Max(T.MaxTargets, 0))
	{
		Out.RemoveAt(Out.Num() - 1);
	}
	return Out;
}

FVector BSHealRules::Leash(const FVector& At, const FVector& V, const FVector& Center, float Radius)
{
	const FVector Out = BSSpecialBrains::Flat(At - Center);
	const double Far = Out.Size();
	if (Far < Radius || Far < 1.0)
	{
		return V;
	}
	const FVector N = Out / Far;
	const double Radial = FVector::DotProduct(V, N);
	if (Radial <= 0.0)
	{
		return V;
	}
	FVector Along = V - N * Radial;
	if (Along.Size() < 5.0)
	{
		Along = BSSpecialBrains::Perp(N); // fuite droit vers le bord : il glisse le long
	}
	return Along.GetSafeNormal() * V.Size();
}

FVector BSHealRules::MoveVelocity(const FVector& At, const FVector& Hero, const FVector& Allies, bool bHasAllies, const FVector& Center,
	float Speed, const FBSSoigneurTuning& T)
{
	const FVector Here = BSSpecialBrains::Flat(At);
	const FVector Foe = BSSpecialBrains::Flat(Hero);
	const FVector Away = Here - Foe;
	const double Dist = Away.Size();
	const FVector AwayDir = Dist > 1.0 ? Away / Dist : FVector(0, 1, 0); // repli : Vector3.BACK de Godot
	if (Dist < T.FleeDistance)
	{
		return Leash(Here, AwayDir * (Speed * T.FleeSpeedMult), Center, T.LeashRadius);
	}
	FVector Goal = Foe + AwayDir * T.KeepDistance;
	if (bHasAllies)
	{
		const FVector Pack = BSSpecialBrains::Flat(Allies);
		const FVector Back = Pack - Foe;
		Goal = Pack + (Back.Size() > 1.0 ? Back.GetSafeNormal() : AwayDir) * T.RetreatOffset;
	}
	const FVector ToGoal = Goal - Here;
	if (ToGoal.Size() <= T.ArriveDistance)
	{
		return FVector::ZeroVector;
	}
	return Leash(Here, ToGoal.GetSafeNormal() * Speed, Center, T.LeashRadius);
}

void FBSSoigneurBrain::Begin(IBSEnemyDice& Dice)
{
	Cooldown = Dice.Range(T.FirstHealMin, T.FirstHealMax);
	Windup = T.Windup;
}

FBSEnemyIntent FBSSoigneurBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
		if (S.bDecisionTick)
		{
			bHasAllies = S.bHasAllies;
			Allies = S.AlliesCenter;
		}
		Cooldown -= Dt;
		if (Cooldown <= 0.f && S.bDecisionTick && S.NumPatients > 0)
		{
			Windup = PrepTime(T.Windup, Dice);
			I.WindupDuration = Windup;
			I.Go(EBSEnemyPhase::Windup);
			return I;
		}
		if (S.bHasTarget)
		{
			I.Velocity = BSHealRules::MoveVelocity(S.Position, S.HeroPos, Allies, bHasAllies, S.ArenaCenter, S.MoveSpeed, T);
			if (I.Velocity.Size() > 10.0)
			{
				I.FaceDir = I.Velocity;
			}
		}
		break;
	case EBSEnemyPhase::Windup:
		if (S.NumPatients > 0)
		{
			I.FaceDir = BSSpecialBrains::Flat(S.PatientsCenter - S.Position);
		}
		I.SetTelegraph(S.PhaseTime / Windup);
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			I.Go(EBSEnemyPhase::Active);
			I.Action = EBSEnemyAction::Heal;
		}
		break;
	case EBSEnemyPhase::Active:
		if (BSEnemyRules::Reached(S.PhaseTime, T.Active))
		{
			I.Go(EBSEnemyPhase::Recover);
		}
		break;
	case EBSEnemyPhase::Recover:
		if (BSEnemyRules::Reached(S.PhaseTime, S.Recover))
		{
			Cooldown = T.HealInterval * Dice.Range(0.9f, 1.1f);
			I.Go(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return I;
}

// ---------------------------------------------------------------- Volant

EBSVolantStage BSVolantRules::StageOf(EBSEnemyPhase Phase, float PhaseTime, float GroundTime)
{
	switch (Phase)
	{
	case EBSEnemyPhase::Windup: return EBSVolantStage::Prep;
	case EBSEnemyPhase::Active: return EBSVolantStage::Dive;
	case EBSEnemyPhase::Recover: return PhaseTime < GroundTime ? EBSVolantStage::Ground : EBSVolantStage::Climb;
	case EBSEnemyPhase::Stunned:
	case EBSEnemyPhase::Dead: return EBSVolantStage::Ground;
	default: return EBSVolantStage::Orbit;
	}
}

void FBSFissureurBody::Step(EBSEnemyPhase Phase, float PhaseTime, float WindupS, float RiseS)
{
	switch (Phase)
	{
	case EBSEnemyPhase::Windup: Depth = FMath::Clamp(PhaseTime / FMath::Max(WindupS, 0.01f), 0.f, 1.f); break;
	case EBSEnemyPhase::Active: Depth = 1.f; break;
	default: Depth = RiseFrom * FMath::Clamp(1.f - PhaseTime / FMath::Max(RiseS, 0.01f), 0.f, 1.f); break;
	}
}

FString FBSVolantBody::Play(const TCHAR* Name)
{
	Clip = Name;
	return Clip;
}

FString FBSVolantBody::Step(EBSVolantStage Stage, bool bLow, bool bStruck, bool bFinished)
{
	if (Stage != EBSVolantStage::Ground && Stage != EBSVolantStage::Climb)
	{
		if (!bHold)
		{
			return FString();
		}
		bHold = false;
		Clip = FString();
		return FString(TEXT("idle")); // l'animateur reprend son vol
	}
	if (Stage == EBSVolantStage::Climb)
	{
		return bHold && Clip != TEXT("climb") ? Play(TEXT("climb")) : FString();
	}
	if (!bHold)
	{
		// Interrompu en l'air, il retombe d'abord : rien ne s'écrase avant le sol
		if (!bLow)
		{
			return FString();
		}
		bHold = true;
		return Play(TEXT("land"));
	}
	if (bStruck)
	{
		return Play(TEXT("grounded_hit"));
	}
	return bFinished && Clip != TEXT("grounded") ? Play(TEXT("grounded")) : FString();
}

float BSVolantRules::TargetAltitude(EBSVolantStage Stage, const FBSVolantTuning& T)
{
	switch (Stage)
	{
	case EBSVolantStage::Orbit:
	case EBSVolantStage::Climb: return T.FlyHeight;
	case EBSVolantStage::Prep: return T.FlyHeight + T.WindupRise;
	default: return 0.f;
	}
}

float BSVolantRules::VerticalSpeed(float Z, float TargetZ, const FBSVolantTuning& T)
{
	return FMath::Clamp((TargetZ - Z) * T.ClimbGain, -FMath::Abs(T.MaxFallSpeed), FMath::Abs(T.MaxClimbSpeed));
}

FVector BSVolantRules::OrbitPoint(const FVector& At, const FVector& Hero, float Sign, const FVector& Center, const FBSVolantTuning& T)
{
	const FVector Rel = BSSpecialBrains::Flat(At - Hero);
	const double Angle = (Rel.Size() > 1.0 ? FMath::Atan2(Rel.Y, Rel.X) : 0.0)
		+ (Sign < 0.f ? -1.0 : 1.0) * FMath::DegreesToRadians(static_cast<double>(T.OrbitLeadDeg));
	const FVector P = BSSpecialBrains::Flat(Hero) + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * T.OrbitRadius;
	const FVector Middle = BSSpecialBrains::Flat(Center);
	const FVector Out = P - Middle;
	return Out.Size() > T.LeashRadius ? Middle + Out.GetSafeNormal() * T.LeashRadius : P;
}

FVector BSVolantRules::OrbitVelocity(const FVector& At, const FVector& Hero, float Sign, float Speed, const FVector& Center, const FBSVolantTuning& T)
{
	const FVector To = OrbitPoint(At, Hero, Sign, Center, T) - BSSpecialBrains::Flat(At);
	return To.Size() <= T.OrbitArrive ? FVector(FVector::ZeroVector) : To.GetSafeNormal() * Speed;
}

FVector BSVolantRules::DiveEnd(const FVector& From, const FVector& Aim, float MaxDistance)
{
	const FVector Run = BSSpecialBrains::Flat(Aim - From);
	const double Far = Run.Size();
	if (Far <= MaxDistance || Far < 0.1)
	{
		return Aim;
	}
	const double K = MaxDistance / Far;
	return FVector(From.X + Run.X * K, From.Y + Run.Y * K, Aim.Z);
}

float BSVolantRules::DiveDuration(const FVector& From, const FVector& To, float Speed, float MinTime)
{
	return FMath::Max(static_cast<float>((To - From).Size()) / FMath::Max(Speed, 1.f), MinTime);
}

bool BSVolantRules::CanDive(float Cooldown, float Distance, float MinDistance, float MaxDistance)
{
	return Cooldown <= 0.f && Distance >= MinDistance && Distance <= MaxDistance;
}

void FBSVolantBrain::Begin(IBSEnemyDice& Dice)
{
	OrbitSign = Dice.Chance(0.5f) ? 1.f : -1.f;
	Cooldown = Dice.Range(T.FirstAttackMin, T.FirstAttackMax);
	Windup = T.Windup;
}

float FBSVolantBrain::VerticalSpeed(EBSEnemyPhase Phase, float PhaseTime, float Z, float GroundZ) const
{
	const EBSVolantStage Now = Stage(Phase, PhaseTime);
	return Now == EBSVolantStage::Dive ? static_cast<float>(DiveVelocity.Z)
		: BSVolantRules::VerticalSpeed(Z, GroundZ + BSVolantRules::TargetAltitude(Now, T), T);
}

FBSEnemyIntent FBSVolantBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
		if (!S.bHasTarget)
		{
			return I;
		}
		Cooldown -= Dt;
		if (S.bDecisionTick && BSVolantRules::CanDive(Cooldown, static_cast<float>(S.ToTarget.Size()), T.DiveMinDistance, T.DiveTriggerRange))
		{
			Windup = PrepTime(T.Windup, Dice);
			AimPoint = S.HeroPos;
			I.WindupDuration = Windup;
			I.Go(EBSEnemyPhase::Windup);
			return I;
		}
		I.Velocity = BSVolantRules::OrbitVelocity(S.Position, S.HeroPos, OrbitSign, S.MoveSpeed, S.ArenaCenter, T);
		I.FaceDir = S.ToTarget; // il tourne en fixant sa proie
		break;
	case EBSEnemyPhase::Windup:
		if (S.bHasTarget && S.PhaseTime < Windup - T.AimLock)
		{
			AimPoint = S.HeroPos;
		}
		I.FaceDir = BSSpecialBrains::Flat(AimPoint - S.Position);
		I.SetTelegraph(S.PhaseTime / Windup);
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			DiveFrom = S.Position;
			DiveTo = BSVolantRules::DiveEnd(DiveFrom, AimPoint, T.DiveMaxDistance);
			DiveTime = BSVolantRules::DiveDuration(DiveFrom, DiveTo, T.DiveSpeed, T.DiveMinTime);
			DiveVelocity = (DiveTo - DiveFrom) / DiveTime;
			I.Go(EBSEnemyPhase::Active);
		}
		break;
	case EBSEnemyPhase::Active:
		I.Action = EBSEnemyAction::DiveSweep;
		if (BSEnemyRules::Reached(S.PhaseTime, DiveTime) || (S.PhaseTime > DiveTime * 0.5f && S.bTouched))
		{
			I.Go(EBSEnemyPhase::Recover);
			return I;
		}
		I.Velocity = BSSpecialBrains::Flat(DiveVelocity);
		break;
	case EBSEnemyPhase::Recover:
		if (BSEnemyRules::Reached(S.PhaseTime, T.GroundTime + T.ClimbTime))
		{
			Cooldown = T.AttackCooldown * Dice.Range(0.85f, 1.15f);
			I.Go(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return I;
}
