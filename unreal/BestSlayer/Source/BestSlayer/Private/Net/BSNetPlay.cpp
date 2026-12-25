#include "Net/BSNetPlay.h"

#include "Net/BSNetCode.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetHandshake.h"

namespace BSNetPlayImpl
{
	/** Nombre positif « 12 » ou « 12.5 » ; négatif si le texte n'en est pas un. */
	double Positive(const FString& Text)
	{
		double Value = 0.0;
		double Unit = 0.0;
		const TCHAR* P = *Text;
		if (*P == 0) { return -1.0; }
		for (; *P != 0; ++P)
		{
			if (*P == '.' && Unit == 0.0) { Unit = 0.1; continue; }
			if (*P < '0' || *P > '9' || Value > 1.0e7) { return -1.0; }
			const double Digit = static_cast<double>(*P - '0');
			if (Unit > 0.0) { Value += Digit * Unit; Unit *= 0.1; }
			else { Value = Value * 10.0 + Digit; }
		}
		return Value;
	}

	int32 FindColon(const FString& Text)
	{
		const TCHAR* P = *Text;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			if (P[I] == ':') { return I; }
		}
		return -1;
	}
}

int32 FBSNetTickClock::Advance(double DeltaS)
{
	constexpr double Step = 1.0 / static_cast<double>(FBSNetConfig::TickHz);
	// Une marge infime : 1/60 s ajoutée soixante fois doit donner soixante ticks
	constexpr double Slack = 1.0e-9;
	DebtS = FMath::Min(DebtS + FMath::Max(DeltaS, 0.0), MaxDebtS);
	int32 Ticks = 0;
	while (DebtS + Slack >= Step)
	{
		DebtS -= Step;
		++Ticks;
	}
	DebtS = FMath::Max(DebtS, 0.0);
	return Ticks;
}

double FBSNetTickClock::Alpha() const
{
	return FMath::Clamp(DebtS * static_cast<double>(FBSNetConfig::TickHz), 0.0, 1.0);
}

bool FBSNetLaunch::Parse(const FString& Text, int32 DefaultPort)
{
	*this = FBSNetLaunch();
	if (Text == FString(TEXT("host")))
	{
		Kind = EKind::Host;
		Port = DefaultPort;
		return true;
	}
	if (Text.StartsWith(TEXT("host:")))
	{
		const double Asked = BSNetPlayImpl::Positive(Text.Mid(5, Text.Len()));
		if (Asked < 1024.0 || Asked > 65535.0)
		{
			return false;
		}
		Kind = EKind::Host;
		Port = static_cast<int32>(Asked);
		return true;
	}
	if (Text.StartsWith(TEXT("join:")))
	{
		const FString To = Text.Mid(5, Text.Len());
		if (!BSNetAddress::Parse(To, DefaultPort).IsOk())
		{
			return false;
		}
		Kind = EKind::Join;
		Address = To;
		return true;
	}
	return false;
}

bool FBSNetCutPlan::Parse(const FString& Text)
{
	*this = FBSNetCutPlan();
	const int32 At = BSNetPlayImpl::FindColon(Text);
	if (At <= 0)
	{
		return false;
	}
	const double Start = BSNetPlayImpl::Positive(Text.Mid(0, At));
	const double Length = BSNetPlayImpl::Positive(Text.Mid(At + 1, Text.Len()));
	if (Start < 0.0 || Start > 3600.0 || Length <= 0.0 || Length > 120.0)
	{
		return false;
	}
	AtS = Start;
	ForS = Length;
	return true;
}

bool FBSNetSignalTuning::Load(const FBSFlatJson& Hud, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FString Root(TEXT("team_signal."));
	const auto Num = [&](const TCHAR* Key, float& Value)
	{
		if (!Hud.Number(Root + Key, Value)) { OutErrors.Add(FString(TEXT("hud.json : ")) + Root + Key + TEXT(" manque")); }
	};
	Num(TEXT("enemy_pick_px"), EnemyPickPx);
	Num(TEXT("object_pick_px"), ObjectPickPx);
	Num(TEXT("max_range_m"), MaxRangeM);
	Num(TEXT("lifetime_s"), LifetimeS);
	Num(TEXT("fade_s"), FadeS);
	Num(TEXT("cooldown_s"), CooldownS);
	Num(TEXT("glyph_px"), GlyphPx);
	Num(TEXT("bracket_aspect"), BracketAspect);
	Num(TEXT("pop"), Pop);
	Num(TEXT("pop_s"), PopS);
	Num(TEXT("above_bar_m"), AboveBarM);
	Num(TEXT("object_height_m"), ObjectHeightM);
	Num(TEXT("boss_height_m"), BossHeightM);
	Num(TEXT("rally_height_m"), RallyHeightM);
	Num(TEXT("show_distance_from_m"), ShowDistanceFromM);
	Num(TEXT("distance_font_px"), DistanceFontPx);
	Num(TEXT("edge_radius_px"), EdgeRadiusPx);
	Num(TEXT("edge_inset_px"), EdgeInsetPx);
	Sound = Hud.TextOr(Root + TEXT("sound"), FString());
	bEnabled = OutErrors.Num() == Before && Hud.BoolOr(Root + TEXT("enabled"), true);
	return OutErrors.Num() == Before;
}

float FBSNetSignalTuning::AlphaAt(float AgeS) const
{
	return FMath::Clamp((LifetimeS - AgeS) / FMath::Max(FadeS, 0.01f), 0.f, 1.f);
}

float FBSNetSignalTuning::PopAt(float AgeS) const
{
	return 1.f + Pop * FMath::Max(0.f, 1.f - AgeS / FMath::Max(PopS, 0.01f));
}

FVector2D BSNetPlay::Reticle(const FVector2D& Screen, double Drop)
{
	return FVector2D(Screen.X * 0.5, Screen.Y * 0.5 * (1.0 + Drop));
}

int32 BSNetPlay::PickSignal(const FVector2D& Center, double K, const TArray<FBSNetSignalTarget>& Targets, const FBSNetSignalTuning& Tuning)
{
	for (const EBSNetSignal Kind : {EBSNetSignal::Enemy, EBSNetSignal::Object})
	{
		const double Limit = static_cast<double>(Kind == EBSNetSignal::Enemy ? Tuning.EnemyPickPx : Tuning.ObjectPickPx) * K;
		const double Grain = 8.0 * K;
		int32 Best = -1;
		double BestScore = 0.0;
		for (int32 I = 0; I < Targets.Num(); ++I)
		{
			const FBSNetSignalTarget& T = Targets[I];
			const double Off = (T.Screen - Center).Size();
			if (T.Kind != Kind || T.DistM > static_cast<double>(Tuning.MaxRangeM) || Off > Limit)
			{
				continue;
			}
			// Écart arrondi à 8 px : deux cibles presque alignées se départagent à la distance
			const double Score = static_cast<double>(FMath::RoundToInt(static_cast<float>(Off / Grain))) * Grain * 1000.0 + T.DistM;
			if (Best < 0 || Score < BestScore)
			{
				Best = I;
				BestScore = Score;
			}
		}
		if (Best >= 0)
		{
			return Best;
		}
	}
	return -1;
}

FVector BSNetPlay::GroundOnPlane(const FVector& From, const FVector& Dir, double FloorZ, double MaxRange)
{
	const FVector D = Dir.GetSafeNormal();
	double Dist = MaxRange;
	if (D.Z < -0.001)
	{
		Dist = FMath::Clamp((From.Z - FloorZ) / -D.Z, 0.0, MaxRange);
	}
	return FVector(From.X + D.X * Dist, From.Y + D.Y * Dist, FloorZ);
}

FString BSNetPlay::WhySilent(const FString& Typed, const FString& Code)
{
	if (!(Code == FString(TEXT("connect_failed")) || Code == FString(TEXT("connect_timeout")))) { return Code; }
	if (BSNetCode::IsDoubtful(Typed)) { return FString(TEXT("name_silent")); }
	return BSNetCode::IsMeant(Typed) ? FString(TEXT("code_silent")) : Code;
}

FString BSNetPlay::TextKey(const FString& Code, bool bRefused)
{
	if (bRefused)
	{
		return FString(TEXT("net.refuse.")) + Code;
	}
	for (const TCHAR* Asked : {TEXT("empty"), TEXT("bad_address"), TEXT("bad_port"), TEXT("bind_failed"), TEXT("code_typo"), TEXT("code_letters"), TEXT("code_length"), TEXT("code_silent"), TEXT("name_silent")})
	{
		if (Code == FString(Asked)) { return FString(TEXT("net.fail.")) + Code; }
	}
	return FString(TEXT("net.notice.")) + Code;
}

EBSNetMenuAct BSNetPlay::OnRestart(EBSNetState State, bool bArena, bool bGuest, bool bToHome)
{
	const bool bStranded = bArena && bGuest;
	if (State == EBSNetState::Offline)
	{
		return bStranded ? EBSNetMenuAct::LeaveForHome : EBSNetMenuAct::Solo;
	}
	if (bToHome)
	{
		return bStranded ? EBSNetMenuAct::LeaveForHome : EBSNetMenuAct::LeaveThenSolo;
	}
	if (State == EBSNetState::Loading || State == EBSNetState::Running)
	{
		return EBSNetMenuAct::Stay; // une relance en pleine partie couperait tout le monde
	}
	return bArena ? EBSNetMenuAct::Table : EBSNetMenuAct::Solo;
}

FString BSNetPlay::DuelOptions(const FBSNetSetup& Setup, bool bHost)
{
	FString Seats;
	FString Humans;
	for (int32 Slot = 1; Slot <= 4; ++Slot)
	{
		const FBSNetPlayer* Who = nullptr;
		for (const FBSNetPlayer& P : Setup.Players) { if (P.Slot == Slot) { Who = &P; } }
		Seats += FString(Slot > 1 ? TEXT(",") : TEXT("")) + (Who ? Who->HeroId : FString(TEXT("random")));
		if (Who && !Who->bBot) { Humans += FString(Humans.IsEmpty() ? TEXT("") : TEXT(",")) + FString::FromInt(Slot); }
	}
	return FString(TEXT("game=/Script/BestSlayer.")) + (bHost ? TEXT("BSNetPvpHostGameMode") : TEXT("BSNetPvpGuestGameMode"))
		+ TEXT("?BSPvpSeats=") + Seats + TEXT("?BSPvpHumans=") + Humans + TEXT("?BSPvpSlot=") + FString::FromInt(Setup.MySlot)
		+ TEXT("?BSSeed=") + FString::FromInt(Setup.Seed);
}

EBSNetMenuAct BSNetPlay::OnLaunch(EBSNetState State)
{
	switch (State)
	{
	case EBSNetState::Offline: return EBSNetMenuAct::Solo;
	case EBSNetState::Hosting: return EBSNetMenuAct::Start;
	case EBSNetState::Lobby: return EBSNetMenuAct::Ready;
	default: return EBSNetMenuAct::Stay;
	}
}
