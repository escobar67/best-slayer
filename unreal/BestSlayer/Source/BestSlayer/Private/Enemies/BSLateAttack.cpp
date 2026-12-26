#include "Enemies/BSLateAttack.h"

namespace BSLateDetail
{
	/** Bande de hauteur d'un coup au sol autour des pieds de l'ennemi : une marche oui, un étage non. */
	constexpr double BelowCm = 130.0;
	constexpr double AboveCm = 180.0;

	FVector Level(const FVector& V) { return FVector(V.X, V.Y, 0.0); }
}

FBSAttackZone FBSAttackZone::Strip(const FVector& InOrigin, const FVector& InDir, float InNearCm, float InFarCm, float InHalfWidthCm)
{
	FBSAttackZone Z;
	Z.Origin = InOrigin;
	Z.Dir = BSLateDetail::Level(InDir).GetSafeNormal();
	Z.NearCm = InNearCm;
	Z.FarCm = InFarCm;
	Z.HalfWidthCm = InHalfWidthCm;
	return Z;
}

FBSAttackZone FBSAttackZone::Lane(const FVector& InOrigin, const FVector& InDir, float InNearCm, float InFarCm, float InRadiusCm)
{
	FBSAttackZone Z = Strip(InOrigin, InDir, FMath::Min(InNearCm, InFarCm - 2.f * InRadiusCm), InFarCm, InRadiusCm);
	Z.Shape = EShape::Lane;
	return Z;
}

FBSAttackZone FBSAttackZone::Arc(const FVector& InOrigin, const FVector& InDir, float InNearCm, float InFarCm, float InHalfAngleDeg)
{
	FBSAttackZone Z = Strip(InOrigin, InDir, InNearCm, InFarCm, 0.f);
	Z.Shape = EShape::Arc;
	Z.HalfAngleDeg = InHalfAngleDeg;
	return Z;
}

bool FBSAttackZone::Contains(const FVector& Feet) const
{
	const FVector To = Feet - Origin;
	if (To.Z < -BSLateDetail::BelowCm || To.Z > BSLateDetail::AboveCm)
	{
		return false;
	}
	if (Shape == EShape::Lane) { return GapCm(Feet) <= 0.f; }
	const double Along = To.X * Dir.X + To.Y * Dir.Y;
	const double Across = To.Y * Dir.X - To.X * Dir.Y;
	if (Shape == EShape::Strip)
	{
		return Along >= NearCm && Along <= FarCm && FMath::Abs(Across) <= HalfWidthCm;
	}
	const double Far = BSLateDetail::Level(To).Size();
	return Far >= NearCm && Far <= FarCm && Along >= Far * FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
}

float FBSAttackZone::ReachCm() const
{
	return Shape != EShape::Arc ? (FarCm - NearCm) * 0.5f + HalfWidthCm : FarCm + (NearCm + FarCm) * 0.5f;
}

float FBSAttackZone::GapCm(const FVector& Point) const
{
	const FVector To = BSLateDetail::Level(Point - Origin);
	const double Along = To.X * Dir.X + To.Y * Dir.Y;
	const double Across = FMath::Abs(To.Y * Dir.X - To.X * Dir.Y);
	if (Shape == EShape::Strip)
	{
		const double Over = FMath::Max(FMath::Max(static_cast<double>(NearCm) - Along, Along - static_cast<double>(FarCm)), 0.0);
		const double Side = FMath::Max(Across - static_cast<double>(HalfWidthCm), 0.0);
		return static_cast<float>(FMath::Sqrt(Over * Over + Side * Side));
	}
	if (Shape == EShape::Lane)
	{
		const double Off = Along - FMath::Clamp(Along, static_cast<double>(NearCm + HalfWidthCm), static_cast<double>(FarCm - HalfWidthCm));
		return static_cast<float>(FMath::Max(FMath::Sqrt(Off * Off + Across * Across) - static_cast<double>(HalfWidthCm), 0.0));
	}
	const double Half = FMath::DegreesToRadians(static_cast<double>(HalfAngleDeg));
	const double Far = To.Size();
	if (Along >= Far * FMath::Cos(Half))
	{
		return static_cast<float>(FMath::Max(FMath::Max(static_cast<double>(NearCm) - Far, Far - static_cast<double>(FarCm)), 0.0));
	}
	// Hors de l'ouverture : le plus près est sur le bord droit du croissant
	const double On = FMath::Clamp(Along * FMath::Cos(Half) + Across * FMath::Sin(Half), static_cast<double>(NearCm), static_cast<double>(FarCm));
	const double Dx = Along - On * FMath::Cos(Half), Dy = Across - On * FMath::Sin(Half);
	return static_cast<float>(FMath::Sqrt(Dx * Dx + Dy * Dy));
}

FBSAttackZone BSDangerRules::OfFissure(const FBSFissure& Fissure)
{
	return FBSAttackZone::Strip(Fissure.Origin, Fissure.Dir, 0.f, Fissure.LengthCm, Fissure.HalfWidthCm);
}

FBSAttackZone BSDangerRules::OfDive(const FVector& From, const FVector& Aim, const FBSVolantTuning& T)
{
	const FVector Run = BSLateDetail::Level(BSVolantRules::DiveEnd(From, Aim, T.DiveMaxDistance) - From);
	const float Reach = T.HitRadius + HeroRadiusCm, Length = static_cast<float>(Run.Size());
	// Au départ il est encore haut : sa sphère passe en partie au-dessus des têtes, la bande commence moins loin derrière lui
	const float Drop = T.FlyHeight + T.WindupRise, Clear = HeroTallCm - HeroRadiusCm;
	float Back = 0.f;
	constexpr int32 Steps = 24;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const float S = static_cast<float>(I) / Steps;
		const float Above = FMath::Max(Drop * (1.f - S) + T.CenterOffset - Clear, 0.f);
		Back = Above < Reach ? FMath::Max(Back, FMath::Sqrt(Reach * Reach - Above * Above) - Length * S) : Back;
	}
	return FBSAttackZone::Lane(FVector(From.X, From.Y, Aim.Z), Run.IsNearlyZero() ? FVector(1, 0, 0) : Run, -Back, Length + Reach, Reach);
}

FBSAttackZone BSDangerRules::OfLunge(const FVector& Feet, const FVector& Dir, const FBSFaucheurTuning& T)
{
	const float Reach = LungeSweepCm(T) + HeroRadiusCm;
	return FBSAttackZone::Lane(Feet, Dir, -Reach, T.LungeSpeed * T.LungeTime + Reach, Reach);
}

FBSAttackZone BSDangerRules::OfBlast(const FVector& Feet, float RadiusCm)
{
	return FBSAttackZone::Arc(Feet, FVector(1, 0, 0), 0.f, RadiusCm, 180.f);
}

float FBSAttackZone::GapTo(const TArray<FBSAttackZone>& Zones, const FVector& Point)
{
	float Gap = NoGap;
	for (const FBSAttackZone& Zone : Zones) { Gap = FMath::Min(Gap, Zone.GapCm(Point)); }
	return Gap;
}

TArray<FBSAttackZone> BSLateRules::Zones(const FBSLateTuning& T, const FVector& Origin, const FVector& Dir, float ReachCm)
{
	TArray<FBSAttackZone> Out;
	const FVector Flat = BSLateDetail::Level(Dir).GetSafeNormal();
	const FVector Side(-Flat.Y, Flat.X, 0.0);
	switch (T.Kind)
	{
	case EBSLateKind::LongReap:
	case EBSLateKind::Gust:
		Out.Add(FBSAttackZone::Arc(Origin, Flat, T.Near, T.Far, T.HalfAngle));
		break;
	case EBSLateKind::Recall:
		Out.Add(FBSAttackZone::Strip(Origin, Flat, T.Near, T.Far, T.HalfWidth));
		break;
	case EBSLateKind::FourFuses:
		for (const FVector& Arm : {Flat, Side, Flat * -1.0, Side * -1.0})
		{
			Out.Add(FBSAttackZone::Strip(Origin, Arm, T.Near, T.Far, T.HalfWidth));
		}
		break;
	case EBSLateKind::Vise:
		for (const double S : {-1.0, 1.0})
		{
			Out.Add(FBSAttackZone::Strip(Origin + Side * (S * static_cast<double>(T.Gap)), Flat, 0.f, T.Far, T.HalfWidth));
		}
		break;
	case EBSLateKind::PearlWire:
		Out.Add(FBSAttackZone::Strip(Origin, Flat, 0.f, ReachCm, T.HalfWidth));
		break;
	default:
		break;
	}
	return Out;
}

TArray<FBSAttackZone> BSLateRules::BodyZones(const FBSLateTuning& T, const FVector& Origin, const FVector& Dir, float ReachCm)
{
	return T.Kind == EBSLateKind::Vise ? TArray<FBSAttackZone>() : Zones(T, Origin, Dir, ReachCm);
}

TArray<FBSFissure> BSLateRules::ViseJaws(const FBSLateTuning& T, const FBSFissureurTuning& Ground, const FVector& Self, const FVector& Hero,
	const TArray<FBSLateAlly>& Allies)
{
	FVector From, Along;
	ViseAxis(T, Self, Hero, Allies, From, Along);
	TArray<FBSFissure> Jaws;
	for (const FBSAttackZone& Side : Zones(T, From, Along))
	{
		FBSFissure Jaw = FBSFissure::Make(Ground, Side.Origin, Side.Dir);
		Jaw.Origin = Side.Origin;
		Jaw.LengthCm = Side.FarCm;
		Jaw.HalfWidthCm = Side.HalfWidthCm;
		Jaw.Telegraph = T.HoldS;
		Jaws.Add(Jaw);
	}
	return Jaws;
}

void BSLateRules::ViseAxis(const FBSLateTuning& T, const FVector& Self, const FVector& Hero, const TArray<FBSLateAlly>& Allies, FVector& OutOrigin, FVector& OutDir)
{
	FVector From = Self;
	double Best = static_cast<double>(T.SnapLength);
	for (const FBSLateAlly& Ally : Allies)
	{
		const double Far = BSLateDetail::Level(Ally.Feet - Hero).Size();
		if (Ally.bShooter && Far < Best && Far > 150.0)
		{
			Best = Far;
			From = Ally.Feet;
		}
	}
	OutDir = BSLateDetail::Level(Hero - From).GetSafeNormal();
	if (OutDir.IsNearlyZero())
	{
		OutDir = FVector(1, 0, 0);
	}
	// Le héros est au milieu du couloir, un peu plus près du bout ouvert vers l'allié
	OutOrigin = FVector(Hero.X, Hero.Y, Self.Z) - OutDir * static_cast<double>(T.Far * 0.55f);
}

float BSLateRules::GustPushMS(const FBSLateTuning& T, float FuseLeftS, float DecayMS2)
{
	if (FuseLeftS < 0.f || FuseLeftS < T.AllyFuseMin)
	{
		return 0.f;
	}
	return FMath::Clamp((FuseLeftS - T.AllySettleS) * DecayMS2, 0.f, T.AllyPushMS);
}

double BSLateRules::GapToSegment(const FVector& P, const FVector& A, const FVector& B)
{
	const FVector Ab = BSLateDetail::Level(B - A);
	const double Len2 = Ab.SizeSquared();
	const double K = Len2 > 1.0 ? FMath::Clamp(FVector::DotProduct(BSLateDetail::Level(P - A), Ab) / Len2, 0.0, 1.0) : 0.0;
	return BSLateDetail::Level(P - A - Ab * K).Size();
}

int32 BSLateRules::WireAlly(const FBSLateTuning& T, const FVector& Self, const FVector& Hero, const TArray<FBSLateAlly>& Allies)
{
	int32 Found = -1;
	double Best = 0.0;
	for (const FBSLateAlly& Ally : Allies)
	{
		const double Len = BSLateDetail::Level(Ally.Feet - Self).Size();
		if (Ally.bFlying || Len < T.Near || Len > T.Far)
		{
			continue;
		}
		const double Gap = GapToSegment(Hero, Self, Ally.Feet);
		if (Found == -1 || Gap < Best)
		{
			Found = Ally.Index;
			Best = Gap;
		}
	}
	return Found;
}

void FBSLateAttack::Arm(int32 Wave, IBSEnemyDice& Dice)
{
	bArmed = false;
	if (T.Kind == EBSLateKind::None || T.Wave <= 0 || Wave < T.Wave)
	{
		return;
	}
	bArmed = Dice.Chance(T.Chance);
	CooldownLeft = Dice.Range(T.FirstDelayMin, T.FirstDelayMax);
}

bool FBSLateAttack::WantsNow(const FBSEnemySense& S) const
{
	if (!bArmed || bRunning || S.Phase != EBSEnemyPhase::Move || !S.bHasTarget || !S.bDecisionTick || CooldownLeft > 0.f)
	{
		return false;
	}
	const double Dist = S.ToTarget.Size();
	return Dist >= T.RangeMin && Dist <= T.RangeMax;
}

bool FBSLateAttack::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, bool bAllowed, FBSEnemyIntent& Out)
{
	bJustLocked = false;
	if (!bArmed)
	{
		return false;
	}
	if (S.Phase == EBSEnemyPhase::Move)
	{
		bRunning = false; // étourdi en pleine attaque : elle est perdue
		CooldownLeft = FMath::Max(CooldownLeft - Dt, 0.f);
		if (!bAllowed || !WantsNow(S))
		{
			return false;
		}
		bRunning = true;
		bLocked = false;
		bCut = false;
		const float U = Dice.Range(-0.05f, 0.05f);
		Windup = BSEnemyRules::PrepDuration(T.Windup, 1.f, U, FMath::Max(0.4f, T.Windup * 0.9f));
		CooldownLeft = T.Cooldown * Dice.Range(1.f - T.CooldownJitter, 1.f + T.CooldownJitter);
		Out.FaceDir = S.ToTarget;
		Out.WindupDuration = Windup;
		Out.Go(EBSEnemyPhase::Windup);
		return true;
	}
	if (!bRunning)
	{
		return false;
	}
	switch (S.Phase)
	{
	case EBSEnemyPhase::Windup:
		if (!bLocked && S.PhaseTime >= Windup * T.LockShare)
		{
			bLocked = true;
			bJustLocked = true;
		}
		if (!bLocked)
		{
			Out.FaceDir = S.ToTarget;
		}
		Out.SetTelegraph(S.PhaseTime / Windup);
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			Out.Go(EBSEnemyPhase::Active);
			Out.Action = EBSEnemyAction::Late;
			Out.ActionDir = S.Forward;
			Out.bDie = T.Kind == EBSLateKind::FourFuses;
		}
		return true;
	case EBSEnemyPhase::Active:
		if (T.Kind == EBSLateKind::PearlWire)
		{
			Out.Action = EBSEnemyAction::Late; // le fil brûle à chaque pas
			Out.FaceDir = S.ToTarget;
		}
		if (bCut || BSEnemyRules::Reached(S.PhaseTime, T.Active))
		{
			Out.Go(EBSEnemyPhase::Recover);
		}
		return true;
	case EBSEnemyPhase::Recover:
		if (BSEnemyRules::Reached(S.PhaseTime, T.Recover))
		{
			bRunning = false;
			Out.Go(EBSEnemyPhase::Move);
		}
		return true;
	default:
		return false;
	}
}
