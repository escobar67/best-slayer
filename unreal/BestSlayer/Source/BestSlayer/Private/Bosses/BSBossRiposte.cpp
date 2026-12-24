#include "Bosses/BSBossRiposte.h"

#include "Bosses/BSBossLogic.h"

namespace
{
	constexpr float RipCm = 100.f;
	/** Tolérance d'un pas : un coup prévu à 0,5 s tombe au 30e pas, pas au 31e. */
	constexpr float RipSlack = 1e-3f;

	FVector RipFlat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
	FName RipKey(int32 Index, const TCHAR* Field) { return FName(*(FString(TEXT("strikes.")) + FString::FromInt(Index) + TEXT(".") + Field)); }
}

bool FBSBossStrike::Hits(const FVector& Hero, float HeroRadiusCm) const
{
	const FVector Rel = RipFlat(Hero - Center);
	const float Dist = static_cast<float>(Rel.Size());
	switch (Shape)
	{
	case EShape::Corridor:
	{
		const float Along = static_cast<float>(FVector::DotProduct(Rel, Dir));
		const float Side = static_cast<float>((Rel - Dir * Along).Size());
		return Along >= 0.f && Along <= SizeA && Side <= SizeB * 0.5f;
	}
	case EShape::Annulus:
		return Dist >= SizeA && Dist <= SizeB;
	default:
		return Dist <= SizeA + HeroRadiusCm;
	}
}

FBSBossBarrage::FBSBossBarrage(FName InAttack, const TArray<FBSBossStrike>& InStrikes, float LeadS, float MinTelegraphS, bool bInScripted)
	: Attack(InAttack), bScripted(bInScripted), Strikes(InStrikes)
{
	for (const FBSBossStrike& S : Strikes)
	{
		// Annonce demandée (Warn), jamais sous le télégraphe minimal ; sans Warn, dès le début de la préparation
		const float Land = FMath::Max(LeadS + S.At, MinTelegraphS);
		LandAt.Add(Land);
		ShowAt.Add(S.Warn > 0.f ? FMath::Max(Land - FMath::Max(S.Warn, MinTelegraphS), 0.f) : 0.f);
		Steps.Add(EStep::Hidden);
		ZoneIds.Add(0);
	}
}

void FBSBossBarrage::Advance(float Dt, TArray<int32>& OutShown, TArray<int32>& OutLanded)
{
	for (int32 i = 0; i < Strikes.Num(); ++i)
	{
		if (Steps[i] == EStep::Hidden && Clock >= ShowAt[i] - RipSlack)
		{
			Steps[i] = EStep::Shown;
			OutShown.Add(i);
		}
	}
	Clock += Dt;
	for (int32 i = 0; i < Strikes.Num(); ++i)
	{
		if (Steps[i] == EStep::Shown && Clock >= LandAt[i] - RipSlack)
		{
			Steps[i] = EStep::Done;
			OutLanded.Add(i);
		}
	}
}

float FBSBossBarrage::Progress(int32 Index) const
{
	return FMath::Clamp((Clock - ShowAt[Index]) / FMath::Max(LandAt[Index] - ShowAt[Index], 0.01f), 0.f, 1.f);
}

bool FBSBossBarrage::IsDone() const
{
	for (const EStep S : Steps)
	{
		if (S != EStep::Done) { return false; }
	}
	return true;
}

EBSBossRiposte BSBossRiposteRules::KindOf(const FBSBossAttackData& Attack)
{
	const int32 Kind = FMath::RoundToInt(Attack.GetNumber(TEXT("riposte")));
	return Kind >= 0 && Kind <= static_cast<int32>(EBSBossRiposte::Scripted) ? static_cast<EBSBossRiposte>(Kind) : EBSBossRiposte::None;
}

FName BSBossRiposteRules::Pick(FBSBossAttackSelector& Selector, FRandomStream& Rng, int32 Phase, float DistM, const TMap<FName, FBSBossAttackData>& Attacks,
	bool bOut, TFunctionRef<bool(FName)> CanUse, TFunctionRef<bool(EBSBossRiposte)> MayRiposte, TFunctionRef<float(FName)> WeightMult)
{
	const auto Kind = [&Attacks](FName Id) { return KindOf(Attacks.FindChecked(Id)); };
	if (bOut)
	{
		const FName Answer = Selector.Choose(Rng, Phase, DistM, [&](FName Id) { return Kind(Id) != EBSBossRiposte::None && MayRiposte(Kind(Id)); }, WeightMult);
		if (!Answer.IsNone())
		{
			return Answer;
		}
		// Aucune riposte prête : au moins rien qui ignore le héros collé (grappin, bélier, couvée…)
		const FName Near = Selector.Choose(Rng, Phase, DistM, [&](FName Id)
			{ return Kind(Id) == EBSBossRiposte::None && Attacks.FindChecked(Id).GetNumber(TEXT("far")) <= 0.f && CanUse(Id); }, WeightMult);
		if (!Near.IsNone())
		{
			return Near;
		}
	}
	return Selector.Choose(Rng, Phase, DistM, [&](FName Id) { return Kind(Id) == EBSBossRiposte::None ? CanUse(Id) : MayRiposte(Kind(Id)); }, WeightMult);
}

FName BSBossRiposteRules::ChainTo(const TMap<FName, FBSBossAttackData>& Attacks, FName Next, TFunctionRef<bool(EBSBossRiposte)> MayRiposte)
{
	const FBSBossAttackData* Cfg = Attacks.Find(Next);
	const EBSBossRiposte Kind = Cfg ? KindOf(*Cfg) : EBSBossRiposte::Scripted;
	if (Kind == EBSBossRiposte::None || Kind == EBSBossRiposte::Scripted || MayRiposte(Kind))
	{
		return Cfg ? Next : NAME_None;
	}
	if (Kind == EBSBossRiposte::Rear && MayRiposte(EBSBossRiposte::Contact))
	{
		for (const TPair<FName, FBSBossAttackData>& Pair : Attacks)
		{
			if (KindOf(Pair.Value) == EBSBossRiposte::Contact) { return Pair.Key; }
		}
	}
	return NAME_None;
}

int32 BSBossRiposteRules::NearestWithin(const TArray<FVector>& Heroes, const TArray<float>& Radii, const FVector& Boss, float ReachCm)
{
	int32 Best = -1;
	float BestGap = ReachCm;
	for (int32 i = 0; i < Heroes.Num(); ++i)
	{
		const float Gap = static_cast<float>(RipFlat(Heroes[i] - Boss).Size()) - Radii[i];
		if (Gap <= BestGap)
		{
			Best = i;
			BestGap = Gap;
		}
	}
	return Best;
}

void BSBossRiposteRules::ScaleCooldowns(TMap<FName, FBSBossAttackData>& Attacks, float Mult)
{
	for (TPair<FName, FBSBossAttackData>& Pair : Attacks)
	{
		const EBSBossRiposte Kind = KindOf(Pair.Value);
		if (Kind == EBSBossRiposte::Contact || Kind == EBSBossRiposte::Rear) { Pair.Value.Cooldown *= FMath::Max(Mult, 0.f); }
	}
}

void BSBossRiposteRules::ScaleRecovery(TMap<FName, FBSBossAttackData>& Attacks, float Mult)
{
	for (TPair<FName, FBSBossAttackData>& Pair : Attacks)
	{
		Pair.Value.Recover *= FMath::Max(Mult, 0.f);
		for (const TCHAR* Key : {TEXT("exhausted"), TEXT("exposed"), TEXT("echo_recover"), TEXT("stuck")})
		{
			if (float* Open = Pair.Value.Numbers.Find(FName(Key))) { *Open *= FMath::Max(Mult, 0.f); }
		}
	}
}

float BSBossRiposteRules::Capped(float Damage, float HeroMaxHealth, float Share)
{
	return Share > 0.f && HeroMaxHealth > 0.f ? FMath::Min(Damage, HeroMaxHealth * Share) : Damage;
}

int32 BSBossRiposteRules::CutWorth(float StaggerGain, float HeavyGain, int32 Needed)
{
	return HeavyGain > 0.f && StaggerGain >= HeavyGain ? Needed : 1;
}

FVector BSBossRiposteRules::Turned(const FVector& Dir, float Deg)
{
	const float A = FMath::DegreesToRadians(Deg);
	const float C = FMath::Cos(A);
	const float S = FMath::Sin(A);
	return FVector(Dir.X * C - Dir.Y * S, Dir.X * S + Dir.Y * C, 0.f);
}

TArray<FBSBossStrike> BSBossRiposteRules::Read(const FBSBossAttackData& Attack, const FVector& Origin, const FVector& Facing)
{
	TArray<FBSBossStrike> Out;
	const FVector Ahead = RipFlat(Facing).GetSafeNormal();
	for (int32 i = 1; Attack.Numbers.Contains(RipKey(i, TEXT("size"))); ++i)
	{
		const auto Num = [&Attack, i](const TCHAR* Field) { return Attack.GetNumber(RipKey(i, Field)); };
		FBSBossStrike S;
		S.Shape = static_cast<FBSBossStrike::EShape>(FMath::Clamp(FMath::RoundToInt(Num(TEXT("shape"))), 0, 2));
		S.Dir = Turned(Ahead, Num(TEXT("angle_deg")));
		S.Center = Origin + S.Dir * (Num(TEXT("offset")) * RipCm);
		S.SizeA = Num(TEXT("size")) * RipCm;
		S.SizeB = Num(TEXT("width")) * RipCm;
		S.At = Num(TEXT("at"));
		S.Warn = Num(TEXT("warn"));
		S.bClean = Num(TEXT("clean")) > 0.f;
		Out.Add(S);
	}
	return Out;
}

bool BSBossRiposteRules::IsBehind(const FVector& Hero, const FVector& Boss, const FVector& Facing, float RearDeg, float ReachCm)
{
	const FVector To = RipFlat(Hero - Boss);
	const FVector Ahead = RipFlat(Facing);
	if (To.SizeSquared() < 1.f || Ahead.SizeSquared() < 1e-6f || To.Size() > ReachCm)
	{
		return false;
	}
	const float Cos = static_cast<float>(FVector::DotProduct(Ahead.GetSafeNormal(), To.GetSafeNormal()));
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, -1.f, 1.f))) > RearDeg;
}

void FBSBossPatience::Load(const TMap<FName, float>& Contact, float Mult)
{
	const auto Num = [&Contact](const TCHAR* Key, float Default)
	{
		const float* Found = Contact.Find(FName(Key));
		return Found ? *Found : Default;
	};
	GapM = Num(TEXT("gap"), 0.f);
	PatienceS = Num(TEXT("patience"), 0.f) * FMath::Max(Mult, 0.f);
	RearDeg = Num(TEXT("rear_deg"), RearDeg);
	RearReachM = Num(TEXT("rear_reach"), RearReachM);
	Worn = 0.f;
}

void FBSBossPatience::Tick(bool bHugged, float Dt)
{
	Worn = FMath::Clamp(Worn + (bHugged ? Dt : -Dt), 0.f, PatienceS + 1.f);
}

void FBSBossPincer::Tick(float Dt)
{
	Now += Dt;
}

bool FBSBossPincer::Hit(int32 Hero, const FVector& Boss, const FVector& From)
{
	const FVector Way = RipFlat(From - Boss).GetSafeNormal();
	if (WindowS <= 0.f || Now < Ready || Way.IsNearlyZero())
	{
		return false;
	}
	const bool bOther = LastHero >= 0 && Hero != LastHero && Now - LastAt <= WindowS;
	const float Cos = static_cast<float>(FVector::DotProduct(Way, LastWay));
	if (bOther && FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, -1.f, 1.f))) >= MinAngleDeg)
	{
		Ready = Now + CooldownS;
		LastHero = -1;
		return true;
	}
	LastHero = Hero;
	LastWay = Way;
	LastAt = Now;
	return false;
}
