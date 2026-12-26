#include "Match/BSArenaShift.h"

#include "Hero/Common/BSFlatJson.h"

#include <cmath>

namespace
{
	constexpr double ShiftTau = 6.283185307179586;
	/** En dessous (s), l'écart d'horloge avec l'hôte ne se voit pas ; au-dessus du second, l'invité se recale d'un coup. */
	constexpr double ShiftDriftS = 0.03, ShiftJumpS = 1.2;
	/** Rattrapage : l'horloge de l'invité va au plus un quart plus vite ou plus lentement, donc jamais en arrière. */
	constexpr double ShiftCatchUp = 0.25;
	/** Rotations essayées pour poser un piège, et distances au centre (parts de ring_m). */
	constexpr int32 ShiftTurns = 48;
	constexpr double ShiftRings[] = { 1.0, 1.16, 0.86, 1.32, 1.5, 1.7 };
	/** Au plus d'éléments dans un piège reçu d'un hôte. */
	constexpr int32 ShiftMostSpots = 8;
	/** Place gardée libre autour d'un événement en cours (m). */
	constexpr double ShiftBusyM = 2.0;

	EBSArenaTrap ShiftKind(const FString& Name)
	{
		if (Name == FString(TEXT("marteaux"))) { return EBSArenaTrap::Hammers; }
		if (Name == FString(TEXT("fosses"))) { return EBSArenaTrap::Pits; }
		return Name == FString(TEXT("pylones")) ? EBSArenaTrap::Pylons : EBSArenaTrap::None;
	}

	FVector2D ShiftPolar(double Angle, double Radius) { return FVector2D(std::cos(Angle) * Radius, std::sin(Angle) * Radius); }

	/** Part de 0 à 1 tirée de la graine (splitmix64) : aucune suite du jeu n'est consommée. */
	double ShiftDraw(uint64 Seed, uint64 Salt)
	{
		uint64 X = Seed + 0x9E3779B97F4A7C15ull * (Salt + 1ull);
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return static_cast<double>((X ^ (X >> 31)) >> 11) / 9007199254740992.0;
	}

	int32 ShiftDeci(double V) { return static_cast<int32>(std::floor(V * 10.0 + 0.5)); }

	/** Lit un entier signé à At, puis avance ; faux s'il n'y en a pas ou s'il est démesuré. */
	bool ShiftInt(const FString& Text, int32& At, int32& Out)
	{
		const TCHAR* Chars = *Text;
		const bool bMinus = At < Text.Len() && Chars[At] == TEXT('-');
		At += bMinus ? 1 : 0;
		int32 Digits = 0;
		Out = 0;
		while (At < Text.Len() && Chars[At] >= TEXT('0') && Chars[At] <= TEXT('9') && Digits < 6)
		{
			Out = Out * 10 + static_cast<int32>(Chars[At] - TEXT('0'));
			++At;
			++Digits;
		}
		Out = bMinus ? -Out : Out;
		return Digits > 0;
	}

	bool ShiftSkip(const FString& Text, int32& At, TCHAR Wanted)
	{
		const bool bThere = At < Text.Len() && (*Text)[At] == Wanted;
		At += bThere ? 1 : 0;
		return bThere;
	}
}

bool FBSTrapStrike::Hits(const FVector2D& Point, double BodyM) const
{
	const FVector2D Way = To - From;
	const double Long = Way.SizeSquared();
	const double T = Long > 1.e-6 ? FMath::Clamp(FVector2D::DotProduct(Point - From, Way) / Long, 0.0, 1.0) : 0.0;
	return FVector2D::Distance(Point, From + Way * T) <= RadiusM + BodyM;
}

void FBSTrapCatch::Note(const FVector& At)
{
	Sum = Sum + At;
	++Count;
}

bool FBSTrapCatch::Step(double Dt, double EveryS, FVector& OutAt, int32& OutCount)
{
	Wait = FMath::Max(Wait - Dt, 0.0);
	if (Count == 0 || Wait > 0.0)
	{
		return false;
	}
	OutAt = Sum * (1.0 / Count);
	OutCount = Count;
	Sum = FVector(0.0, 0.0, 0.0);
	Count = 0;
	Wait = EveryS;
	return true;
}

FBSTrapMark FBSTrapMark::Of(const FBSTrapStrike& Strike, double BodyM)
{
	FBSTrapMark M;
	const FVector2D Way = Strike.To - Strike.From;
	const double Long = Way.Size();
	M.Middle = (Strike.From + Strike.To) * 0.5;
	M.AlongM = M.AcrossM = Strike.RadiusM + BodyM;
	if (Long > 0.001)
	{
		M.bLane = true;
		M.Dir = Way * (1.0 / Long);
		M.AlongM += Long * 0.5;
	}
	return M;
}

// --- Réglages ---------------------------------------------------------------------------------------------------------

bool FBSArenaShift::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors, const FString& Place)
{
	*this = FBSArenaShift();
	if (!Json.BoolOr(TEXT("on"), false))
	{
		return false;
	}
	const FBSFlatReader Read(Json, TEXT("arena_mue.json"), OutErrors);
	const int32 Before = OutErrors.Num();
	DelayS = Read.Num(TEXT("delay_s"));
	FormS = FMath::Max(static_cast<double>(Read.Num(TEXT("form_s"))), 0.1);
	PushCreditS = Read.Num(TEXT("push_credit_s"));
	BossFightMax = Json.NumberOr(TEXT("boss_fight_max"), 0.f);
	ChaseCredit = Json.NumberOr(TEXT("chase_credit"), 0.f);
	PushedMult = Json.NumberOr(TEXT("pushed_mult"), 1.f);
	PushedElites = Json.NumberOr(TEXT("pushed_mult_elites"), 1.f);
	GapM = Read.Num(TEXT("gap_m"));
	CenterM = Read.Num(TEXT("center_m"));
	for (const TCHAR* Boss : { TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("astrarique"), TEXT("grand_recycleur") })
	{
		const FString Root = FString(TEXT("traps.")) + Boss;
		if (!Json.HasObject(Root))
		{
			continue;
		}
		const auto Num = [&Read, &Root](const TCHAR* Field) { return Read.Num(FBSFlatJson::Key(Root, FString(Field))); };
		FBSTrapTuning T;
		T.Boss = Boss;
		T.Kind = ShiftKind(Json.TextOr(FBSFlatJson::Key(Root, FString(TEXT("kind"))), FString()));
		T.Title = Json.TextOr(FBSFlatJson::Key(Root, FString(TEXT("title"))), FString());
		T.Line = Json.TextOr(FBSFlatJson::Key(Root, FString(TEXT("line"))), FString());
		T.Count = Read.Int(FBSFlatJson::Key(Root, FString(TEXT("count"))));
		T.RingM = Num(TEXT("ring_m"));
		T.FootM = Num(TEXT("foot_m"));
		T.ClearM = Num(TEXT("clear_m"));
		T.RadiusM = Num(TEXT("radius_m"));
		T.RestS = Num(TEXT("rest_s"));
		T.WarnS = Num(TEXT("warn_s"));
		T.LiveS = Num(TEXT("live_s"));
		T.Foes = Num(TEXT("foes"));
		T.Elites = Num(TEXT("elites"));
		T.Bosses = Num(TEXT("bosses"));
		T.Heroes = Num(TEXT("heroes"));
		T.PushMS = Num(TEXT("push_ms"));
		T.StunS = Num(TEXT("stun_s"));
		if (T.Kind == EBSArenaTrap::Hammers)
		{
			T.ArmM = Num(TEXT("arm_m"));
			T.TurnRad = static_cast<double>(Num(TEXT("turn_deg"))) * ShiftTau / 360.0;
		}
		else
		{
			T.TickS = Num(TEXT("tick_s"));
		}
		if (T.Kind == EBSArenaTrap::None || T.Count <= 0 || T.Count > ShiftMostSpots || T.LiveS <= 0.0 || T.TickS <= 0.0)
		{
			OutErrors.Add(FString(TEXT("arena_mue.json > ")) + Root + TEXT(" : piège inconnu, vide ou sans durée"));
			continue;
		}
		Tunings.Add(T);
	}
	if (Json.HasObject(TEXT("look")))
	{
		Look.Mark = Json.TextOr(TEXT("look.mark"), FString());
		Look.Glow = Read.Num(TEXT("look.glow"));
		Look.RestShare = Read.Num(TEXT("look.rest_share"));
		Look.BreakShare = Read.Num(TEXT("look.break_share"));
		Look.RiseShake = Read.Num(TEXT("look.rise_shake"));
		Look.HammerShake = Read.Num(TEXT("look.hammer_shake"));
		Look.HammerFeltM = Read.Num(TEXT("look.hammer_felt_m"));
		Look.CrackleS = Read.Num(TEXT("look.crackle_s"));
		Look.CatchS = Json.NumberOr(TEXT("look.catch_s"), 0.3f);
		const FString Here = FString(TEXT("look.places.")) + Place;
		Look.RestShare = Json.NumberOr(Here + TEXT(".rest_share"), Look.RestShare);
		Look.Glow = Json.NumberOr(Here + TEXT(".glow"), Look.Glow);
	}
	bOn = OutErrors.Num() == Before && Tunings.Num() > 0;
	return bOn;
}

const FBSTrapTuning* FBSArenaShift::TuningOf(const FString& Boss) const
{
	for (const FBSTrapTuning& T : Tunings)
	{
		if (T.Boss == Boss) { return &T; }
	}
	return nullptr;
}

const FBSTrapTuning* FBSArenaShift::TuningOf(EBSArenaTrap Kind) const
{
	for (const FBSTrapTuning& T : Tunings)
	{
		if (T.Kind == Kind) { return &T; }
	}
	return nullptr;
}

// --- Pose -------------------------------------------------------------------------------------------------------------

bool FBSArenaShift::Fits(const FBSTrapTuning& T, const FVector2D& At, const FFree& Free, const TArray<FVector2D>& Busy) const
{
	if (At.Size() < CenterM + T.FootM)
	{
		return false; // le centre reste dégagé
	}
	for (const FBSTrapSet& Set : Sets)
	{
		const FBSTrapTuning* Other = TuningOf(Set.Kind);
		for (const FVector2D& Spot : Set.Spots)
		{
			if (FVector2D::Distance(At, Spot) < T.ClearM + (Other ? Other->ClearM : 0.0) + GapM) { return false; }
		}
	}
	for (const FVector2D& Spot : Busy)
	{
		if (FVector2D::Distance(At, Spot) < FMath::Max(T.ClearM, T.ArmM + T.RadiusM) + ShiftBusyM) { return false; }
	}
	if (!Free(At))
	{
		return false;
	}
	for (int32 I = 0; I < 8; ++I)
	{
		if (!Free(At + ShiftPolar(ShiftTau * I / 8.0, T.FootM))) { return false; }
	}
	return true;
}

bool FBSArenaShift::Add(const FString& Boss, uint64 Seed, const FFree& Free, const TArray<FVector2D>& Busy, bool bFormed)
{
	const FBSTrapTuning* T = bOn ? TuningOf(Boss) : nullptr;
	if (!T || Has(T->Kind))
	{
		return false;
	}
	const uint64 Salt = static_cast<uint64>(T->Kind) * 16ull;
	const double First = ShiftDraw(Seed, Salt) * ShiftTau;
	const double Slice = ShiftTau / static_cast<double>(T->Count);
	TArray<FVector2D> Best;
	for (const double Share : ShiftRings)
	{
		for (int32 Try = 0; Try < ShiftTurns && Best.Num() < T->Count; ++Try)
		{
			// Le motif entier tourne : ses éléments gardent leur écart régulier
			TArray<FVector2D> Here;
			for (int32 I = 0; I < T->Count; ++I)
			{
				const FVector2D At = ShiftPolar(First + Slice * (static_cast<double>(Try) / ShiftTurns + I), T->RingM * Share);
				if (Fits(*T, At, Free, Busy)) { Here.Add(At); }
			}
			if (Here.Num() > Best.Num()) { Best = Here; }
		}
	}
	// Décor ou pièges en travers : ce qui manque se pose un par un, là où il reste de la place
	for (const double Share : ShiftRings)
	{
		for (int32 Try = 0; Try < ShiftTurns && Best.Num() < T->Count; ++Try)
		{
			const FVector2D At = ShiftPolar(First + ShiftTau * Try / ShiftTurns, T->RingM * Share);
			bool bApart = true;
			for (const FVector2D& Spot : Best) { bApart = bApart && FVector2D::Distance(At, Spot) >= T->ClearM * 2.0 + GapM; }
			if (bApart && Fits(*T, At, Free, Busy)) { Best.Add(At); }
		}
	}
	if (Best.Num() < (T->Kind == EBSArenaTrap::Pylons ? 2 : 1))
	{
		return false; // un pylône seul n'a personne à qui passer la foudre
	}
	FBSTrapSet Set;
	Set.Kind = T->Kind;
	for (int32 I = 0; I < Best.Num(); ++I)
	{
		// Au dixième de mètre, comme sur le réseau : l'hôte et ses invités ont exactement les mêmes places
		Set.Spots.Add(FVector2D(ShiftDeci(Best[I].X) / 10.0, ShiftDeci(Best[I].Y) / 10.0));
		// Le premier coup part vers le centre ou le long de l'anneau, là où l'on se bat
		const double Inward = std::atan2(-Best[I].Y, -Best[I].X);
		Set.Aims.Add(ShiftDeci(Inward + ShiftTau * 0.25 * std::floor(ShiftDraw(Seed, Salt + 1ull + static_cast<uint64>(I)) * 4.0)) / 10.0);
	}
	Set.Age = bFormed ? FormS : 0.0;
	Sets.Add(Set);
	return true;
}

bool FBSArenaShift::Has(EBSArenaTrap Kind) const
{
	for (const FBSTrapSet& Set : Sets)
	{
		if (Set.Kind == Kind) { return true; }
	}
	return false;
}

float FBSArenaShift::FormK(const FBSTrapSet& Set) const
{
	return static_cast<float>(FMath::Clamp(Set.Age / FormS, 0.0, 1.0));
}

bool FBSArenaShift::IsForming() const
{
	for (const FBSTrapSet& Set : Sets)
	{
		if (!IsFormed(Set)) { return true; }
	}
	return false;
}

// --- Cycle ------------------------------------------------------------------------------------------------------------

void FBSArenaShift::SetAwake(bool bInAwake)
{
	if (bInAwake && !bAwake) { Clock = Lag = 0.0; }
	bAwake = bInAwake;
}

int32 FBSArenaShift::UnitsOf(const FBSTrapSet& Set) const
{
	const int32 Num = Set.Spots.Num();
	if (Set.Kind != EBSArenaTrap::Pylons) { return Num; }
	return Num < 3 ? Num - 1 : Num; // deux pylônes n'ont qu'un côté
}

double FBSArenaShift::OffsetOf(const FBSTrapTuning& T, const FBSTrapSet& Set, int32 Unit) const
{
	const int32 Units = FMath::Max(UnitsOf(Set), 1);
	// Marteaux et fosses se suivent dans un même cycle ; la foudre finit un côté avant de passer au suivant
	return Set.Kind == EBSArenaTrap::Pylons ? T.PeriodS() * Unit : T.PeriodS() * Unit / Units;
}

FBSTrapBeat FBSArenaShift::BeatOf(const FBSTrapSet& Set, int32 Unit) const
{
	FBSTrapBeat Beat;
	const FBSTrapTuning* T = TuningOf(Set.Kind);
	if (!T || !bAwake || !IsFormed(Set))
	{
		return Beat;
	}
	const double Period = T->PeriodS() * (Set.Kind == EBSArenaTrap::Pylons ? UnitsOf(Set) : 1);
	const double Since = Clock - OffsetOf(*T, Set, Unit);
	if (Since < 0.0)
	{
		return Beat;
	}
	Beat.Turn = static_cast<int32>(std::floor(Since / Period));
	const double At = Since - Period * Beat.Turn;
	if (At < T->RestS)
	{
		Beat.K = static_cast<float>(At / T->RestS);
	}
	else if (At < T->RestS + T->WarnS)
	{
		Beat.Phase = EBSTrapPhase::Warn;
		Beat.K = static_cast<float>((At - T->RestS) / T->WarnS);
	}
	else if (At < T->PeriodS())
	{
		Beat.Phase = EBSTrapPhase::Live;
		Beat.K = static_cast<float>((At - T->RestS - T->WarnS) / T->LiveS);
	}
	else
	{
		++Beat.Turn; // la foudre est ailleurs : ce côté attend son prochain tour
	}
	return Beat;
}

double FBSArenaShift::AimOf(const FBSTrapSet& Set, int32 Unit) const
{
	const FBSTrapTuning* T = TuningOf(Set.Kind);
	if (!T || Unit < 0 || Unit >= Set.Aims.Num())
	{
		return 0.0;
	}
	const FBSTrapBeat Beat = BeatOf(Set, Unit);
	double Turn = Beat.Turn;
	if (Beat.Phase == EBSTrapPhase::Rest && Beat.Turn > 0)
	{
		const double K = FMath::Clamp(static_cast<double>(Beat.K) * 2.0, 0.0, 1.0);
		Turn += K * K * (3.0 - 2.0 * K) - 1.0;
	}
	return Set.Aims[Unit] + T->TurnRad * Turn;
}

FBSTrapStrike FBSArenaShift::StrikeOf(const FBSTrapSet& Set, int32 Unit, int32 Turn) const
{
	FBSTrapStrike S;
	const FBSTrapTuning* T = TuningOf(Set.Kind);
	if (!T || Unit < 0 || Unit >= UnitsOf(Set))
	{
		return S;
	}
	S.Kind = Set.Kind;
	S.Unit = Unit;
	S.Turn = Turn;
	S.RadiusM = T->RadiusM;
	S.From = S.To = Set.Spots[Unit];
	if (Set.Kind == EBSArenaTrap::Hammers)
	{
		S.From = S.To = Set.Spots[Unit] + ShiftPolar(Set.Aims[Unit] + T->TurnRad * Turn, T->ArmM);
	}
	else if (Set.Kind == EBSArenaTrap::Pylons)
	{
		S.To = Set.Spots[(Unit + 1) % Set.Spots.Num()];
	}
	else
	{
		S.Part = 1.0 / FMath::Max(std::ceil(T->LiveS / T->TickS - 1.e-6), 1.0);
	}
	return S;
}

void FBSArenaShift::Step(double Dt, TArray<FBSTrapStrike>& Out)
{
	const double Was = Clock;
	for (FBSTrapSet& Set : Sets)
	{
		Set.Age = FMath::Min(Set.Age + Dt, 1.e6);
	}
	if (!bAwake)
	{
		return;
	}
	const double Catch = FMath::Clamp(Lag, -Dt * ShiftCatchUp, Dt * ShiftCatchUp);
	Lag -= Catch;
	Clock += Dt + Catch;
	for (int32 At = 0; At < Sets.Num(); ++At)
	{
		const FBSTrapSet& Set = Sets[At];
		const FBSTrapTuning* T = TuningOf(Set.Kind);
		if (!T || Set.Age - Dt < FormS)
		{
			continue;
		}
		const auto Strike = [this, &Set, &Out, At](int32 Unit, int32 Turn)
		{
			FBSTrapStrike S = StrikeOf(Set, Unit, Turn);
			S.Set = At;
			Out.Add(S);
		};
		const int32 Units = UnitsOf(Set);
		for (int32 Unit = 0; Unit < Units; ++Unit)
		{
			// Le premier coup de chaque cycle tombe à la fin de l'annonce, puis la foudre et l'acide mordent à chaque tick
			const double Period = T->PeriodS() * (Set.Kind == EBSArenaTrap::Pylons ? Units : 1);
			const double First = OffsetOf(*T, Set, Unit) + T->RestS + T->WarnS;
			if (Clock < First)
			{
				continue;
			}
			if (Set.Kind == EBSArenaTrap::Hammers)
			{
				const int32 Now = static_cast<int32>(std::floor((Clock - First) / Period));
				const int32 Then = Was < First ? -1 : static_cast<int32>(std::floor((Was - First) / Period));
				if (Now > Then) { Strike(Unit, Now); }
				continue;
			}
			const int32 Turn = static_cast<int32>(std::floor((Clock - First) / Period));
			const double Into = Clock - First - Period * Turn;
			const double IntoWas = Was - First - Period * Turn;
			if (Into >= T->LiveS)
			{
				continue;
			}
			const int32 Tick = static_cast<int32>(std::floor(Into / T->TickS));
			const int32 TickWas = IntoWas < 0.0 ? -1 : static_cast<int32>(std::floor(IntoWas / T->TickS));
			if (Tick > TickWas) { Strike(Unit, Turn); }
		}
	}
}

bool FBSArenaShift::Covers(const FVector2D& Point) const
{
	for (const FBSTrapSet& Set : Sets)
	{
		const FBSTrapTuning* T = TuningOf(Set.Kind);
		for (const FVector2D& Spot : Set.Spots)
		{
			if (T && FVector2D::Distance(Point, Spot) < T->FootM + GapM) { return true; }
		}
	}
	return false;
}

bool FBSArenaShift::Reaches(const FVector2D& Point, double MarginM) const
{
	for (const FBSTrapSet& Set : Sets)
	{
		const FBSTrapTuning* T = TuningOf(Set.Kind);
		for (int32 Unit = 0; T && Unit < Set.Spots.Num(); ++Unit)
		{
			// Un marteau finit par frapper tout autour de lui ; les autres frappent toujours au même endroit
			if (FVector2D::Distance(Point, Set.Spots[Unit]) < FMath::Max(T->FootM, T->ArmM + T->RadiusM) + MarginM) { return true; }
			if (Unit < UnitsOf(Set) && Set.Kind != EBSArenaTrap::Hammers && StrikeOf(Set, Unit, 0).Hits(Point, MarginM)) { return true; }
		}
	}
	return false;
}

FVector2D FBSArenaShift::Clear(const FVector2D& Point, double BodyM) const
{
	const auto Fits = [this, BodyM](const FVector2D& At)
	{
		for (const FBSTrapSet& Set : Sets)
		{
			const FBSTrapTuning* T = TuningOf(Set.Kind);
			if (!T || Set.Kind == EBSArenaTrap::Pits) { continue; }
			for (const FVector2D& Spot : Set.Spots)
			{
				if (FVector2D::Distance(At, Spot) < T->FootM + BodyM) { return false; }
			}
		}
		return true;
	};
	if (Fits(Point))
	{
		return Point;
	}
	// De proche en proche, en commençant du côté du centre : jamais poussé hors de l'arène s'il y a aussi bien dedans
	const double Inward = Point.Size() > 0.01 ? std::atan2(-Point.Y, -Point.X) : 0.0;
	for (int32 Ring = 1; Ring <= 48; ++Ring)
	{
		for (int32 I = 0; I < 24; ++I)
		{
			const double Side = (I % 2 == 0 ? 1.0 : -1.0) * ((I + 1) / 2);
			const FVector2D At = Point + ShiftPolar(Inward + ShiftTau * Side / 24.0, 0.2 * Ring);
			if (Fits(At)) { return At; }
		}
	}
	return Point;
}

float FBSArenaShift::DamageOf(const FBSTrapStrike& Strike, EBSTrapVictim Who, float MaxHealth, bool bPushed) const
{
	const FBSTrapTuning* T = TuningOf(Strike.Kind);
	if (!T)
	{
		return 0.f;
	}
	const float Share = Who == EBSTrapVictim::Foe ? T->Foes : Who == EBSTrapVictim::Elite ? T->Elites : Who == EBSTrapVictim::Boss ? T->Bosses : T->Heroes;
	const float Gain = !bPushed ? 1.f : Who == EBSTrapVictim::Foe ? PushedMult : Who == EBSTrapVictim::Elite ? PushedElites : 1.f;
	return Share * Gain * MaxHealth * static_cast<float>(Strike.Part);
}

float FBSArenaShift::BossRoom(float Hurt, float MaxHealth, float Taken) const
{
	return BossFightMax > 0.f ? FMath::Clamp(BossFightMax * MaxHealth - Taken, 0.f, Hurt) : Hurt;
}

bool FBSArenaShift::CreditsChase(uint32 Hero)
{
	FChase* Mine = nullptr;
	for (FChase& C : Chases) { if (C.Hero == Hero) { Mine = &C; } }
	if (!Mine)
	{
		Mine = &Chases.AddDefaulted_GetRef();
		Mine->Hero = Hero;
	}
	// À tour de rôle, sans tirage : à 0,5, un ennemi sur deux
	Mine->Due += ChaseCredit;
	if (Mine->Due < 1.f - 1.e-4f) { return false; }
	Mine->Due -= 1.f;
	return true;
}

// --- Réseau -----------------------------------------------------------------------------------------------------------

FString FBSArenaShift::Pack() const
{
	// « 1:28:105,-3,31;… | 2:… » : genre, âge puis x, y et sens de chaque élément, en dixièmes
	FString Out;
	for (const FBSTrapSet& Set : Sets)
	{
		if (!Out.IsEmpty()) { Out += TEXT("|"); }
		Out += FString::FromInt(static_cast<int32>(Set.Kind)) + TEXT(":") + FString::FromInt(ShiftDeci(FMath::Min(Set.Age, 99.0))) + TEXT(":");
		for (int32 I = 0; I < Set.Spots.Num(); ++I)
		{
			if (I > 0) { Out += TEXT(";"); }
			Out += FString::FromInt(ShiftDeci(Set.Spots[I].X)) + TEXT(",") + FString::FromInt(ShiftDeci(Set.Spots[I].Y)) + TEXT(",")
				+ FString::FromInt(ShiftDeci(Set.Aims[I]));
		}
	}
	return Out;
}

bool FBSArenaShift::Unpack(const FString& Text)
{
	TArray<FBSTrapSet> Read;
	int32 At = 0;
	while (At < Text.Len())
	{
		FBSTrapSet Set;
		int32 Kind = 0;
		int32 Age = 0;
		if ((Read.Num() > 0 && !ShiftSkip(Text, At, TEXT('|'))) || !ShiftInt(Text, At, Kind) || Kind < 1 || Kind > 3 || !ShiftSkip(Text, At, TEXT(':'))
			|| !ShiftInt(Text, At, Age) || Age < 0 || !ShiftSkip(Text, At, TEXT(':')))
		{
			return false;
		}
		Set.Kind = static_cast<EBSArenaTrap>(Kind);
		Set.Age = Age / 10.0;
		do
		{
			int32 X = 0, Y = 0, Aim = 0;
			if (!ShiftInt(Text, At, X) || !ShiftSkip(Text, At, TEXT(',')) || !ShiftInt(Text, At, Y) || !ShiftSkip(Text, At, TEXT(',')) || !ShiftInt(Text, At, Aim)
				|| FMath::Abs(X) > 1000 || FMath::Abs(Y) > 1000 || Set.Spots.Num() >= ShiftMostSpots)
			{
				return false;
			}
			Set.Spots.Add(FVector2D(X / 10.0, Y / 10.0));
			Set.Aims.Add(Aim / 10.0);
		}
		while (ShiftSkip(Text, At, TEXT(';')));
		for (const FBSTrapSet& Other : Read)
		{
			if (Other.Kind == Set.Kind) { return false; }
		}
		if (Set.Kind == EBSArenaTrap::Pylons && Set.Spots.Num() < 2) { return false; }
		for (const FBSTrapSet& Known : Sets)
		{
			if (Known.Kind == Set.Kind) { Set.Age = FMath::Max(Known.Age, Set.Age); }
		}
		Read.Add(Set);
	}
	Sets = Read;
	return true;
}

bool FBSArenaShift::Restore(const FString& Text)
{
	FBSArenaShift Try = *this;
	if (!bOn || Text.IsEmpty() || !Try.Unpack(Text))
	{
		return false;
	}
	for (FBSTrapSet& Set : Try.Sets)
	{
		if (!TuningOf(Set.Kind)) { return false; }
		Set.Age = FormS;
	}
	Sets = Try.Sets;
	return true;
}

void FBSArenaShift::Follow(bool bInAwake, double HostClock)
{
	const bool bWoke = bInAwake && !bAwake;
	SetAwake(bInAwake);
	if (!bAwake)
	{
		return;
	}
	Lag = FMath::Max(HostClock, 0.0) - Clock;
	if (bWoke || FMath::Abs(Lag) > ShiftJumpS)
	{
		Clock += Lag;
		Lag = 0.0;
	}
	else if (FMath::Abs(Lag) < ShiftDriftS) { Lag = 0.0; }
}
