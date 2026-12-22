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

int32 BSMatchPlay::KillXp(double TypeXp, int32 XpMult, double XpScale)
{
	return FMath::Max(FMath::RoundToInt(static_cast<float>(TypeXp * FMath::Max(XpMult, 1) * XpScale)), 1);
}

FString BSMatchPlay::ClockText(double Seconds)
{
	const int32 S = FMath::Max(static_cast<int32>(Seconds), 0);
	const FString Rest = FString::FromInt(S % 60);
	return FString::FromInt(S / 60) + FString(S % 60 < 10 ? TEXT(":0") : TEXT(":")) + Rest;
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
	return {TEXT(""), TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur")};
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
	return Id;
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
