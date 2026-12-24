#include "Match/BSMatchPlay.h"

namespace
{
	struct FMatchAlias
	{
		const TCHAR* Text;
		const TCHAR* Id;
	};

	/** Lettres sans accent et chiffres, en minuscules : « Demain-9 » → demain9. */
	FString MatchPlain(const FString& Text)
	{
		FString Out;
		for (int32 i = 0; i < Text.Len(); ++i)
		{
			const TCHAR C = (*Text)[i];
			if ((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('0') && C <= TEXT('9')))
			{
				Out = Out + Text.Mid(i, 1);
			}
			else if (C >= TEXT('A') && C <= TEXT('Z'))
			{
				const TCHAR Lower[2] = {static_cast<TCHAR>(C - TEXT('A') + TEXT('a')), 0};
				Out = Out + FString(Lower);
			}
		}
		return Out;
	}

	template <int32 N>
	FString MatchIdIn(const FMatchAlias (&Table)[N], const FString& Text)
	{
		const FString Plain = MatchPlain(Text);
		for (const FMatchAlias& A : Table)
		{
			if (Plain == FString(A.Text))
			{
				return A.Id;
			}
		}
		return FString();
	}
}

FString BSMatchPlay::HeroIdOf(const FString& Text)
{
	// « svre » : Sévère, une fois ses accents retirés
	static const FMatchAlias Heroes[] = {
		{TEXT("fantassin"), TEXT("fantassin")}, {TEXT("severe"), TEXT("severe")}, {TEXT("svre"), TEXT("severe")},
		{TEXT("demain9"), TEXT("demain_9")}, {TEXT("demain"), TEXT("demain_9")}, {TEXT("breche"), TEXT("breche")}, {TEXT("brche"), TEXT("breche")}};
	return MatchIdIn(Heroes, Text);
}

FString BSMatchPlay::BossIdOf(const FString& Text)
{
	static const FMatchAlias Bosses[] = {
		{TEXT("contremaitre"), TEXT("contremaitre")}, {TEXT("merecrachat"), TEXT("mere_crachat")}, {TEXT("crapaud"), TEXT("mere_crachat")},
		{TEXT("grandrecycleur"), TEXT("grand_recycleur")}, {TEXT("recycleur"), TEXT("grand_recycleur")},
		{TEXT("astrarique"), TEXT("astrarique")}};
	return MatchIdIn(Bosses, Text);
}

TArray<FBSMatchStatMod> BSMatchPlay::ModsOf(const FBSHeroStats& Stats)
{
	TArray<FBSMatchStatMod> Out;
	for (const FBSStatValue& Value : Stats.All())
	{
		for (const FBSStatValue::FMod& Mod : Value.Mods)
		{
			FBSMatchStatMod M;
			M.Stat = Value.Def.Name;
			M.Layer = Mod.Layer;
			M.Value = Mod.Value;
			M.Source = Mod.Source;
			Out.Add(M);
		}
	}
	return Out;
}

FBSMatchStatPlan BSMatchPlay::PlanStats(const TArray<FBSMatchStatMod>& Applied, const TArray<FBSMatchStatMod>& Wanted)
{
	TArray<FString> Sources;
	const auto Note = [&Sources](const TArray<FBSMatchStatMod>& List)
	{
		for (const FBSMatchStatMod& M : List)
		{
			if (!Sources.Contains(M.Source)) { Sources.Add(M.Source); }
		}
	};
	Note(Applied);
	Note(Wanted);

	FBSMatchStatPlan Plan;
	for (const FString& Source : Sources)
	{
		// Même contenu, quel que soit l'ordre : chaque modificateur voulu consomme son jumeau déjà posé
		TArray<FBSMatchStatMod> Left;
		for (const FBSMatchStatMod& M : Applied)
		{
			if (M.Source == Source) { Left.Add(M); }
		}
		TArray<FBSMatchStatMod> All;
		TArray<FBSMatchStatMod> Missing;
		for (const FBSMatchStatMod& M : Wanted)
		{
			if (!(M.Source == Source)) { continue; }
			All.Add(M);
			int32 Twin = -1;
			for (int32 i = 0; i < Left.Num() && Twin < 0; ++i)
			{
				if (Left[i] == M) { Twin = i; }
			}
			if (Twin >= 0) { Left.RemoveAt(Twin); }
			else { Missing.Add(M); }
		}
		if (Left.Num() > 0)
		{
			Plan.Remove.Add(Source);
			Missing = All;
		}
		for (const FBSMatchStatMod& M : Missing) { Plan.Add.Add(M); }
	}
	return Plan;
}

void BSMatchPlay::SeatFantassin(FBSHeroStats& Stats, const FBSCombatConfig& Base)
{
	const auto Seat = [&Stats](const TCHAR* Name, float Value)
	{
		if (FBSStatValue* Stat = Stats.Find(Name)) { Stat->Def.Base = Value; }
	};
	Seat(TEXT("max_health"), Base.MaxHealth);
	Seat(TEXT("armor"), Base.Armor);
	Seat(TEXT("damage_mult"), Base.DamageMult);
	Seat(TEXT("crit_chance"), Base.CritChance);
	Seat(TEXT("crit_damage"), Base.CritDamage);
	Seat(TEXT("attack_speed_mult"), Base.AttackSpeed);
	Seat(TEXT("sword_reach_mult"), Base.SwordReachMult);
	Seat(TEXT("knockback_resist"), Base.KnockbackResist);
}

FBSCombatConfig BSMatchPlay::TuneFantassin(const FBSCombatConfig& Base, const FBSHeroStats& Stats)
{
	FBSCombatConfig Out = Base;
	Out.MaxHealth = Stats.GetOr(TEXT("max_health"), Base.MaxHealth);
	Out.Armor = Stats.GetOr(TEXT("armor"), Base.Armor);
	Out.DamageMult = Stats.GetOr(TEXT("damage_mult"), Base.DamageMult);
	Out.CritChance = Stats.GetOr(TEXT("crit_chance"), Base.CritChance);
	Out.CritDamage = Stats.GetOr(TEXT("crit_damage"), Base.CritDamage);
	Out.AttackSpeed = Stats.GetOr(TEXT("attack_speed_mult"), Base.AttackSpeed);
	Out.SwordReachMult = Stats.GetOr(TEXT("sword_reach_mult"), Base.SwordReachMult);
	Out.KnockbackResist = Stats.GetOr(TEXT("knockback_resist"), Base.KnockbackResist);
	Out.BaseMoveSpeed = Base.MoveSpeed;
	Out.MoveSpeed = Base.MoveSpeed * Stats.GetOr(TEXT("move_speed_mult"), 1.f);
	Out.DashCooldown = Base.DashCooldown * FMath::Max(Stats.GetOr(TEXT("dash_cooldown_mult"), 1.f), Base.DashCooldownMultFloor);
	Out.DashSpeed = Base.DashSpeed * Stats.GetOr(TEXT("dash_speed_mult"), 1.f);
	Out.JumpVelocity = Base.JumpVelocity * Stats.GetOr(TEXT("jump_velocity_mult"), 1.f);
	Out.GravityMultiplier = Base.GravityMultiplier * Stats.GetOr(TEXT("gravity_mult"), 1.f);
	const float Plunge = Stats.GetOr(TEXT("plunge_damage_mult"), 1.f);
	Out.PlungeDamage = Base.PlungeDamage * Plunge;
	Out.PlungeStabDamage = Base.PlungeStabDamage * Plunge;
	return Out;
}

FBSFantassinStats BSMatchPlay::FantassinKitStats(const FBSHeroStats& Stats)
{
	FBSFantassinStats Out;
	Out.SkillDamageMult = Stats.GetOr(TEXT("skill_damage_mult"), Out.SkillDamageMult);
	Out.SkillCooldownMult = Stats.GetOr(TEXT("skill_cooldown_mult"), Out.SkillCooldownMult);
	Out.BladeCountAdd = Stats.GetOr(TEXT("blade_count_add"), 0.f);
	Out.BladeRangeMult = Stats.GetOr(TEXT("blade_range_mult"), Out.BladeRangeMult);
	Out.BladeReturnMult = Stats.GetOr(TEXT("blade_return_mult"), Out.BladeReturnMult);
	Out.RustMarksAdd = Stats.GetOr(TEXT("rust_marks_add"), 0.f);
	Out.RecallCutMult = Stats.GetOr(TEXT("recall_cut_mult"), Out.RecallCutMult);
	Out.RecallRustMarks = Stats.GetOr(TEXT("recall_rust_marks"), 0.f);
	return Out;
}

int32 BSMatchPlay::KillXp(double TypeXp, int32 XpMult, double XpScale)
{
	// L'arrondi vient avant l'Élite (enemy_base.gd : xp_value, puis _make_elite)
	return FMath::Max(FMath::RoundToInt(static_cast<float>(TypeXp * XpScale)), 1) * FMath::Max(XpMult, 1);
}

FVector2D BSMatchPlay::EdgeWay(const FVector& Local, float TanHalfWidth, float Aspect, float Safe)
{
	const double Wide = static_cast<double>(FMath::Max(TanHalfWidth, 0.01f));
	const double High = Wide / static_cast<double>(FMath::Max(Aspect, 0.1f));
	if (Local.X > 1.0)
	{
		const double Limit = static_cast<double>(Safe) * Local.X;
		if (FMath::Abs(Local.Y) <= Limit * Wide && FMath::Abs(Local.Z) <= Limit * High)
		{
			return FVector2D(0.0, 0.0);
		}
	}
	// Derrière le joueur, la flèche glisse vers le bas de l'image : « retourne-toi »
	const FVector2D Way = FVector2D(Local.Y, Local.X > 0.0 ? -Local.Z : -Local.X).GetSafeNormal();
	return Way.SizeSquared() > 0.5 ? Way : FVector2D(0.0, 1.0);
}

void BSMatchPlay::PickThreats(TArray<FBSMatchThreat>& Threats, int32 Max)
{
	Threats.Sort([](const FBSMatchThreat& A, const FBSMatchThreat& B)
	{
		return A.Kind != B.Kind ? static_cast<uint8>(A.Kind) < static_cast<uint8>(B.Kind) : A.DistM < B.DistM;
	});
	constexpr double SameWay = 0.97;
	TArray<FBSMatchThreat> Kept;
	for (const FBSMatchThreat& T : Threats)
	{
		bool bHidden = Kept.Num() >= Max;
		for (const FBSMatchThreat& K : Kept) { bHidden |= FVector2D::DotProduct(T.Way, K.Way) > SameWay; }
		if (!bHidden) { Kept.Add(T); }
	}
	Threats = Kept;
}

float BSMatchPlay::ThreatAlpha(float DistM)
{
	return FMath::Clamp(1.f - (DistM - ThreatNearM) / (ThreatFarM - ThreatNearM), 0.25f, 1.f);
}

void FBSMatchCooldown::Update(float Ratio, float Dt)
{
	if (Ratio > Last + 0.05f)
	{
		From = Ratio;
		Elapsed = 0.f;
	}
	else if (Ratio > 0.f)
	{
		Elapsed += Dt;
	}
	const float Spent = From - Ratio;
	LeftS = Ratio > 0.f && Spent > 0.02f && Elapsed > 0.05f ? Ratio * Elapsed / Spent : 0.f;
	Last = Ratio;
}

double BSMatchPlay::AnnounceAt(double Now, double LastAt, double LifeS)
{
	return FMath::Clamp(LastAt + LifeS, Now, Now + 2.0 * LifeS);
}

FString BSMatchPlay::ClockText(double Seconds)
{
	const int32 S = FMath::Max(static_cast<int32>(Seconds), 0);
	const FString Rest = FString::FromInt(S % 60);
	return FString::FromInt(S / 60) + FString(S % 60 < 10 ? TEXT(":0") : TEXT(":")) + Rest;
}

FString BSMatchPlay::WaveLeftText(double Seconds)
{
	return Seconds < 0.0 ? FString() : FString(TEXT("reste ")) + ClockText(FMath::CeilToInt(static_cast<float>(Seconds)));
}

FString BSMatchPlay::WaveText(int32 Wave, int32 Total, const FString& Special)
{
	const FString Base = FString(TEXT("Vague ")) + FString::FromInt(Wave) + TEXT(" / ") + FString::FromInt(Total);
	return Special.IsEmpty() ? Base : Base + TEXT("  ·  ") + Special;
}

FVector2D BSMatchPlay::GateEdge(double Ahead, double Right, float Aspect, FVector2D& OutWay)
{
	// hud_gates.gd > radar_arrow, mesures à 720 p ramenées à la hauteur de l'écran
	constexpr double Margin = 82.0 / 720.0;
	constexpr double TopBand = 110.0 / 720.0;
	constexpr double BottomBand = 200.0 / 720.0;
	constexpr double Behind = 0.6;
	const double Long = FMath::Sqrt(Ahead * Ahead + Right * Right);
	OutWay = Long < 0.001 ? FVector2D(0.0, 1.0) : FVector2D(Right / Long, -Ahead / Long);
	const double Side = Margin / static_cast<double>(FMath::Max(Aspect, 0.1f));
	FVector2D At(0.5 + OutWay.X * (0.5 - Side), 0.5 + OutWay.Y * (0.5 - Margin));
	if (OutWay.Y > Behind) { At.X = OutWay.X < -0.05 ? Side : 1.0 - Side; }
	At.Y = FMath::Clamp(At.Y, TopBand, 1.0 - BottomBand);
	return At;
}

FVector2D BSMatchPlay::AboveFeed(const FVector2D& At, double Radius, const FVector2D& Min, const FVector2D& Max)
{
	const bool bTouch = Max.X > Min.X && At.X - Radius < Max.X && At.X + Radius > Min.X && At.Y - Radius < Max.Y && At.Y + Radius > Min.Y;
	return bTouch ? FVector2D(At.X, Min.Y - Radius) : At;
}

FVector2D BSMatchPlay::ApartFrom(const FVector2D& At, double Radius, const TArray<FVector2D>& Placed, double Top)
{
	FVector2D Out = At;
	for (int32 Pass = 0; Pass < Placed.Num(); ++Pass)
	{
		bool bMoved = false;
		for (const FVector2D& P : Placed)
		{
			if ((Out - P).Size() >= 2.0 * Radius - 0.01 || P.Y - 2.0 * Radius < Top) { continue; }
			Out.Y = P.Y - 2.0 * Radius;
			bMoved = true;
		}
		if (!bMoved) { break; }
	}
	return Out;
}

FString BSMatchPlay::ReasonText(const FString& Reason)
{
	if (Reason == TEXT("no_lives")) { return TEXT("Plus aucune vie"); }
	if (Reason == TEXT("team_wiped")) { return TEXT("Toute l'équipe est tombée"); }
	if (Reason == TEXT("time")) { return TEXT("Le temps est écoulé"); }
	if (Reason == TEXT("abandoned")) { return TEXT("Partie abandonnée"); }
	if (Reason == TEXT("boss_missing")) { return TEXT("Le boss n'est jamais venu"); }
	return Reason;
}

TArray<FString> BSMatchPlay::Heroes()
{
	return {TEXT("severe"), TEXT("demain_9"), TEXT("breche"), TEXT("fantassin")};
}

TArray<FString> BSMatchPlay::Bosses()
{
	return {TEXT(""), TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")};
}

FString BSMatchPlay::LaunchOptions(const FBSMatchLaunch& Launch)
{
	FString Out = FString(TEXT("game=/Script/BestSlayer.BSMatchGameMode"));
	const auto Add = [&Out](const TCHAR* Key, const FString& Value)
	{
		if (!Value.IsEmpty()) { Out = Out + FString(TEXT("?")) + FString(Key) + FString(TEXT("=")) + Value; }
	};
	Add(TEXT("BSHero"), Launch.Hero);
	Add(TEXT("BSBoss"), Launch.Boss);
	Add(TEXT("BSMode"), Launch.Mode);
	Add(TEXT("BSMap"), Launch.Map);
	Add(TEXT("BSDifficulty"), Launch.Difficulty);
	if (Launch.Seed != 0) { Add(TEXT("BSSeed"), FString::FromInt(Launch.Seed)); }
	if (Launch.bMenu) { Add(TEXT("BSMenu"), FString(TEXT("1"))); }
	return Out;
}

FString BSMatchPlay::HitTag(EBSHitTag Tag)
{
	return FString(BSHeroTags::Name(Tag));
}

FString BSMatchPlay::StrikerOf(FName Standing, FName Noted, FName Tag)
{
	if (!Standing.IsNone()) { return Standing.ToString(); }
	if (!Noted.IsNone()) { return Noted.ToString(); }
	return Tag == TEXT("projectile") ? FString(TEXT("tireur")) : FString();
}

FString BSMatchPlay::ArenaName(const FString& Id)
{
	if (Id == TEXT("fonderie")) { return TEXT("La Fonderie"); }
	if (Id == TEXT("radome")) { return TEXT("Le Radôme 12"); }
	if (Id == TEXT("cour")) { return TEXT("La Cour des Astres Morts"); }
	if (Id == TEXT("cour_jour")) { return TEXT("La Cour des Astres Morts, de jour"); }
	if (Id == TEXT("astres_morts")) { return TEXT("L'Observatoire des Astres Morts"); }
	return Id;
}

FString BSMatchPlay::Cycle(const TArray<FString>& List, const FString& Id, int32 Step)
{
	const int32 N = List.Num();
	for (int32 i = 0; i < N; ++i)
	{
		if (List[i] == Id)
		{
			return List[((i + Step) % N + N) % N];
		}
	}
	return N > 0 ? List[0] : FString();
}

FString BSMatchPlay::HeroName(const FString& Id)
{
	if (Id == TEXT("severe")) { return TEXT("Sévère"); }
	if (Id == TEXT("demain_9")) { return TEXT("Demain-9"); }
	if (Id == TEXT("breche")) { return TEXT("Brèche"); }
	if (Id == TEXT("fantassin")) { return TEXT("Le Fantassin"); }
	return Id;
}

FString BSMatchPlay::BossLabel(const FString& Id)
{
	if (Id.IsEmpty()) { return TEXT("Boss du mode"); }
	if (Id == TEXT("contremaitre")) { return TEXT("Le Contremaître"); }
	if (Id == TEXT("mere_crachat")) { return TEXT("La Mère-Crachat"); }
	if (Id == TEXT("grand_recycleur")) { return TEXT("Le Grand Recycleur"); }
	if (Id == TEXT("astrarique")) { return TEXT("L'Astrarique"); }
	return Id;
}

FString BSMatchPlay::EventLine(const FString& Label, float SecondsLeft)
{
	return Label + TEXT("  ·  ") + FString::FromInt(FMath::Max(FMath::CeilToInt(SecondsLeft), 0)) + TEXT(" s");
}

FString BSMatchPlay::EventEndText(EBSMatchEventType Type, const FString& Why)
{
	if (Why == TEXT("closed")) { return TEXT("Refermée : les coffres restants sont perdus"); }
	if (Why != TEXT("expired")) { return FString(); }
	switch (Type)
	{
	case EBSMatchEventType::Anomaly: return TEXT("Tout redevient normal");
	case EBSMatchEventType::Merchant: return TEXT("Il est parti avec sa marchandise");
	case EBSMatchEventType::Convoy: return TEXT("Il n'en reste rien");
	default: return TEXT("Trop tard");
	}
}

bool BSMatchPlay::IsPersonalNotice(const FString& What)
{
	return What == TEXT("bought") || What == TEXT("chest") || What == TEXT("pact") || What == TEXT("looted") || What == TEXT("escorted");
}

FString BSMatchPlay::DownText(float WaitS, bool bSolo, int32 Lives, int32 Allies, float Revive)
{
	if (!bSolo && Revive > 0.f)
	{
		return FString(TEXT("Un allié te relève : ")) + FString::FromInt(FMath::FloorToInt(FMath::Min(Revive, 1.f) * 100.f)) + FString(TEXT(" %"));
	}
	const FString Wait = WaitS >= 0.f ? FString(TEXT("Retour dans ")) + FString::FromInt(FMath::CeilToInt(WaitS)) + FString(TEXT(" s")) : FString();
	FString Rest;
	if (!bSolo) { Rest = FString(Allies > 0 ? TEXT("Un allié peut te relever") : TEXT("")); }
	else if (Lives <= 0) { Rest = FString(TEXT("Dernière vie")); }
	else { Rest = FString(TEXT("Encore ")) + FString::FromInt(Lives) + FString(Lives == 1 ? TEXT(" vie") : TEXT(" vies")); }
	return Wait.IsEmpty() ? Rest : Rest.IsEmpty() ? Wait : Wait + FString(TEXT("  ·  ")) + Rest;
}

FString BSMatchPlay::SuspendText(EBSSuspendBar Bar)
{
	switch (Bar)
	{
	case EBSSuspendBar::None: return FString();
	case EBSSuspendBar::Wave: return TEXT("Disponible à la fin de la vague");
	case EBSSuspendBar::Boss: return TEXT("Disponible une fois le boss vaincu");
	case EBSSuspendBar::FinalBoss: return TEXT("Impossible pendant le boss final");
	case EBSSuspendBar::HeroDown: return TEXT("Impossible pendant un K.O.");
	case EBSSuspendBar::Offer: return TEXT("Choisis d'abord ta carte");
	case EBSSuspendBar::Locked: return TEXT("Impossible : sauvegarde inaccessible");
	case EBSSuspendBar::Never: break;
	}
	return TEXT("Indisponible");
}

FString BSMatchPlay::SuspendLoss(const FString& EventLabel, const FString& Rift)
{
	FString Lost;
	for (const FString* Name : {&EventLabel, &Rift})
	{
		if (Name->IsEmpty()) { continue; }
		Lost = Lost + (Lost.IsEmpty() ? TEXT("« ") : TEXT(" ni « ")) + *Name + TEXT(" »");
	}
	return Lost.IsEmpty() ? Lost : FString(TEXT("La reprise ne rendra pas ")) + Lost + TEXT(". Ta partie, elle, est gardée.");
}

FString BSMatchPlay::RefusalText(const FString& Code)
{
	if (Code == TEXT("already_open")) { return TEXT("Déjà ouverte"); }
	if (Code == TEXT("floor")) { return TEXT("Pas assez de PV max pour ce pacte"); }
	if (Code == TEXT("no_stats")) { return TEXT("Ce héros ne peut pas conclure de pacte"); }
	if (Code == TEXT("no_event") || Code == TEXT("no_portal")) { return TEXT("Trop tard"); }
	if (Code == TEXT("dead")) { return TEXT("Impossible pendant un K.O."); }
	if (Code == TEXT("out_of_reach")) { return TEXT("Trop loin"); }
	if (Code == TEXT("not_in_match") || Code == TEXT("not_authority")) { return TEXT("Indisponible"); }
	return Code;
}
