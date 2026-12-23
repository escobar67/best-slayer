#include "Core/BSMetaModel.h"

#include <algorithm>
#include <cmath>

namespace BSMetaModelDetail
{
	const FBSSaveValue NoEntry;

	bool Holds(const std::vector<std::string>& List, const std::string& V)
	{
		return std::find(List.begin(), List.end(), V) != List.end();
	}

	int32 Int(const FBSSaveValue& V, int32 Fallback)
	{
		return static_cast<int32>(std::clamp<int64>(V.AsInt(Fallback), -2147483647LL, 2147483647LL));
	}

	int32 RankMax(const FBSSaveValue& Cfg) { return std::max(Int(Cfg["rank"]["max"], 50), 0); }

	std::vector<std::string> ObjectiveIds(const FBSSaveValue& Cfg)
	{
		std::vector<std::string> Out;
		const FBSSaveValue& List = Cfg["objectives"];
		for (int32 I = 0; I < List.Num(); ++I)
		{
			if (List.At(I).IsObject())
			{
				Out.push_back(List.At(I)["id"].AsText());
			}
		}
		return Out;
	}

	const FBSSaveValue& Find(const FBSSaveValue& List, const std::string& Id)
	{
		for (int32 I = 0; I < List.Num(); ++I)
		{
			if (List.At(I).IsObject() && List.At(I)["id"].AsText() == Id)
			{
				return List.At(I);
			}
		}
		return NoEntry;
	}

	FBSMetaObjective Shown(const FBSSaveValue& O)
	{
		return FBSMetaObjective{O["id"].AsText(), O["label"].AsText(), Int(O["pm"], 0)};
	}

	std::vector<std::string> Texts(const FBSSaveValue& List)
	{
		std::vector<std::string> Out;
		for (int32 I = 0; I < List.Num(); ++I)
		{
			if (List.At(I).IsText())
			{
				Out.push_back(List.At(I).AsText());
			}
		}
		return Out;
	}

	FBSSaveValue List(const std::vector<std::string>& Texts)
	{
		FBSSaveValue Out = FBSSaveValue::Array();
		for (const std::string& T : Texts)
		{
			Out.Add(FBSSaveValue(T));
		}
		return Out;
	}

	FBSMetaRotation RotationOf(const FBSSaveValue& Meta)
	{
		return FBSMetaRotation{Texts(Meta["active"]), Texts(Meta["completed"]), Int(Meta["cursor"], 0)};
	}

	void Store(FBSSaveValue& Meta, const FBSMetaRotation& R)
	{
		Meta.Set("active", List(R.Active));
		Meta.Set("completed", List(R.Completed));
		Meta.Set("cursor", R.Cursor);
	}

	/** Code du caractère suivant d'un texte UTF-8 (unicode_at de Godot). */
	int32 NextCode(const std::string& S, size_t& I)
	{
		const auto Byte = [&S](size_t N) { return N < S.size() ? static_cast<int32>(static_cast<unsigned char>(S[N])) : 0; };
		const int32 B = Byte(I);
		const size_t Len = B < 0x80 ? 1u : (B < 0xE0 ? 2u : (B < 0xF0 ? 3u : 4u));
		int32 Code = Len == 1u ? B : (B & (0x7F >> Len));
		for (size_t N = 1; N < Len; ++N)
		{
			Code = (Code << 6) | (Byte(I + N) & 0x3F);
		}
		I += Len;
		return Code;
	}

	void DeepKeys(const FBSSaveValue& V, std::vector<std::string>& Out)
	{
		for (int32 I = 0; I < V.Num(); ++I)
		{
			if (V.IsObject())
			{
				Out.push_back(V.KeyAt(I));
			}
			DeepKeys(V.At(I), Out);
		}
	}

	const std::vector<std::string> UnlockKeys = {"id", "kind", "name", "label", "default", "challenges", "rank"};
	const std::vector<std::string> ConditionKeys = {"metric", "op", "value", "hero", "result"};
	/** Clés qui trahiraient une puissance gardée d'une partie à l'autre. */
	const std::vector<std::string> PowerKeys = {"modifiers", "modifier", "stats", "stat", "layer", "source", "bonus", "damage", "health",
		"armor", "speed", "cost", "discount", "rerolls", "reroll", "gold", "currency", "item", "items", "start_item",
		"power", "xp", "effect", "effects"};
}

std::string BSMetaModel::ResultId(EBSMatchResult Result)
{
	return Result == EBSMatchResult::Won ? "won" : (Result == EBSMatchResult::Lost ? "lost" : "abandoned");
}

FBSMatchPm BSMetaModel::MatchPm(const std::string& Result, int32 ObjectivesPm, const FBSSaveValue& Cfg)
{
	FBSMatchPm Out;
	if (Result == "abandoned")
	{
		return Out;
	}
	Out.VictoryBonus = Result == "won" ? std::max(BSMetaModelDetail::Int(Cfg["victory_bonus"], 0), 0) : 0;
	Out.Raw = std::max(ObjectivesPm, 0) + Out.VictoryBonus;
	const int32 Cap = std::max(BSMetaModelDetail::Int(Cfg["pm_max"], 120), 0);
	Out.Gained = std::min(Out.Raw, Cap);
	Out.bCapped = Out.Raw > Cap;
	return Out;
}

int32 BSMetaModel::RankThreshold(int32 Rank, const FBSSaveValue& Cfg)
{
	if (Rank <= 0)
	{
		return 0;
	}
	const FBSSaveValue& R = Cfg["rank"];
	return static_cast<int32>(std::lround(R["base"].AsDouble(100.0) * std::pow(static_cast<double>(Rank), R["exponent"].AsDouble(1.5))));
}

int32 BSMetaModel::RankFor(int32 PmTotal, const FBSSaveValue& Cfg)
{
	const int32 Top = BSMetaModelDetail::RankMax(Cfg);
	int32 Rank = 0;
	while (Rank < Top && RankThreshold(Rank + 1, Cfg) <= PmTotal)
	{
		++Rank;
	}
	return Rank;
}

FBSRankProgress BSMetaModel::RankProgress(int32 PmTotal, const FBSSaveValue& Cfg)
{
	FBSRankProgress Out;
	Out.Rank = RankFor(PmTotal, Cfg);
	Out.Floor = RankThreshold(Out.Rank, Cfg);
	Out.Next = Out.Floor;
	Out.Ratio = 1.0;
	if (Out.Rank < BSMetaModelDetail::RankMax(Cfg))
	{
		Out.Next = RankThreshold(Out.Rank + 1, Cfg);
		Out.Ratio = std::clamp(static_cast<double>(PmTotal - Out.Floor) / std::max(Out.Next - Out.Floor, 1), 0.0, 1.0);
	}
	return Out;
}

bool BSMetaModel::MetricValue(const FBSSaveValue& Run, const std::string& Metric, double& Out)
{
	const std::string Result = Run["result"].AsText();
	if (Metric == "completed")
	{
		Out = Result == "won" || Result == "lost" ? 1.0 : 0.0;
		return true;
	}
	if (Metric == "won")
	{
		Out = Result == "won" ? 1.0 : 0.0;
		return true;
	}
	const FBSSaveValue& V = Run[Metric];
	if (!V.IsNumber())
	{
		return false;
	}
	Out = V.AsDouble();
	// Sans boss vaincu, pas de temps : « en moins de X s » ne doit pas réussir avec 0
	return Metric != "best_boss_time" || Out > 0.0;
}

bool BSMetaModel::ConditionMet(const FBSSaveValue& Condition, const FBSSaveValue& Run)
{
	const std::string Result = Run["result"].AsText();
	if (Result == "abandoned" || (Condition.Has("hero") && Condition["hero"].AsText() != Run["hero"].AsText())
		|| (Condition.Has("result") && Condition["result"].AsText() != Result))
	{
		return false;
	}
	double V = 0.0;
	if (!MetricValue(Run, Condition["metric"].AsText(), V))
	{
		return false;
	}
	const double Target = Condition["value"].AsDouble();
	const std::string Op = Condition["op"].AsText(">=");
	if (Op == ">=") { return V >= Target; }
	if (Op == "<=") { return V <= Target; }
	return Op == "==" && std::fabs(V - Target) <= std::max(1e-5 * std::fabs(V), 1e-5);
}

int32 BSMetaModel::StartCursor(const std::string& ProfileId, const FBSSaveValue& Cfg)
{
	const int32 Count = static_cast<int32>(BSMetaModelDetail::ObjectiveIds(Cfg).size());
	if (Count == 0)
	{
		return 0;
	}
	int64 Sum = 0;
	for (size_t I = 0; I < ProfileId.size();)
	{
		Sum += BSMetaModelDetail::NextCode(ProfileId, I);
	}
	return static_cast<int32>(Sum % Count);
}

FBSMetaRotation BSMetaModel::Refill(const FBSMetaRotation& In, const FBSSaveValue& Cfg)
{
	using BSMetaModelDetail::Holds;
	const std::vector<std::string> Ids = BSMetaModelDetail::ObjectiveIds(Cfg);
	const int32 Count = static_cast<int32>(Ids.size());
	FBSMetaRotation Out;
	for (const std::string& Id : In.Active) { if (Holds(Ids, Id)) { Out.Active.push_back(Id); } }
	for (const std::string& Id : In.Completed) { if (Holds(Ids, Id)) { Out.Completed.push_back(Id); } }
	const int32 Want = std::min(std::max(BSMetaModelDetail::Int(Cfg["active_objectives"], 3), 0), Count);
	Out.Cursor = Count > 0 ? (In.Cursor % Count + Count) % Count : 0;
	int32 Scanned = 0;
	for (int32 Guard = 0; static_cast<int32>(Out.Active.size()) < Want && Guard < 3 * Count + 3; ++Guard)
	{
		if (Scanned >= Count)
		{
			// Tout est accompli ou actif : nouveau cycle
			Out.Completed.clear();
			Scanned = 0;
		}
		const std::string& Id = Ids[static_cast<size_t>(Out.Cursor)];
		Out.Cursor = (Out.Cursor + 1) % Count;
		++Scanned;
		if (!Holds(Out.Active, Id) && !Holds(Out.Completed, Id))
		{
			Out.Active.push_back(Id);
			Scanned = 0;
		}
	}
	return Out;
}

FBSSaveValue BSMetaModel::NewBlock(const std::string& ProfileId, const FBSSaveValue& Cfg)
{
	FBSMetaRotation Start;
	Start.Cursor = StartCursor(ProfileId, Cfg);
	FBSSaveValue Out = FBSSaveValue::Object();
	Out.Set("pm", 0);
	BSMetaModelDetail::Store(Out, Refill(Start, Cfg));
	Out.Set("since_rotation", 0);
	Out.Set("recent", FBSSaveValue::Array());
	Out.Set("title", "");
	return Out;
}

FBSSaveValue BSMetaModel::Block(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	FBSSaveValue Out = NewBlock(Profile["profile_id"].AsText(), Cfg);
	const FBSSaveValue& Stored = Profile["meta"];
	if (Stored.IsObject())
	{
		for (int32 I = 0; I < Stored.Num(); ++I)
		{
			Out.Set(Stored.KeyAt(I), Stored.At(I));
		}
		if (Stored.Has("active"))
		{
			BSMetaModelDetail::Store(Out, Refill(BSMetaModelDetail::RotationOf(Out), Cfg));
		}
	}
	return Out;
}

std::vector<FBSMetaObjective> BSMetaModel::ActiveObjectives(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	std::vector<FBSMetaObjective> Out;
	for (const std::string& Id : BSMetaModelDetail::Texts(Block(Profile, Cfg)["active"]))
	{
		Out.push_back(BSMetaModelDetail::Shown(BSMetaModelDetail::Find(Cfg["objectives"], Id)));
	}
	return Out;
}

const FBSSaveValue& BSMetaModel::UnlockEntry(const std::string& Id, const FBSSaveValue& Cfg)
{
	return BSMetaModelDetail::Find(Cfg["unlocks"], Id);
}

bool BSMetaModel::UnlockEarned(const FBSSaveValue& Entry, const FBSSaveValue& Run, int32 Rank)
{
	if (Entry["default"].AsBool() || (Entry["rank"].IsNumber() && Rank >= BSMetaModelDetail::Int(Entry["rank"], 0)))
	{
		return true;
	}
	const FBSSaveValue& Challenges = Entry["challenges"];
	for (int32 I = 0; I < Challenges.Num(); ++I)
	{
		if (Challenges.At(I).IsObject() && ConditionMet(Challenges.At(I), Run))
		{
			return true;
		}
	}
	return false;
}

bool BSMetaModel::IsHeroLocked(const std::string& HeroId, const FBSSaveValue& Unlocks, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& Entry = UnlockEntry(HeroId, Cfg);
	return !Cfg["unlock_all_heroes"].AsBool(true) && Entry["kind"].AsText() == "hero" && !Entry["default"].AsBool()
		&& !Unlocks.ContainsText(HeroId);
}

std::string BSMetaModel::AllowedHero(const std::string& HeroId, const FBSSaveValue& Unlocks, const FBSSaveValue& Cfg)
{
	if (IsHeroLocked(HeroId, Unlocks, Cfg))
	{
		const FBSSaveValue& All = Cfg["unlocks"];
		for (int32 I = 0; I < All.Num(); ++I)
		{
			if (All.At(I)["kind"].AsText() == "hero" && All.At(I)["default"].AsBool())
			{
				return All.At(I)["id"].AsText();
			}
		}
	}
	return HeroId;
}

std::string BSMetaModel::NextTitle(const std::string& Current, const FBSSaveValue& Owned, const FBSSaveValue& Cfg)
{
	std::vector<std::string> Cycle = {""};
	const FBSSaveValue& All = Cfg["unlocks"];
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const std::string Id = All.At(I)["id"].AsText();
		if (All.At(I)["kind"].AsText() == "title" && Owned.ContainsText(Id))
		{
			Cycle.push_back(Id);
		}
	}
	const auto It = std::find(Cycle.begin(), Cycle.end(), Current);
	const size_t Next = It == Cycle.end() ? 0u : static_cast<size_t>(It - Cycle.begin()) + 1u;
	return Cycle[Next % Cycle.size()];
}

FBSMetaReport BSMetaModel::ApplyMatch(FBSSaveValue& Profile, const FBSSaveValue& Run, const FBSSaveValue& Cfg)
{
	using namespace BSMetaModelDetail;
	FBSMetaReport Out;
	Out.bValid = true;
	FBSSaveValue Meta = Block(Profile, Cfg);
	const std::string Result = Run["result"].AsText();
	Out.RankBefore = RankFor(Int(Meta["pm"], 0), Cfg);
	FBSMetaRotation Rotation = RotationOf(Meta);
	int32 Sum = 0;
	for (const std::string& Id : Rotation.Active)
	{
		const FBSSaveValue& O = Find(Cfg["objectives"], Id);
		if (O.IsObject() && ConditionMet(O, Run))
		{
			Out.Accomplished.push_back(Shown(O));
			Sum += Out.Accomplished.back().Pm;
		}
	}
	Out.Pm = MatchPm(Result, Sum, Cfg);
	Out.PmTotal = Int(Meta["pm"], 0) + Out.Pm.Gained;
	Meta.Set("pm", Out.PmTotal);
	Out.RankAfter = RankFor(Out.PmTotal, Cfg);
	Out.Progress = RankProgress(Out.PmTotal, Cfg);
	if (Result != "abandoned")
	{
		for (const FBSMetaObjective& O : Out.Accomplished)
		{
			Rotation.Active.erase(std::remove(Rotation.Active.begin(), Rotation.Active.end(), O.Id), Rotation.Active.end());
			Rotation.Completed.push_back(O.Id);
		}
		int32 Since = 0;
		if (Out.Accomplished.empty())
		{
			Since = Int(Meta["since_rotation"], 0) + 1;
			if (Since >= std::max(Int(Cfg["rotation_every_matches"], 4), 1))
			{
				Rotation.Active.clear();
				Since = 0;
			}
		}
		Meta.Set("since_rotation", Since);
		Rotation = Refill(Rotation, Cfg);
		Store(Meta, Rotation);
	}
	Out.Active = Rotation.Active;
	// Déblocages : jamais retirés, jamais donnés par une partie abandonnée (sauf par le rang déjà atteint)
	FBSSaveValue Heroes = Profile["unlocks"].IsArray() ? Profile["unlocks"] : FBSSaveValue::Array();
	FBSSaveValue Titles = Profile["titles"].IsArray() ? Profile["titles"] : FBSSaveValue::Array();
	FBSSaveValue Recent = Meta["recent"].IsArray() ? Meta["recent"] : FBSSaveValue::Array();
	const FBSSaveValue& All = Cfg["unlocks"];
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const FBSSaveValue& Entry = All.At(I);
		if (!Entry.IsObject())
		{
			continue;
		}
		const std::string Id = Entry["id"].AsText();
		const std::string Kind = Entry["kind"].AsText();
		FBSSaveValue& Owned = Kind == "hero" ? Heroes : Titles;
		if (Owned.ContainsText(Id) || !UnlockEarned(Entry, Run, Out.RankAfter))
		{
			continue;
		}
		Owned.Add(FBSSaveValue(Id));
		if (!Entry["default"].AsBool())
		{
			Out.Unlocked.push_back(FBSMetaUnlock{Id, Kind, Entry["name"].AsText(Id)});
			FBSSaveValue Line = FBSSaveValue::Object();
			Line.Set("id", Id);
			Line.Set("kind", Kind);
			Line.Set("name", Entry["name"].AsText(Id));
			Recent.AddFront(Line);
		}
	}
	const int32 Keep = std::max(Int(Cfg["recent_unlocks_size"], 5), 0);
	while (Recent.Num() > Keep)
	{
		Recent.RemoveAt(Recent.Num() - 1);
	}
	Meta.Set("recent", Recent);
	Profile.Set("unlocks", Heroes);
	Profile.Set("titles", Titles);
	Profile.Set("meta", Meta);
	return Out;
}

FBSSaveValue BSMetaModel::MigrateProfile(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	FBSSaveValue Out = Profile;
	FBSSaveValue& Heroes = Out.EditArray("unlocks");
	const bool bPlayed = Profile["stats"]["played"].AsInt() > 0;
	const FBSSaveValue& All = Cfg["unlocks"];
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const FBSSaveValue& U = All.At(I);
		const std::string Id = U["id"].AsText();
		if (U["kind"].AsText() == "hero" && !Heroes.ContainsText(Id) && (bPlayed || U["default"].AsBool()))
		{
			Heroes.Add(FBSSaveValue(Id));
		}
	}
	Out.EditArray("titles");
	if (!Out["meta"].IsObject())
	{
		Out.Set("meta", NewBlock(Out["profile_id"].AsText(), Cfg));
	}
	return Out;
}

std::vector<std::string> BSMetaModel::ContractErrors(const FBSSaveValue& Cfg)
{
	using namespace BSMetaModelDetail;
	std::vector<std::string> Errors;
	const FBSSaveValue& All = Cfg["unlocks"];
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const FBSSaveValue& Entry = All.At(I);
		if (!Entry.IsObject())
		{
			Errors.push_back("deblocage qui n'est pas un objet");
			continue;
		}
		const std::string Id = Entry["id"].AsText("?");
		const std::string Kind = Entry["kind"].AsText();
		if (Kind != "hero" && Kind != "title")
		{
			Errors.push_back(Id + " : genre inconnu " + Kind);
		}
		for (int32 K = 0; K < Entry.Num(); ++K)
		{
			if (!Holds(UnlockKeys, Entry.KeyAt(K)))
			{
				Errors.push_back(Id + " : cle non autorisee " + Entry.KeyAt(K));
			}
		}
		const FBSSaveValue& Challenges = Entry["challenges"];
		for (int32 C = 0; C < Challenges.Num(); ++C)
		{
			if (!Challenges.At(C).IsObject())
			{
				Errors.push_back(Id + " : defi qui n'est pas un objet");
				continue;
			}
			for (int32 K = 0; K < Challenges.At(C).Num(); ++K)
			{
				if (!Holds(ConditionKeys, Challenges.At(C).KeyAt(K)))
				{
					Errors.push_back(Id + " : cle de defi non autorisee " + Challenges.At(C).KeyAt(K));
				}
			}
		}
		std::vector<std::string> Deep;
		DeepKeys(Entry, Deep);
		for (const std::string& K : Deep)
		{
			if (Holds(PowerKeys, K))
			{
				Errors.push_back(Id + " : cle de puissance " + K);
			}
		}
	}
	return Errors;
}
