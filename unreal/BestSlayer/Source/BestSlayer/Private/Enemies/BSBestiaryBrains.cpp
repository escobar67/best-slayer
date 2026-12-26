#include "Enemies/BSBestiaryBrains.h"

// Logique pure de l'Arpenteur, du Bourdon et du Glaneur. Compilée telle quelle par Unreal (PC) et par g++ dans le cloud.

namespace BSBestiaryDetail
{
	/** Sous 10 cm, la direction vers la cible n'a plus de sens. */
	constexpr double MinAimCm = 10.0;

	FVector Level(const FVector& V) { return FVector(V.X, V.Y, 0.0); }

	void Approach(const FBSEnemySense& S, float StopCm, FBSEnemyIntent& I)
	{
		const double Dist = Level(S.ToTarget).Size();
		if (Dist > StopCm)
		{
			I.Velocity = Level(S.ToTarget) / Dist * S.MoveSpeed;
		}
		I.FaceDir = S.ToTarget;
	}
}

FVector BSBestiaryRules::KeepRange(const FBSEnemySense& S, float MinCm, float MaxCm, float Side, float LeashCm)
{
	const FVector To = BSBestiaryDetail::Level(S.ToTarget);
	const double Dist = To.Size();
	if (Dist < BSBestiaryDetail::MinAimCm)
	{
		return FVector::ZeroVector;
	}
	const FVector Dir = To / Dist;
	const FVector Across = FVector(-Dir.Y, Dir.X, 0.0) * (Side < 0.f ? -1.0 : 1.0);
	FVector Wish;
	float Pace = 1.f;
	if (Dist > MaxCm)
	{
		Wish = Dir;
	}
	else if (Dist < MinCm)
	{
		Wish = Dir * -1.0 + Across * 0.35;
	}
	else
	{
		Wish = Across;
		Pace = 0.55f;
	}
	const FVector Out = BSBestiaryDetail::Level(S.Position - S.ArenaCenter);
	if (Out.Size() > LeashCm && Wish.X * Out.X + Wish.Y * Out.Y > 0.0)
	{
		// Acculé au bord : il longe le mur et rentre, au lieu d'y rester collé
		const FVector In = Out.GetSafeNormal() * -1.0;
		Wish = Across + In * 0.8;
		Pace = 1.f;
	}
	return Wish.GetSafeNormal() * static_cast<double>(S.MoveSpeed * Pace);
}

float BSBestiaryRules::FoeDamage(float MaxHealth, float Share, bool bElite, float EliteShare)
{
	return FMath::Max(MaxHealth, 0.f) * FMath::Clamp(Share, 0.f, 1.f) * (bElite ? EliteShare : 1.f);
}

// ---------------------------------------------------------------- Déroulé commun

FBSEnemyIntent FBSBestiaryBrain::Step(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice)
{
	FBSEnemyIntent I;
	switch (S.Phase)
	{
	case EBSEnemyPhase::Move:
		if (Attack != EBSBestiaryAttack::None)
		{
			const EBSBestiaryAttack Was = Attack;
			Attack = EBSBestiaryAttack::None;
			Closed(Was, bLanded, Dice);
		}
		if (!S.bHasTarget)
		{
			return I;
		}
		Walk(S, Dt, Dice, I);
		Attack = Choose(S, Dice);
		if (Attack != EBSBestiaryAttack::None)
		{
			bLanded = false;
			Planted.Reset();
			Shown = MoveOf(Attack);
			Windup = PrepTime(Shown.Windup, Dice);
			Opened(S);
			I.Velocity = FVector::ZeroVector;
			I.WindupDuration = Windup;
			I.Go(EBSEnemyPhase::Windup);
		}
		break;
	case EBSEnemyPhase::Windup:
	{
		if (IsUrgent())
		{
			I.Go(EBSEnemyPhase::Recover);
			break;
		}
		const float Share = S.PhaseTime / FMath::Max(Windup, 0.01f);
		I.SetTelegraph(Share);
		if (Planted.Num() > 0)
		{
			I.FaceDir = BSBestiaryDetail::Level(Planted[0].Middle() - S.Position);
		}
		else if (S.bHasTarget && Share < Shown.LockShare)
		{
			I.FaceDir = S.ToTarget;
		}
		if (BSEnemyRules::Reached(S.PhaseTime, Windup))
		{
			bLanded = true;
			Landed();
			I.Action = EBSEnemyAction::StrikeZones;
			I.Go(EBSEnemyPhase::Active);
		}
		break;
	}
	case EBSEnemyPhase::Active:
		if (BSEnemyRules::Reached(S.PhaseTime, Shown.Active))
		{
			I.Go(EBSEnemyPhase::Recover);
		}
		break;
	case EBSEnemyPhase::Recover:
		if (IsUrgent() || BSEnemyRules::Reached(S.PhaseTime, Shown.Recover))
		{
			I.Go(EBSEnemyPhase::Move);
		}
		break;
	default:
		break;
	}
	return I;
}

TArray<FBSAttackZone> FBSBestiaryBrain::Zones(const FVector& Feet, const FVector& Forward) const
{
	if (Planted.Num() > 0 || Attack == EBSBestiaryAttack::None)
	{
		return Attack == EBSBestiaryAttack::None ? TArray<FBSAttackZone>() : Planted;
	}
	TArray<FBSAttackZone> Out;
	Out.Add(Shown.Zone(Feet, Forward));
	return Out;
}

void FBSBestiaryBrain::Mirror(EBSBestiaryAttack Kind, const FBSBestiaryMove& Move, const TArray<FBSAttackZone>& Fixed)
{
	Attack = Kind;
	Shown = Move;
	Planted = Fixed;
}

// ---------------------------------------------------------------- Arpenteur

bool FBSDashWatch::Step(bool bDashing, const FVector& Feet)
{
	if (bDashing && !bWas)
	{
		// Le corps a déjà bougé au premier pas de l'esquive : le tracé part de sa place d'avant
		From = bKnown ? Last : Feet;
	}
	const bool bEnded = bWas && !bDashing;
	if (bEnded)
	{
		To = Feet;
	}
	bWas = bDashing;
	bKnown = true;
	Last = Feet;
	return bEnded;
}

void FBSArpenteurBrain::Begin(IBSEnemyDice& Dice)
{
	Cooldown = T.FirstDelay * Dice.Range(0.7f, 1.3f);
	Side = Dice.Chance(0.5f) ? 1.f : -1.f;
}

bool FBSArpenteurBrain::NoteDash(const FVector& Self, const FVector& From, const FVector& To)
{
	if (BSBestiaryDetail::Level(To - From).Size() < T.DashMin || BSBestiaryDetail::Level((From + To) * 0.5 - Self).Size() > T.SightCm)
	{
		return false;
	}
	DashFrom = From;
	DashTo = To;
	DashAge = 0.f;
	HeldAge = 0.f;
	Quiet = 0.f;
	return true;
}

void FBSArpenteurBrain::Age(float Dt)
{
	DashAge += Dt;
	HeldAge += Dt;
	Quiet += Dt;
	Cooldown -= Dt;
}

TArray<FBSAttackZone> FBSArpenteurBrain::TraceZones(const FVector& From, const FVector& To) const
{
	const FVector Run = BSBestiaryDetail::Level(To - From);
	const float Length = static_cast<float>(Run.Size());
	const FVector Dir = Run.GetSafeNormal();
	TArray<FBSAttackZone> Out;
	// Le sol du tracé est celui de l'arrivée : une esquive ne change pas d'étage
	const FVector Start(From.X, From.Y, To.Z);
	Out.Add(FBSAttackZone::Strip(Start - Dir * static_cast<double>(T.PadCm), Dir, 0.f, Length + 2.f * T.PadCm, T.Trace.HalfWidth));
	if (T.CrossShare > 0.f)
	{
		const FVector Across(-Dir.Y, Dir.X, 0.0);
		const float Arm = Out[0].FarCm * T.CrossShare;
		Out.Add(FBSAttackZone::Strip(Out[0].Middle() - Across * static_cast<double>(Arm * 0.5f), Across, 0.f, Arm, T.Trace.HalfWidth));
	}
	return Out;
}

EBSBestiaryAttack FBSArpenteurBrain::Choose(const FBSEnemySense& S, IBSEnemyDice& Dice)
{
	if (Cooldown > 0.f)
	{
		return EBSBestiaryAttack::None;
	}
	if (DashAge <= T.DashMemory)
	{
		return EBSBestiaryAttack::Trace;
	}
	return S.bDecisionTick && S.bLineOfSight && Quiet >= T.IdleS && BSBestiaryDetail::Level(S.ToTarget).Size() <= T.Point.RangeMax
		? EBSBestiaryAttack::Point : EBSBestiaryAttack::None;
}

void FBSArpenteurBrain::Walk(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& I)
{
	if (S.bDecisionTick && Dice.Chance(0.02f))
	{
		Side = -Side;
	}
	I.Velocity = BSBestiaryRules::KeepRange(S, T.MinDistance, T.MaxDistance, Side, T.LeashRadius);
	I.FaceDir = S.ToTarget;
}

void FBSArpenteurBrain::Opened(const FBSEnemySense& S)
{
	Quiet = 0.f;
	if (Attack == EBSBestiaryAttack::Trace)
	{
		Planted = TraceZones(DashFrom, DashTo);
		DashAge = 1.e6f;
	}
}

void FBSArpenteurBrain::Closed(EBSBestiaryAttack Kind, bool bWasLanded, IBSEnemyDice& Dice)
{
	Cooldown = T.Cooldown * Dice.Range(0.85f, 1.15f);
}

// ---------------------------------------------------------------- Bourdon

void FBSBellGauge::Step(const FBSBourdonTuning& T, float Dt)
{
	SinceRing += Dt;
	SinceHurt += Dt;
	Untouched += Dt;
	for (int32 i = Heard.Num() - 1; i >= 0; --i)
	{
		Heard[i].Age += Dt;
		if (Heard[i].Age > T.CrowdS)
		{
			Heard.RemoveAt(i);
		}
	}
	// Pleine, elle ne se tait plus : la note de trop part dès qu'il le peut
	if (bClosed || IsFull(T))
	{
		return;
	}
	if (SinceRing + 1e-4f >= T.SilenceS)
	{
		Rung = 0;
	}
	if (SinceHurt + 1e-4f >= T.SilenceS)
	{
		Hurt = 0.f;
	}
}

FBSBellGauge::FHeard* FBSBellGauge::Current(const FBSBourdonTuning& T, const FBSBellBlow& Blow)
{
	for (FHeard& H : Heard)
	{
		if (H.Hero != Blow.Hero || H.Number != Blow.Number || H.Gesture != Blow.Gesture)
		{
			continue;
		}
		const bool bSwing = Blow.Gesture == EBSBellGesture::Swing;
		const bool bLong = Blow.Gesture == EBSBellGesture::Skill || Blow.Gesture == EBSBellGesture::Ultimate;
		if (Blow.Number != 0 || H.Age + 1e-4f < (bSwing ? T.MinGapS : bLong ? T.SkillS : T.GestureS))
		{
			H.Age = bSwing && Blow.Number == 0 ? H.Age : 0.f; // une rafale tient tant qu'elle touche
			return &H;
		}
		return nullptr;
	}
	return nullptr;
}

float FBSBellGauge::Wound(const FBSBourdonTuning& T, float Share, bool bWhole)
{
	if (Share <= 0.f)
	{
		return 0.f;
	}
	SinceHurt = 0.f;
	const float Room = FMath::Max(T.NoteShare - Hurt, 0.f);
	if (bWhole)
	{
		Hurt += FMath::Min(Share, FMath::Max(Room - 0.01f, 0.f));
		return Share;
	}
	// Ce qui dépasse la note de trop tombe déjà sur une cloche raidie
	Hurt += FMath::Min(Share, Room);
	return FMath::Min(Share, Room) + FMath::Max(Share - Room, 0.f) * T.Brace;
}

FBSBellAnswer FBSBellGauge::Strike(const FBSBourdonTuning& T, const FBSBellBlow& Blow)
{
	FBSBellAnswer Out;
	const bool bHeard = Blow.Hero != 0 && Blow.Gesture != EBSBellGesture::Silent;
	FHeard* Same = bHeard ? Current(T, Blow) : nullptr;
	const float Share = FMath::Max(Blow.Share, 0.f);
	if (Same != nullptr && Same->bInSilence)
	{
		// Né dans le silence : toutes ses touches portent, même si la note part entre-temps
		Out.Mult = T.SilentMult;
		if (!bDeaf && !bClosed)
		{
			Wound(T, Share * Out.Mult, true);
		}
		return Out;
	}
	if (bDeaf)
	{
		return Out;
	}
	if (IsBraced(T))
	{
		Out.Mult = T.Brace;
		return Out;
	}
	if (bClosed)
	{
		return Out;
	}
	if (bHeard && Same == nullptr)
	{
		Out.bRang = true;
		Out.bInSilence = IsSilent(T);
		Out.Mult = Out.bInSilence ? T.SilentMult : 1.f;
		Heard.RemoveAll([&Blow](const FHeard& H) { return H.Hero == Blow.Hero && H.Gesture == Blow.Gesture && H.Number == Blow.Number; });
		FHeard& Fresh = Heard.AddDefaulted_GetRef();
		Fresh.Hero = Blow.Hero;
		Fresh.Gesture = Blow.Gesture;
		Fresh.Number = Blow.Number;
		Fresh.bInSilence = Out.bInSilence;
		SinceRing = 0.f;
		Untouched = 0.f;
		++Rung;
	}
	if (Share > 0.f)
	{
		Out.Mult *= Wound(T, Share * Out.Mult, Out.bInSilence) / (Share * Out.Mult);
	}
	return Out;
}

int32 FBSBellGauge::Limit(const FBSBourdonTuning& T) const
{
	int32 Heroes = 0;
	for (int32 i = 0; i < Heard.Num(); ++i)
	{
		bool bFirst = true;
		for (int32 k = 0; k < i; ++k)
		{
			bFirst = bFirst && Heard[k].Hero != Heard[i].Hero;
		}
		Heroes += bFirst ? 1 : 0;
	}
	return FMath::Max(T.Hits + T.HitsPerHero * FMath::Max(Heroes - 1, 0), 1);
}

int32 FBSBellGauge::GetRung(const FBSBourdonTuning& T) const
{
	const int32 Most = Limit(T);
	if (IsFull(T))
	{
		return Most;
	}
	return FMath::Min(FMath::Max(Rung, static_cast<int32>(Hurt / T.NoteShare * static_cast<float>(Most))), Most);
}

int32 FBSBellGauge::Cracks(const FBSBourdonTuning& T) const
{
	const int32 Now = GetRung(T);
	return FMath::Clamp(Now * 5 / Limit(T), Now > 0 ? 1 : 0, 5);
}

EBSBestiaryAttack FBSBourdonBrain::Choose(const FBSEnemySense& S, IBSEnemyDice& Dice)
{
	if (Gauge.IsFull(T))
	{
		return EBSBestiaryAttack::Overload;
	}
	return S.bDecisionTick && Cooldown <= 0.f && BSBestiaryDetail::Level(S.ToTarget).Size() <= T.Swing.RangeMax
		? EBSBestiaryAttack::Swing : EBSBestiaryAttack::None;
}

void FBSBourdonBrain::Walk(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& I)
{
	Cooldown -= Dt;
	BSBestiaryDetail::Approach(S, T.StopDistance, I);
}

void FBSBourdonBrain::Opened(const FBSEnemySense& S)
{
	if (Attack == EBSBestiaryAttack::Overload)
	{
		Gauge.Close();
	}
}

void FBSBourdonBrain::Closed(EBSBestiaryAttack Kind, bool bWasLanded, IBSEnemyDice& Dice)
{
	Cooldown = T.Cooldown * Dice.Range(0.85f, 1.15f);
	if (Kind == EBSBestiaryAttack::Overload)
	{
		Gauge.Reopen();
	}
}

// ---------------------------------------------------------------- Glaneur

bool FBSGlaneurBrain::Reach(float DistanceCm)
{
	if (DistanceCm > T.ReachCm || SinceCatch + 1e-4f < T.IntakeS || Load + Flights.Num() >= FBSGlaneurTuning::MaxLoad)
	{
		return false;
	}
	SinceCatch = 0.f;
	Flights.Add(T.CatchS);
	return true;
}

int32 FBSGlaneurBrain::StepLoad(float Dt)
{
	SinceCatch += Dt;
	int32 Landed = 0;
	for (int32 i = Flights.Num() - 1; i >= 0; --i)
	{
		Flights[i] -= Dt;
		if (Flights[i] <= 1e-4f)
		{
			Flights.RemoveAt(i);
			++Landed;
		}
	}
	Load = FMath::Min(Load + Landed, FBSGlaneurTuning::MaxLoad);
	return Landed;
}

int32 FBSGlaneurBrain::Spill()
{
	const int32 Was = Load;
	Load = 0;
	Flights.Reset();
	return Was;
}

float FBSGlaneurBrain::Guard(float FacingDot, bool bArea) const
{
	if (IsFromBehind(FacingDot))
	{
		return T.BackMult;
	}
	const bool bFront = FacingDot >= FMath::Cos(FMath::DegreesToRadians(T.GuardHalfAngle));
	return bFront && !bArea ? FMath::Max(1.f - T.GuardPerLoad * static_cast<float>(Load), 0.2f) : 1.f;
}

float FBSGlaneurBrain::DamageMult() const
{
	return Shown.DamageMult * (Attack == EBSBestiaryAttack::Dump ? 1.f + T.DamagePerLoad * static_cast<float>(Thrown) : 1.f);
}

FBSBestiaryMove FBSGlaneurBrain::MoveOf(EBSBestiaryAttack Kind) const
{
	if (Kind != EBSBestiaryAttack::Dump)
	{
		return T.Hook;
	}
	FBSBestiaryMove M = T.Dump;
	M.Far += T.FarPerLoad * static_cast<float>(Load);
	return M;
}

EBSBestiaryAttack FBSGlaneurBrain::Choose(const FBSEnemySense& S, IBSEnemyDice& Dice)
{
	if (!S.bDecisionTick || Cooldown > 0.f)
	{
		return EBSBestiaryAttack::None;
	}
	const double Dist = BSBestiaryDetail::Level(S.ToTarget).Size();
	if (Load >= T.DumpFrom && S.bLineOfSight && Dist <= MoveOf(EBSBestiaryAttack::Dump).Far * 0.8f)
	{
		return EBSBestiaryAttack::Dump;
	}
	return Dist <= T.Hook.RangeMax ? EBSBestiaryAttack::Hook : EBSBestiaryAttack::None;
}

void FBSGlaneurBrain::Walk(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& I)
{
	Cooldown -= Dt;
	if (S.bDecisionTick && Dice.Chance(0.02f))
	{
		Side = -Side;
	}
	if (S.bHasAllies && Load < T.DumpFrom)
	{
		I.Velocity = BSBestiaryRules::KeepRange(S, T.MinDistance, T.MaxDistance, Side, T.LeashRadius);
		I.FaceDir = S.ToTarget;
		return;
	}
	BSBestiaryDetail::Approach(S, T.StopDistance, I);
}

void FBSGlaneurBrain::Opened(const FBSEnemySense& S)
{
	Thrown = Attack == EBSBestiaryAttack::Dump ? Load : 0;
}

void FBSGlaneurBrain::Closed(EBSBestiaryAttack Kind, bool bWasLanded, IBSEnemyDice& Dice)
{
	Cooldown = T.Cooldown * Dice.Range(0.85f, 1.15f);
	Thrown = 0;
}
