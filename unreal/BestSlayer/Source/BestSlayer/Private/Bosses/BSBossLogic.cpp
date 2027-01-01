#include "Bosses/BSBossLogic.h"

// ---------------------------------------------------------------- BSBossRules (boss_rules.gd)

int32 BSBossRules::ToTicks(float Seconds)
{
	return FMath::Max(FMath::RoundToInt(Seconds * TicksPerSecond), 0);
}

int32 BSBossRules::TelegraphTicks(float WindupS, float MinTelegraphS)
{
	return FMath::Max(ToTicks(WindupS), ToTicks(MinTelegraphS));
}

int32 BSBossRules::RecoverTicks(float RecoverS, int32 Phase, float PhaseRecoverMult)
{
	return ToTicks(RecoverS * FMath::Pow(PhaseRecoverMult, static_cast<float>(FMath::Max(Phase - 1, 0))));
}

float BSBossRules::CoopHealthMult(int32 Heroes, float PerExtraHero)
{
	return 1.f + PerExtraHero * static_cast<float>(FMath::Max(Heroes, 1) - 1);
}

float BSBossRules::ScaledDamage(float Base, float BossMult, float SlotMult, float Rage)
{
	return Base * BossMult * SlotMult * Rage;
}

bool BSBossRules::RingHits(float FlatDist, float Radius, float HalfWidth, float HeroHeight, float JumpHeight)
{
	return FMath::Abs(FlatDist - Radius) <= HalfWidth && HeroHeight < JumpHeight;
}

// ---------------------------------------------------------------- FBSBossPhases (boss_phases.gd)

float FBSBossPhases::NextThresholdHP(float MaxHealth) const
{
	const int32 Index = Phase - 1 + (bPending ? 1 : 0);
	return Thresholds.IsValidIndex(Index) ? MaxHealth * Thresholds[Index] : -1.f;
}

float FBSBossPhases::ClampDamage(float Health, float MaxHealth, float Damage) const
{
	const float T = NextThresholdHP(MaxHealth);
	if (T < 0.f)
	{
		return bPending ? FMath::Min(Damage, FMath::Max(Health - MinPendingHP, 0.f)) : Damage;
	}
	return FMath::Min(Damage, FMath::Max(Health - T, 0.f));
}

bool FBSBossPhases::Reached(float Health, float MaxHealth) const
{
	const float T = NextThresholdHP(MaxHealth);
	return T >= 0.f && Health <= T + 0.001f;
}

int32 FBSBossPhases::Advance()
{
	bPending = false;
	Phase = FMath::Min(Phase + 1, PhaseCount());
	return Phase;
}

// ---------------------------------------------------------------- FBSBossAttackSelector (boss_attack_selector.gd)

FBSBossAttackSelector::FBSBossAttackSelector(const TMap<FName, FBSBossAttackData>& InAttacks, float InRepeatWeightMult, int32 InMaxRepeats)
	: Attacks(InAttacks), RepeatWeightMult(InRepeatWeightMult), MaxRepeats(InMaxRepeats)
{
}

void FBSBossAttackSelector::Tick()
{
	for (TPair<FName, int32>& Pair : Cooldowns)
	{
		Pair.Value = FMath::Max(Pair.Value - 1, 0);
	}
}

TArray<FName> FBSBossAttackSelector::ReadyAttacks(int32 Phase, float DistM) const
{
	TArray<FName> Ids;
	Attacks.GetKeys(Ids);
	Ids.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
	TArray<FName> Out;
	for (const FName& Id : Ids)
	{
		const FBSBossAttackData& A = Attacks[Id];
		if (Phase < A.MinPhase || Phase > A.MaxPhase || GetCooldownTicks(Id) > 0)
		{
			continue;
		}
		if (DistM < A.MinRange || (A.MaxRange >= 0.f && DistM > A.MaxRange))
		{
			continue;
		}
		if (WouldExceedRepeats(Id))
		{
			continue;
		}
		Out.Add(Id);
	}
	return Out;
}

float FBSBossAttackSelector::WeightOf(FName Id) const
{
	const FBSBossAttackData* A = Attacks.Find(Id);
	float W = A ? A->Weight : 1.f;
	if (History.Num() > 0 && History.Last() == Id)
	{
		W *= RepeatWeightMult;
	}
	return W;
}

FName FBSBossAttackSelector::Choose(FRandomStream& Rng, int32 Phase, float DistM)
{
	return Choose(Rng, Phase, DistM, [](FName) { return true; });
}

FName FBSBossAttackSelector::Choose(FRandomStream& Rng, int32 Phase, float DistM, TFunctionRef<bool(FName)> CanUse)
{
	return Choose(Rng, Phase, DistM, CanUse, [](FName) { return 1.f; });
}

FName FBSBossAttackSelector::Choose(FRandomStream& Rng, int32 Phase, float DistM, TFunctionRef<bool(FName)> CanUse, TFunctionRef<float(FName)> WeightMult)
{
	TArray<FName> Options = ReadyAttacks(Phase, DistM);
	Options.RemoveAll([&CanUse](const FName& Id) { return !CanUse(Id); });
	if (Options.Num() == 0)
	{
		return NAME_None;
	}
	float Total = 0.f;
	for (const FName& Id : Options)
	{
		Total += WeightOf(Id) * WeightMult(Id);
	}
	float Roll = Rng.FRand() * Total;
	FName Picked = Options.Last();
	for (const FName& Id : Options)
	{
		Roll -= WeightOf(Id) * WeightMult(Id);
		if (Roll < 0.f)
		{
			Picked = Id;
			break;
		}
	}
	Record(Picked);
	return Picked;
}

void FBSBossAttackSelector::Record(FName Id)
{
	History.Add(Id);
	while (History.Num() > FMath::Max(MaxRepeats, 1) + 1)
	{
		History.RemoveAt(0);
	}
	const FBSBossAttackData* A = Attacks.Find(Id);
	if (A && A->Cooldown > 0.f)
	{
		Cooldowns.Add(Id, BSBossRules::ToTicks(A->Cooldown));
	}
}

bool FBSBossAttackSelector::WouldExceedRepeats(FName Id) const
{
	if (History.Num() < MaxRepeats)
	{
		return false;
	}
	for (int32 i = History.Num() - MaxRepeats; i < History.Num(); ++i)
	{
		if (History[i] != Id)
		{
			return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------- FBSBossStagger (boss_stagger.gd)

namespace
{
	float Num(const TMap<FName, float>& Map, const TCHAR* Key, float Default)
	{
		const float* Found = Map.Find(Key);
		return Found ? *Found : Default;
	}
}

FBSBossStagger::FBSBossStagger(const FBSBossCommonData& Common, int32 Heroes, float PerExtraHero)
{
	const TMap<FName, float>& C = Common.Stagger;
	Threshold = FirstThreshold = ThresholdFor(Num(C, TEXT("threshold"), 100.f), PerExtraHero, Heroes);
	DecayPerTick = Num(C, TEXT("decay_per_s"), 5.f) / BSBossRules::TicksPerSecond;
	StunTicks = BSBossRules::ToTicks(Num(C, TEXT("stun_time"), 3.f));
	DecayDelayTicks = BSBossRules::ToTicks(Num(C, TEXT("decay_delay"), 1.f));
	DamageTakenMult = Num(C, TEXT("damage_taken_mult"), 1.25f);
	BackAngleDeg = Num(C, TEXT("back_angle_deg"), 120.f);
	Gains.Add(TEXT("normal"), Num(C, TEXT("gain_normal"), 1.f));
	Gains.Add(TEXT("finisher"), Num(C, TEXT("gain_finisher"), 8.f));
	Gains.Add(TEXT("blade"), Num(C, TEXT("gain_blade"), 3.f));
	Gains.Add(TEXT("blade_back"), Num(C, TEXT("gain_blade_back"), 6.f));
	Gains.Add(TEXT("reflect"), Num(C, TEXT("gain_reflect"), 25.f));
	Gains.Add(TEXT("reflect_giant"), Num(C, TEXT("gain_reflect_giant"), 35.f));
	TagGains = Common.StaggerTagGains;
}

void FBSBossStagger::MakeRare(const FBSBossCommonData& Common, float CapMost)
{
	const float First = Num(Common.Stagger, TEXT("rare_threshold"), 0.f);
	const float Base = Num(Common.Stagger, TEXT("threshold"), 100.f);
	if (First <= 0.f || Base <= 0.f)
	{
		return;
	}
	Threshold = FirstThreshold = FirstThreshold * First / Base; // la part de l'équipe est déjà dedans
	RareGrowth = FMath::Max(Num(Common.Stagger, TEXT("rare_growth"), 0.f), 0.f);
	const float Cap = Num(Common.Stagger, TEXT("rare_cap"), 1.f);
	RareCap = FMath::Max(CapMost > 0.f ? FMath::Min(Cap, CapMost) : Cap, 1.f);
}

bool FBSBossStagger::Fill()
{
	if (Value < Threshold)
	{
		return false;
	}
	StunLeft = StunTicks;
	++Stuns;
	return true;
}

float FBSBossStagger::ThresholdFor(float Base, float PerExtraHero, int32 Heroes)
{
	return Base * (1.f + PerExtraHero * static_cast<float>(FMath::Max(Heroes, 1) - 1));
}

bool FBSBossStagger::IsBackHit(const FVector& BossForward, const FVector& BossPos, const FVector& Origin, float AngleDeg)
{
	const FVector ToHit(Origin.X - BossPos.X, Origin.Y - BossPos.Y, 0.f);
	const FVector Fwd(BossForward.X, BossForward.Y, 0.f);
	if (ToHit.SizeSquared() < 1.f || Fwd.SizeSquared() < 1e-6f)
	{
		return false;
	}
	const float Cos = FVector::DotProduct(Fwd.GetSafeNormal(), ToHit.GetSafeNormal());
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, -1.f, 1.f))) > AngleDeg;
}

float FBSBossStagger::GainFor(FName Tag, bool bFromBack) const
{
	static const FName Finisher(TEXT("finisher")), Blade(TEXT("blade")), BladeUlt(TEXT("blade_ult")),
		Reflect(TEXT("reflect")), ReflectGiant(TEXT("reflect_giant")), GiantReflect(TEXT("giant_reflect"));
	if (Tag == Finisher) return Gains.FindRef(TEXT("finisher"));
	if (Tag == Blade || Tag == BladeUlt) return Gains.FindRef(bFromBack ? TEXT("blade_back") : TEXT("blade"));
	if (Tag == Reflect) return Gains.FindRef(TEXT("reflect"));
	if (Tag == ReflectGiant || Tag == GiantReflect) return Gains.FindRef(TEXT("reflect_giant"));
	const float* Found = TagGains.Find(Tag);
	return Found ? *Found : Gains.FindRef(TEXT("normal"));
}

bool FBSBossStagger::AddHit(FName Tag, bool bFromBack)
{
	if (IsStunned())
	{
		return false;
	}
	TicksSinceHit = 0;
	Value = FMath::Min(Value + GainFor(Tag, bFromBack), Threshold);
	return Fill();
}

bool FBSBossStagger::AddAmount(float Amount)
{
	if (IsStunned() || Amount <= 0.f)
	{
		return false;
	}
	TicksSinceHit = 0;
	Value = FMath::Min(Value + Amount, Threshold);
	return Fill();
}

bool FBSBossStagger::Tick(bool bAllowDecay)
{
	if (IsStunned())
	{
		if (--StunLeft <= 0)
		{
			StunLeft = 0;
			Value = 0.f;
			Threshold = FirstThreshold * FMath::Min(1.f + RareGrowth * static_cast<float>(Stuns), RareCap);
			return true;
		}
		return false;
	}
	if (TicksSinceHit < (1 << 30))
	{
		++TicksSinceHit;
	}
	if (bAllowDecay && TicksSinceHit > DecayDelayTicks)
	{
		Value = FMath::Max(Value - DecayPerTick, 0.f);
	}
	return false;
}

// --- Contremaître -------------------------------------------------------------------------------------------------

bool BSContremaitreMath::InAnnulus(const FVector& P, const FVector& Center, float Inner, float Outer)
{
	const float D = FVector2D(P.X - Center.X, P.Y - Center.Y).Size();
	return D >= Inner && D <= Outer;
}

bool BSContremaitreMath::InCorridor(const FVector& P, const FVector& Origin, const FVector& Dir, float Length, float HalfWidth)
{
	const FVector2D D = FVector2D(Dir.X, Dir.Y).GetSafeNormal();
	const FVector2D Rel(P.X - Origin.X, P.Y - Origin.Y);
	const float Along = FVector2D::DotProduct(Rel, D);
	return Along >= 0.f && Along <= Length && FMath::Abs(FVector2D::DotProduct(Rel, FVector2D(-D.Y, D.X))) <= HalfWidth;
}

TArray<FVector> BSContremaitreMath::StarDirs(float Start, int32 Count)
{
	TArray<FVector> Out;
	for (int32 i = 0; i < Count; ++i)
	{
		const float A = Start + UE_TWO_PI * static_cast<float>(i) / static_cast<float>(Count);
		Out.Add(FVector(FMath::Cos(A), FMath::Sin(A), 0.f));
	}
	return Out;
}

float BSContremaitreMath::RamLength(const FVector& From, const FVector& Dir, float Wall, float Edge,
	float MaxLength, float MinLength, float WallMargin)
{
	float Reach = MaxLength;
	if (Wall >= 0.f)
	{
		Reach = FMath::Min(Reach, Wall);
	}
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const float D = Dir[Axis];
		if (FMath::Abs(D) > 0.001f)
		{
			Reach = FMath::Min(Reach, (Edge * FMath::Sign(D) - From[Axis]) / D);
		}
	}
	return FMath::Clamp(Reach - WallMargin, MinLength, MaxLength);
}

float BSContremaitreMath::LeapHeight(float K, float Height, float Rise, float Hold)
{
	K = FMath::Clamp(K, 0.f, 1.f);
	Rise = FMath::Clamp(Rise, 0.05f, 0.9f);
	Hold = FMath::Clamp(Hold, 0.f, 0.9f - Rise);
	if (K <= Rise)
	{
		return FMath::Sin(K / Rise * UE_HALF_PI) * Height;
	}
	if (K <= Rise + Hold)
	{
		return Height;
	}
	const float F = (K - Rise - Hold) / FMath::Max(1.f - Rise - Hold, 0.01f);
	return (1.f - F * F) * Height;
}

float BSContremaitreMath::LeapGlide(float K, float Rise, float Hold)
{
	const float X = FMath::Clamp(K / FMath::Max(Rise + Hold * 0.5f, 0.05f), 0.f, 1.f);
	return X * X * (3.f - 2.f * X); // smoothstep(0, 1, x) de Godot
}

bool BSContremaitreMath::ChainCrossed(float Angle, float Before, float After)
{
	float Rel = FMath::Fmod(Angle - Before, UE_TWO_PI);
	if (Rel < 0.f)
	{
		Rel += UE_TWO_PI;
	}
	return Rel <= After - Before;
}

// --- Armure du boss final (boss_armor.gd) ---------------------------------------------------------------------------

void FBSBossArmor::Tick()
{
	++Now;
	int32 Expired = 0;
	while (Expired < Window.Num() && Now - Window[Expired].Tick > WindowTicks)
	{
		++Expired;
	}
	if (Expired > 0)
	{
		Window.RemoveAt(0, Expired);
	}
	if (Tier > 0 && Now - LastHitTick >= CalmTicks)
	{
		--Tier;
		LastHitTick = Now;
	}
}

bool FBSBossArmor::Record(float Damage, float MaxHealth)
{
	if (!bEnabled || Damage <= 0.f || MaxHealth <= 0.f)
	{
		return false;
	}
	Window.Add({Now, Damage});
	LastHitTick = Now;
	float Total = 0.f;
	for (const FEntry& E : Window)
	{
		Total += E.Damage;
	}
	if (Total >= ThresholdShare * MaxHealth && Tier < MaxTier)
	{
		++Tier;
		Window.Reset();
		return true;
	}
	return false;
}
