#include "Enemies/Elites/BSEliteRules.h"

#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"
#include "Waves/BSWaveTables.h"

const TCHAR* const BSEliteRules::Fast = TEXT("rapide");
const TCHAR* const BSEliteRules::Armored = TEXT("blinde");
const TCHAR* const BSEliteRules::Burning = TEXT("incendiaire");
const TCHAR* const BSEliteRules::Unstable = TEXT("instable");
const TCHAR* const BSEliteRules::Swapping = TEXT("permutant");
const TCHAR* const BSEliteRules::Echoing = TEXT("remanent");
const TCHAR* const BSEliteRules::Leeching = TEXT("parasite");
const TCHAR* const BSEliteRules::Bracing = TEXT("galvanisant");

namespace
{
	double EliteNumber(const FBSFlatJson& J, const FString& Prefix, const TCHAR* Field, double Default)
	{
		float V = 0.f;
		return J.Number(FBSFlatJson::Key(Prefix, FString(Field)), V) ? BSProgressionNum::Exact(V) : Default;
	}

	void EliteScale(float& Value, double Mult) { Value = static_cast<float>(static_cast<double>(Value) * Mult); }
}

FString FBSEliteAffixes::LabelOf(const FString& Id) const
{
	for (int32 i = 0; i < Ids.Num(); ++i)
	{
		if (Ids[i] == Id)
		{
			return Labels[i];
		}
	}
	return Id;
}

FString FBSEliteAffixes::FitFor(const FString& Id, const FString& TypeId, const FString& Taken) const
{
	int32 At = 0;
	while (At < Ids.Num() && Ids[At] != Id)
	{
		++At;
	}
	for (int32 Step = 0; At < Ids.Num() && Step < Ids.Num(); ++Step)
	{
		const FString& Next = Ids[(At + Step) % Ids.Num()];
		if (Next != Taken && Fits(Next, TypeId))
		{
			return Next;
		}
	}
	return FString();
}

bool FBSEliteTables::Build(const FBSFlatJson& Enemies, FBSEliteTables& Out, TArray<FString>& OutErrors)
{
	Out = FBSEliteTables();
	const FString Root = TEXT("elite");
	const FString AffixRoot = TEXT("elite.affixes");
	if (!Enemies.HasObject(Root) || !Enemies.HasObject(AffixRoot))
	{
		OutErrors.Add(TEXT("enemies.json > elite.affixes : bloc absent, pas d'Élites"));
		return false;
	}
	Out.HealthMult = EliteNumber(Enemies, Root, TEXT("health_mult"), 5.0);
	Out.DamageMult = EliteNumber(Enemies, Root, TEXT("damage_mult"), 1.5);
	Out.XpMult = static_cast<int32>(EliteNumber(Enemies, Root, TEXT("xp_mult"), 8.0));
	Out.KnockbackResist = EliteNumber(Enemies, Root, TEXT("knockback_resist"), 0.7);
	Out.Scale = EliteNumber(Enemies, Root, TEXT("scale"), 1.6);

	FBSEliteAffixes& A = Out.Affixes;
	A.Ids = FBSWaveTables::ChildIds(Enemies, AffixRoot);
	for (const FString& Id : A.Ids)
	{
		A.Labels.Add(Enemies.TextOr(FBSFlatJson::Key(FBSFlatJson::Key(AffixRoot, Id), TEXT("label")), Id));
		for (const FString& TypeId : Enemies.Texts(FBSFlatJson::Key(FBSFlatJson::Key(AffixRoot, Id), TEXT("not_for"))))
		{
			A.Barred.Add(Id + TEXT("/") + TypeId);
		}
	}
	const FString FastKey = FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Fast));
	A.FastSpeedMult = EliteNumber(Enemies, FastKey, TEXT("speed_mult"), 1.35);
	A.FastPrepMult = EliteNumber(Enemies, FastKey, TEXT("prep_mult"), 0.85);
	A.ArmorBonus = EliteNumber(Enemies, FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Armored)), TEXT("armor"), 50.0);

	const FString PoolKey = FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Burning));
	A.Pool.Radius = EliteNumber(Enemies, PoolKey, TEXT("pool_radius"), 1.5);
	A.Pool.Warn = EliteNumber(Enemies, PoolKey, TEXT("pool_warn"), 0.3);
	A.Pool.Duration = EliteNumber(Enemies, PoolKey, TEXT("pool_duration"), 3.0);
	A.Pool.Dps = EliteNumber(Enemies, PoolKey, TEXT("pool_dps"), 6.0);
	A.Pool.Tick = EliteNumber(Enemies, PoolKey, TEXT("pool_tick"), 0.5);
	A.Pool.DamageType = Enemies.TextOr(FBSFlatJson::Key(PoolKey, TEXT("damage_type")), TEXT("feu"));

	const FString BurstKey = FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Unstable));
	A.Burst.Radius = EliteNumber(Enemies, BurstKey, TEXT("radius"), 3.5);
	A.Burst.Warn = EliteNumber(Enemies, BurstKey, TEXT("delay"), 0.8);
	A.Burst.Burst = EliteNumber(Enemies, BurstKey, TEXT("damage"), 25.0);
	A.Burst.Knockback = EliteNumber(Enemies, BurstKey, TEXT("knockback"), 8.0);
	A.Burst.DamageType = Enemies.TextOr(FBSFlatJson::Key(BurstKey, TEXT("damage_type")), TEXT("foudre"));

	const FString SwapKey = FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Swapping));
	A.SwapHits = FMath::Max(FMath::RoundToInt(EliteNumber(Enemies, SwapKey, TEXT("hits"), 4.0)), 1);
	A.SwapWindow = EliteNumber(Enemies, SwapKey, TEXT("window"), 2.5);
	A.SwapCooldown = EliteNumber(Enemies, SwapKey, TEXT("cooldown"), 5.0);
	A.SwapRange = EliteNumber(Enemies, SwapKey, TEXT("range"), 10.0);
	const FString EchoKey = FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Echoing));
	A.EchoLength = EliteNumber(Enemies, EchoKey, TEXT("length"), 5.0);
	A.EchoWidth = EliteNumber(Enemies, EchoKey, TEXT("width"), 1.4);
	A.EchoDelay = EliteNumber(Enemies, EchoKey, TEXT("delay"), 0.9);
	A.EchoDamage = EliteNumber(Enemies, EchoKey, TEXT("damage"), 14.0);
	A.EchoKnockback = EliteNumber(Enemies, EchoKey, TEXT("knockback"), 4.0);
	A.EchoDamageType = Enemies.TextOr(FBSFlatJson::Key(EchoKey, TEXT("damage_type")), TEXT("faille"));
	const FString LeechKey = FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Leeching));
	A.LeechShare = FMath::Clamp(EliteNumber(Enemies, LeechKey, TEXT("share"), 0.6), 0.0, 0.95);
	A.LeechRange = EliteNumber(Enemies, LeechKey, TEXT("range"), 4.5);
	A.BraceRange = EliteNumber(Enemies, FBSFlatJson::Key(AffixRoot, FString(BSEliteRules::Bracing)), TEXT("range"), 6.0);

	for (const FString& TypeId : FBSWaveTables::ChildIds(Enemies, TEXT("types")))
	{
		const FString ModsKey = FBSFlatJson::Key(FBSFlatJson::Key(TEXT("types"), TypeId), TEXT("elite_mods"));
		if (!Enemies.HasObject(ModsKey))
		{
			continue;
		}
		FBSEliteTypeMods M;
		M.TypeId = TypeId;
		M.WindupMult = EliteNumber(Enemies, ModsKey, TEXT("windup_mult"), 1.0);
		M.TriggerRangeMult = EliteNumber(Enemies, ModsKey, TEXT("trigger_range_mult"), 1.0);
		M.HitRadiusMult = EliteNumber(Enemies, ModsKey, TEXT("hit_radius_mult"), 1.0);
		M.LungeSpeedMult = EliteNumber(Enemies, ModsKey, TEXT("lunge_speed_mult"), 1.0);
		M.SpeedMult = EliteNumber(Enemies, ModsKey, TEXT("speed_mult"), 1.0);
		M.RadiusMult = EliteNumber(Enemies, ModsKey, TEXT("radius_mult"), 1.0);
		M.LengthMult = EliteNumber(Enemies, ModsKey, TEXT("length_mult"), 1.0);
		M.WidthMult = EliteNumber(Enemies, ModsKey, TEXT("width_mult"), 1.0);
		M.GroundTimeMult = EliteNumber(Enemies, ModsKey, TEXT("ground_time_mult"), 1.0);
		M.BodyScale = EliteNumber(Enemies, ModsKey, TEXT("body_scale"), 0.0);
		M.ZonesBonus = FMath::RoundToInt(EliteNumber(Enemies, ModsKey, TEXT("zones_bonus"), 0.0));
		M.TargetsBonus = FMath::RoundToInt(EliteNumber(Enemies, ModsKey, TEXT("targets_bonus"), 0.0));
		Out.Mods.Add(M);
	}
	return true;
}

FBSEliteTypeMods FBSEliteTables::ModsOf(const FString& TypeId) const
{
	for (const FBSEliteTypeMods& M : Mods)
	{
		if (M.TypeId == TypeId)
		{
			return M;
		}
	}
	FBSEliteTypeMods None;
	None.TypeId = TypeId;
	return None;
}

FBSEliteAffixPair BSEliteRules::ResolveAffixes(const FString& Affix, const FString& Affix2, const FBSEliteAffixes& Known, FBSGameRng* Spawns, const FString& TypeId)
{
	FBSEliteAffixPair Worn;
	if (Known.Has(Affix))
	{
		Worn.First = Affix;
	}
	else if (Spawns != nullptr && Known.Ids.Num() > 0)
	{
		Worn.First = Known.Ids[Spawns->PickIndex(Known.Ids.Num())];
	}
	const FString Asked = Worn.First;
	Worn.First = Known.FitFor(Asked, TypeId, FString());
	if (!Worn.First.IsEmpty() && Affix2 != Asked && Known.Has(Affix2))
	{
		Worn.Second = Known.FitFor(Affix2, TypeId, Worn.First);
	}
	return Worn;
}

FBSEliteBody BSEliteRules::ApplyBody(const FBSEliteBody& Base, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	FBSEliteBody Out;
	Out.Health = Base.Health * T.HealthMult;
	Out.Damage = Base.Damage * T.DamageMult;
	Out.KnockbackResist = FMath::Max(Base.KnockbackResist, T.KnockbackResist);
	Out.Armor = Base.Armor + (Worn.Has(Armored) ? T.Affixes.ArmorBonus : 0.0);
	Out.Speed = Base.Speed * Mods.SpeedMult * (Worn.Has(Fast) ? T.Affixes.FastSpeedMult : 1.0);
	return Out;
}

double BSEliteRules::PrepMult(const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	return Worn.Has(Fast) ? T.Affixes.FastPrepMult : 1.0;
}

void BSEliteRules::Tune(FBSFaucheurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Brain.Windup, Mods.WindupMult * PrepMult(Worn, T));
	EliteScale(Brain.TriggerRange, Mods.TriggerRangeMult);
	EliteScale(Brain.HitRadius, Mods.HitRadiusMult);
	EliteScale(Brain.LungeSpeed, Mods.LungeSpeedMult);
	EliteScale(Brain.StopDistance, T.Scale);
}

void BSEliteRules::Tune(FBSTankTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Brain.Windup, Mods.WindupMult * PrepMult(Worn, T));
	// La portée suit la taille, pas la marge slam_hit_margin (tank.gd)
	EliteScale(Brain.TriggerRange, T.Scale);
	EliteScale(Brain.SlamRange, T.Scale);
}

void BSEliteRules::Tune(FBSPetardTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Brain.Fuse, Mods.WindupMult * PrepMult(Worn, T));
	EliteScale(Brain.Radius, Mods.RadiusMult);
}

void BSEliteRules::Tune(FBSTireurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Brain.Windup, Mods.WindupMult * PrepMult(Worn, T));
}

void BSEliteRules::Tune(FBSFissureurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Brain.Burrow, Mods.WindupMult * PrepMult(Worn, T));
	EliteScale(Brain.ZoneLength, Mods.LengthMult);
	EliteScale(Brain.ZoneWidth, Mods.WidthMult);
	Brain.ZoneCount += Mods.ZonesBonus;
}

void BSEliteRules::Tune(FBSSoigneurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Brain.Windup, Mods.WindupMult * PrepMult(Worn, T));
	EliteScale(Brain.HealRadius, Mods.RadiusMult);
	Brain.MaxTargets += Mods.TargetsBonus;
}

void BSEliteRules::Tune(FBSVolantTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Brain.Windup, Mods.WindupMult * PrepMult(Worn, T));
	EliteScale(Brain.HitRadius, Mods.HitRadiusMult);
	EliteScale(Brain.GroundTime, Mods.GroundTimeMult);
	EliteScale(Brain.CenterOffset, T.BodyScaleOf(Mods)); // volant.gd : center_offset × _visual_scale
}

void BSEliteRules::Tune(FBSArpenteurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	for (FBSBestiaryMove* Move : {&Brain.Trace, &Brain.Point})
	{
		EliteScale(Move->Windup, Mods.WindupMult * PrepMult(Worn, T));
		EliteScale(Move->HalfWidth, Mods.WidthMult);
	}
	Brain.CrossShare = Mods.ZonesBonus > 0 ? 0.7f : 0.f; // son compas referme une croix sur l'esquive
}

void BSEliteRules::Tune(FBSBourdonTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	for (FBSBestiaryMove* Move : {&Brain.Swing, &Brain.Overload})
	{
		EliteScale(Move->Windup, Mods.WindupMult * PrepMult(Worn, T));
		EliteScale(Move->Far, Mods.RadiusMult);
		EliteScale(Move->RangeMax, Mods.RadiusMult);
	}
	EliteScale(Brain.StopDistance, T.Scale);
	Brain.Hits += Mods.TargetsBonus;
}

void BSEliteRules::Tune(FBSGlaneurTuning& Brain, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	for (FBSBestiaryMove* Move : {&Brain.Hook, &Brain.Dump})
	{
		EliteScale(Move->Windup, Mods.WindupMult * PrepMult(Worn, T));
		EliteScale(Move->Far, Mods.WidthMult);
		EliteScale(Move->HalfWidth, Mods.WidthMult);
		EliteScale(Move->RangeMax, Mods.WidthMult);
	}
	EliteScale(Brain.StopDistance, T.Scale);
	EliteScale(Brain.SpillRadius, T.Scale);
}

void BSEliteRules::Tune(FBSLateTuning& Late, const FBSEliteTypeMods& Mods, const FBSEliteAffixPair& Worn, const FBSEliteTables& T)
{
	EliteScale(Late.Windup, Mods.WindupMult * PrepMult(Worn, T));
	EliteScale(Late.HoldS, PrepMult(Worn, T)); // arrêt de l'orbe, annonce des fissures
	switch (Late.Kind)
	{
	case EBSLateKind::LongReap:
		EliteScale(Late.RangeMax, Mods.TriggerRangeMult);
		EliteScale(Late.Far, Mods.TriggerRangeMult);
		EliteScale(Late.Near, T.Scale); // l'abri contre lui grandit avec son corps
		EliteScale(Late.RangeMin, T.Scale); // il ne la lance pas sur un héros déjà à l'abri
		break;
	case EBSLateKind::Recall:
		EliteScale(Late.HalfWidth, T.Scale);
		break;
	case EBSLateKind::FourFuses:
		EliteScale(Late.Far, Mods.RadiusMult);
		break;
	case EBSLateKind::Vise:
	{
		const float Was = Late.HalfWidth;
		EliteScale(Late.Far, Mods.LengthMult);
		EliteScale(Late.HalfWidth, Mods.WidthMult);
		Late.Gap += Late.HalfWidth - Was;
		break;
	}
	case EBSLateKind::Gust:
		EliteScale(Late.Far, Mods.HitRadiusMult);
		break;
	case EBSLateKind::PearlWire:
		EliteScale(Late.Far, Mods.RadiusMult);
		EliteScale(Late.SnapLength, Mods.RadiusMult);
		break;
	default:
		break;
	}
}

FBSAttackZone BSEliteRules::EchoZone(const FBSEliteAffixes& A, const FVector& At, double GroundZ, const FVector& Dir)
{
	return FBSAttackZone::Strip(FVector(At.X, At.Y, GroundZ) - Dir * (A.EchoLength * 50.0), Dir, 0.f, static_cast<float>(A.EchoLength * 100.0),
		static_cast<float>(A.EchoWidth * 50.0));
}

FBSEliteZoneSpec BSEliteRules::AtWave(const FBSEliteZoneSpec& Zone, double WaveDamageScale)
{
	FBSEliteZoneSpec Out = Zone;
	Out.Dps *= WaveDamageScale;
	Out.Burst *= WaveDamageScale;
	return Out;
}

int32 BSEliteRules::Farthest(const TArray<FNear>& Around, double RangeM)
{
	int32 Found = -1;
	for (int32 I = 0; I < Around.Num(); ++I)
	{
		if (Around[I].bFit && Around[I].DistM <= RangeM && (Found == -1 || Around[I].DistM > Around[Found].DistM)) { Found = I; }
	}
	return Found;
}

int32 BSEliteRules::Nearest(const TArray<FNear>& Around, double RangeM)
{
	int32 Found = -1;
	for (int32 I = 0; I < Around.Num(); ++I)
	{
		if (Around[I].bFit && Around[I].DistM <= RangeM && (Found == -1 || Around[I].DistM < Around[Found].DistM)) { Found = I; }
	}
	return Found;
}

bool FBSEliteSwapCount::Hit(const FBSEliteAffixes& T, double Now)
{
	while (Hits.Num() > 0 && Now - Hits[0] > T.SwapWindow)
	{
		Hits.RemoveAt(0);
	}
	if (Now < ReadyAt)
	{
		return false;
	}
	Hits.Add(Now);
	if (Hits.Num() < T.SwapHits)
	{
		return false;
	}
	Hits.Reset();
	ReadyAt = Now + T.SwapCooldown;
	return true;
}

void FBSEliteZoneClock::Begin(const FBSEliteZoneSpec& InSpec)
{
	Spec = InSpec;
	Seconds = 0.0;
	TickLeft = 0.0;
	bDone = false;
}

double FBSEliteZoneClock::Step(double Dt)
{
	if (bDone)
	{
		return 0.0;
	}
	Seconds += Dt;
	if (Seconds < Spec.Warn)
	{
		return 0.0;
	}
	if (Spec.IsBurst())
	{
		bDone = true;
		return Spec.Burst;
	}
	// Premier tic dès la fin de l'alerte, puis tous les Tick s
	double Hurt = 0.0;
	TickLeft -= Dt;
	if (TickLeft <= 0.0)
	{
		TickLeft = Spec.Tick;
		Hurt = Spec.Dps * Spec.Tick;
	}
	bDone = Seconds >= Spec.Warn + Spec.Duration;
	return Hurt;
}

double FBSEliteZoneClock::Progress() const
{
	return Spec.Warn > 0.0 ? FMath::Clamp(Seconds / Spec.Warn, 0.0, 1.0) : 1.0;
}
