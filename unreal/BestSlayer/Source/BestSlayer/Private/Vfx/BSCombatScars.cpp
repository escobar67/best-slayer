#include "Vfx/BSCombatScars.h"

#include "Hero/Common/BSFlatJson.h"
#include "Vfx/BSVfxTypes.h"

namespace BSCombatScarsDetail
{
	/** Écart entre deux sondes du sol, et trace trop courte pour valoir le coup (cm). */
	constexpr float ProbeCm = 30.f;
	constexpr float ShortCm = 60.f;
	/** Même dalle : ni marche, ni pente raide. */
	constexpr double LevelCm = 4.0;
	constexpr double FlatZ = 0.8;
	/** Effacement d'une trace poussée dehors par une plus récente (s). */
	constexpr float LeaveS = 0.45f;
}

void FBSScarConfig::Load(const FBSFlatJson& Json, const FString& Prefix)
{
	*this = FBSScarConfig();
	bEnabled = Json.BoolOr(Prefix + TEXT("enabled"), false);
	Max = Json.IntOr(Prefix + TEXT("max"), Max);
	MaxLow = Json.IntOr(Prefix + TEXT("max_low"), MaxLow);
	HoldS = Json.NumberOr(Prefix + TEXT("hold_s"), HoldS);
	FadeS = Json.NumberOr(Prefix + TEXT("fade_s"), FadeS);
	Fresh = Json.NumberOr(Prefix + TEXT("fresh"), Fresh);
	Deep = Json.NumberOr(Prefix + TEXT("deep"), Deep);
	const float M = BSVfxMath::CmPerM;
	for (const FString& Id : Json.Texts(Prefix + TEXT("ids")))
	{
		const FString Head = Prefix + Id + TEXT(".");
		const auto Num = [&](const TCHAR* Key, float Default) { return Json.NumberOr(Head + Key, Default); };
		FBSScarKind& K = Kinds.AddDefaulted_GetRef();
		K.Id = Id;
		K.LengthCm = Num(TEXT("length"), 2.f) * M;
		K.LengthMult = Num(TEXT("length_mult"), 1.f);
		K.CutCm = Num(TEXT("cut_w"), 0.08f) * M;
		K.Char = Num(TEXT("char"), K.Char);
		K.Opacity = FMath::Clamp(Num(TEXT("opacity"), K.Opacity), 0.f, 1.f);
		K.OpenS = Num(TEXT("open_s"), K.OpenS);
		K.ShiftCm = Num(TEXT("shift"), 0.f) * M;
		K.TurnDeg = Num(TEXT("turn"), 0.f);
		K.ApartCm = Num(TEXT("apart"), 0.f) * M;
		K.ConvergeDeg = Num(TEXT("converge_deg"), 0.f);
	}
}

const FBSScarKind* FBSScarConfig::Find(const FString& Id) const
{
	return Kinds.FindByPredicate([&Id](const FBSScarKind& K) { return K.Id == Id; });
}

int32 FBSCombatScars::Cut(const FString& Kind, const FVector& Start, const FVector& Dir, float LengthCm, int32 Cap, const FFloor& Floor)
{
	const FBSScarKind* K = Config.bEnabled ? Config.Find(Kind) : nullptr;
	const FVector Along = Dir.GetSafeNormal2D();
	if (K == nullptr || Cap <= 0 || Along.IsNearlyZero())
	{
		return 0;
	}
	const FVector Right = BSVfxMath::Yaw(Along, 90.f);
	const float Long = (LengthCm > 0.f ? LengthCm : K->LengthCm) * K->LengthMult;
	if (K->ApartCm > 0.f)
	{
		int32 Laid = 0;
		for (const float Hand : {-1.f, 1.f})
		{
			Laid += Lay(*K, Start + Right * static_cast<double>(K->ApartCm * Hand), BSVfxMath::Yaw(Along, -Hand * K->ConvergeDeg), Long, Cap, Floor) ? 1 : 0;
		}
		return Laid;
	}
	// Sur place, deux combos de suite ne repassent jamais dans la même fente
	const float Hand = Count % 2 == 0 ? 1.f : -1.f;
	const bool bWide = Count / 2 % 2 == 1; // la deuxième paire s'ouvre à côté de la première, presque droite : ni fourche, ni étoile
	const float Off = K->ShiftCm * ((bWide ? 1.9f : 0.8f) + 0.25f * BSVfxMath::Hash(Count, 1)), Turn = K->TurnDeg * ((bWide ? 0.9f : 0.75f) + 0.3f * BSVfxMath::Hash(Count, 2));
	const FVector From = Start + Right * static_cast<double>(Off * Hand) + Along * static_cast<double>(40.f * BSVfxMath::Hash(Count, 3));
	return Lay(*K, From, BSVfxMath::Yaw(Along, Hand * Turn), Long, Cap, Floor) ? 1 : 0;
}

bool FBSCombatScars::Lay(const FBSScarKind& K, const FVector& Start, const FVector& Along, float LengthCm, int32 Cap, const FFloor& Floor)
{
	using namespace BSCombatScarsDetail;
	const int32 Parts = FMath::Max(4, FMath::CeilToInt(LengthCm / ProbeCm));
	struct FProbe { FVector At = FVector::ZeroVector, Normal = FVector::ZeroVector; bool bOk = false; };
	TArray<FProbe> Probes;
	for (int32 I = 0; I <= Parts; ++I)
	{
		FProbe& P = Probes.AddDefaulted_GetRef();
		P.bOk = Floor(Start + Along * static_cast<double>(LengthCm * static_cast<float>(I) / static_cast<float>(Parts)), P.At, P.Normal) && P.Normal.Z >= FlatZ;
	}
	// Morceau de dalle d'un seul tenant autour du milieu du trait, sinon autour de son départ
	const int32 Mid = Probes[Parts / 2].bOk ? Parts / 2 : 0;
	const FProbe& Base = Probes[Mid];
	if (!Base.bOk)
	{
		return false;
	}
	const auto Level = [&](int32 I) { return Probes[I].bOk && FMath::Abs(FVector::DotProduct(Probes[I].At - Base.At, Base.Normal)) < LevelCm; };
	int32 From = Mid, To = Mid;
	while (From > 0 && Level(From - 1)) { --From; }
	while (To < Parts && Level(To + 1)) { ++To; }
	FBSScar Scar;
	Scar.Start = Probes[From].At;
	Scar.LengthCm = static_cast<float>((Probes[To].At - Probes[From].At).Size());
	if (To == From || Scar.LengthCm < FMath::Min(ShortCm, LengthCm * 0.9f))
	{
		return false;
	}
	Scar.Up = Base.Normal;
	Scar.Along = (Probes[To].At - Probes[From].At).GetSafeNormal();
	Scar.CutCm = K.CutCm * (0.82f + 0.36f * BSVfxMath::Hash(Count, 4)); // jamais deux fois la même entaille
	Scar.Char = K.Char;
	Scar.Opacity = K.Opacity;
	Scar.OpenS = K.OpenS;
	Scar.HoldS = Config.HoldS;
	Scar.FadeS = Config.FadeS;
	Scar.Id = ++Count;
	Scar.Seed = static_cast<float>(Count % 97) * 1.73f;
	// La plus vieille est la première : elle s'efface vite, sans jamais disparaître d'un coup
	int32 Kept = 0;
	for (const FBSScar& S : Scars) { Kept += S.bLeaving ? 0 : 1; }
	for (int32 I = 0; I < Scars.Num() && Kept >= Cap; ++I)
	{
		FBSScar& S = Scars[I];
		if (S.bLeaving) { continue; }
		S.Opacity = S.Now();
		S.HoldS = 0.f;
		S.FadeS = LeaveS;
		S.Age = FMath::Max(S.Age, S.OpenS);
		S.OpenS = S.Age;
		S.bLeaving = true;
		--Kept;
	}
	while (Scars.Num() >= Cap + Leaving) { Scars.RemoveAt(0); }
	Scars.Add(Scar);
	return true;
}

void FBSCombatScars::Step(float Dt)
{
	for (int32 I = Scars.Num() - 1; I >= 0; --I)
	{
		FBSScar& S = Scars[I];
		S.Age += Dt;
		if (S.Age > S.OpenS + S.HoldS + S.FadeS) { Scars.RemoveAt(I); }
	}
}
