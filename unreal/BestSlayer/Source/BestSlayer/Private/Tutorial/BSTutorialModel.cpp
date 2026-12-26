#include "Tutorial/BSTutorialModel.h"

#include "UI/BSCardArt.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDraw.h"
#include "Core/BSLangue.h"

namespace BSTutorialModelDetail
{
	static const TCHAR* const Events[] = {TEXT("move"), TEXT("jumped"), TEXT("dashed"), TEXT("dummy_hit"), TEXT("combo_finisher"), TEXT("skill_used"),
		TEXT("ultimate_used"), TEXT("telegraph_dodged"), TEXT("card_picked"), TEXT("rift_opened")};

	struct FKeyRow
	{
		const TCHAR* Action;
		const TCHAR* Board;
		const TCHAR* Pad;
	};
	static BSTutorial::FKeySource KeySource = nullptr;

	/** Touches de départ (clavier AZERTY), sans les réglages du joueur. */
	static const FKeyRow Keys[] = {
		{TEXT("move_forward"), TEXT("Z"), TEXT("Stick G")},
		{TEXT("move_left"), TEXT("Q"), TEXT("Stick G")},
		{TEXT("move_back"), TEXT("S"), TEXT("Stick G")},
		{TEXT("move_right"), TEXT("D"), TEXT("Stick G")},
		{TEXT("jump"), TEXT("Espace"), TEXT("A")},
		{TEXT("dash"), TEXT("Maj"), TEXT("RB")},
		{TEXT("attack"), TEXT("Clic G"), TEXT("RT")},
		{TEXT("skill"), TEXT("Clic D"), TEXT("LT")},
		{TEXT("ultimate"), TEXT("E"), TEXT("Y")},
		{TEXT("interact"), TEXT("F"), TEXT("X")},
		{TEXT("open_offer"), TEXT("C"), TEXT("LB")},
		{TEXT("lock_target"), TEXT("A"), TEXT("R3")},
	};

	static FVector2D Point(const FBSFlatJson& Json, const FString& Key, const FVector2D& Fallback)
	{
		const TArray<float> N = Json.Numbers(Key);
		return N.Num() >= 2 ? FVector2D(static_cast<double>(N[0]), static_cast<double>(N[1])) : Fallback;
	}
}

void FBSTutorialModel::Reset(const FBSTutorialConfig& Config, const FBSTutorialKit& Kit)
{
	Goals.Reset();
	LastDone = FString();
	for (const FBSTutorialGoal& G : Config.Goals)
	{
		const bool bMissing = (!Kit.bSkill && G.Event == FString(TEXT("skill_used"))) || (!Kit.bUltimate && G.Event == FString(TEXT("ultimate_used")));
		if (!bMissing)
		{
			FBSTutorialGoal Fresh = G;
			Fresh.Progress = 0.f;
			Fresh.bDone = false;
			Goals.Add(Fresh);
		}
	}
}

bool FBSTutorialModel::Record(const FString& Event, float Amount)
{
	bool bNew = false;
	for (FBSTutorialGoal& G : Goals)
	{
		if (G.bDone || G.Event != Event)
		{
			continue;
		}
		G.Progress += Amount;
		if (G.Progress >= G.Amount)
		{
			G.bDone = true;
			LastDone = G.Id;
			bNew = true;
		}
	}
	return bNew;
}

int32 FBSTutorialModel::NumDone() const
{
	int32 N = 0;
	for (const FBSTutorialGoal& G : Goals)
	{
		N += G.bDone ? 1 : 0;
	}
	return N;
}

const FBSTutorialGoal* FBSTutorialModel::Goal(const FString& Id) const
{
	for (const FBSTutorialGoal& G : Goals)
	{
		if (G.Id == Id)
		{
			return &G;
		}
	}
	return nullptr;
}

const FBSTutorialGoal* FBSTutorialModel::Current() const
{
	for (const FBSTutorialGoal& G : Goals)
	{
		if (!G.bDone)
		{
			return &G;
		}
	}
	return nullptr;
}

FBSTutorialDrill::EStep FBSTutorialDrill::Step(float Dt, bool bActive)
{
	if (!bActive)
	{
		bWinding = false;
		Clock = 0.f;
		return EStep::None;
	}
	Clock += Dt;
	if (!bWinding && Clock >= Interval)
	{
		bWinding = true;
		Clock = 0.f;
		return EStep::Announce;
	}
	if (bWinding && Clock >= Windup)
	{
		bWinding = false;
		Clock = 0.f;
		return EStep::Strike;
	}
	return EStep::None;
}

bool BSTutorial::KnownEvent(const FString& Event)
{
	for (const TCHAR* const E : BSTutorialModelDetail::Events)
	{
		if (Event == FString(E))
		{
			return true;
		}
	}
	return false;
}

bool BSTutorial::Parse(const FBSFlatJson& Json, FBSTutorialConfig& Out, TArray<FString>& Errors)
{
	using BSTutorialModelDetail::Point;
	Out = FBSTutorialConfig();
	const int32 NumGoals = Json.ArrayNum(TEXT("checklist"));
	for (int32 I = 0; I < NumGoals; ++I)
	{
		const FString Row = FBSFlatJson::Key(TEXT("checklist"), I);
		FBSTutorialGoal G;
		G.Id = Json.TextOr(FBSFlatJson::Key(Row, FString(TEXT("id"))), FString());
		G.Label = Json.TextOr(FBSFlatJson::Key(Row, FString(TEXT("label"))), FString());
		G.Event = Json.TextOr(FBSFlatJson::Key(Row, FString(TEXT("event"))), FString());
		G.Amount = Json.NumberOr(FBSFlatJson::Key(Row, FString(TEXT("amount"))), 1.f);
		G.Actions = Json.Texts(FBSFlatJson::Key(Row, FString(TEXT("actions"))));
		if (KnownEvent(G.Event))
		{
			Out.Goals.Add(G);
		}
		else
		{
			Errors.Add(FString(TEXT("tutorial.json > checklist > ")) + G.Id + FString(TEXT(" : événement inconnu")));
		}
	}
	if (Out.Goals.Num() == 0)
	{
		Errors.Add(FString(TEXT("tutorial.json > checklist : vide")));
	}
	const int32 NumKeys = Json.ArrayNum(TEXT("keys"));
	for (int32 I = 0; I < NumKeys; ++I)
	{
		const FString Row = FBSFlatJson::Key(TEXT("keys"), I);
		FBSTutorialKeyRow K;
		K.Label = Json.TextOr(FBSFlatJson::Key(Row, FString(TEXT("label"))), FString());
		K.Actions = Json.Texts(FBSFlatJson::Key(Row, FString(TEXT("actions"))));
		Out.Keys.Add(K);
	}
	const int32 NumDummies = Json.ArrayNum(TEXT("dummies"));
	for (int32 I = 0; I < NumDummies; ++I)
	{
		Out.Dummies.Add(Point(Json, FBSFlatJson::Key(TEXT("dummies"), I), FVector2D(0.0, -6.0)));
	}
	if (Out.Dummies.Num() == 0)
	{
		Errors.Add(FString(TEXT("tutorial.json > dummies : vide")));
	}
	Out.ForgeLines = Json.Texts(TEXT("forge"));
	Out.CardLines = Json.Texts(TEXT("cards.lines"));
	Out.CardRarities = Json.Texts(TEXT("cards.rarities"));
	Out.RiftLines = Json.Texts(TEXT("rift.lines"));
	Out.Cards = Point(Json, TEXT("cards.position"), Out.Cards);
	Out.Rift = Point(Json, TEXT("rift.position"), Out.Rift);
	const FBSFlatReader Reader(Json, TEXT("tutorial.json"), Errors);
	Out.ZoneRadius = Reader.Num(TEXT("telegraph.radius"));
	Out.ZoneWindup = Reader.Num(TEXT("telegraph.windup"));
	Out.ZoneInterval = Reader.Num(TEXT("telegraph.interval"));
	return Out.Goals.Num() > 0;
}

bool BSTutorial::Dodged(const FVector2D& Center, const FVector2D& Hero, float RadiusM)
{
	const double Dx = Hero.X - Center.X;
	const double Dy = Hero.Y - Center.Y;
	return Dx * Dx + Dy * Dy > static_cast<double>(RadiusM) * static_cast<double>(RadiusM);
}

void BSTutorial::SetKeySource(FKeySource InSource) { BSTutorialModelDetail::KeySource = InSource; }

FString BSTutorial::KeyName(const FString& Action, bool bPad)
{
	for (const BSTutorialModelDetail::FKeyRow& Row : BSTutorialModelDetail::Keys)
	{
		if (Action != FString(Row.Action))
		{
			continue;
		}
		const FKeySource Source = BSTutorialModelDetail::KeySource;
		const FString Mine = Source != nullptr ? Source(Action, bPad) : FString();
		if (Mine == FString(TEXT("Clic gauche"))) { return FString(TEXT("Clic G")); }
		if (Mine == FString(TEXT("Clic droit"))) { return FString(TEXT("Clic D")); }
		return !Mine.IsEmpty() ? Mine : FString(bPad ? Row.Pad : Row.Board);
	}
	return FString();
}

FString BSTutorial::SpokenKey(const FString& Action, bool bPad)
{
	return BSKeyGlyph::Spoken(KeyName(Action, bPad), bPad ? BSKeyGlyph::EPad::Yes : BSKeyGlyph::EPad::No);
}

TArray<FString> BSTutorial::KeyNames(const TArray<FString>& Actions, bool bPad)
{
	TArray<FString> Out;
	for (const FString& Action : Actions)
	{
		const FString Name = KeyName(Action, bPad);
		if (!Name.IsEmpty() && !Out.Contains(Name))
		{
			Out.Add(Name);
		}
	}
	return Out;
}

EBSTutorialLesson BSTutorial::LessonOf(const FString& GoalId)
{
	if (GoalId == FString(TEXT("telegraph")))
	{
		return EBSTutorialLesson::Danger;
	}
	if (GoalId == FString(TEXT("card")))
	{
		return EBSTutorialLesson::Reward;
	}
	return GoalId == FString(TEXT("rift")) ? EBSTutorialLesson::Rift : EBSTutorialLesson::Kit;
}

FBSMenuColor BSTutorial::LessonColor(EBSTutorialLesson Lesson)
{
	switch (Lesson)
	{
	case EBSTutorialLesson::Danger:
		return BSMenuTint::Red;
	case EBSTutorialLesson::Reward:
		return BSMenuTint::GoldLight;
	case EBSTutorialLesson::Rift:
		return FBSMenuColor::Hex(0xA45CFF);
	case EBSTutorialLesson::Kit:
		break;
	}
	return BSMenuTint::SteelLight;
}

FString FBSTutorialMoves::Read(const FString& Tag, bool bReturnCut, int32 Dummy, float Now)
{
	const bool bSameSwing = Struck.Num() > 0 && Tag == LastTag && Now - LastAt <= SameSwingS && !Struck.Contains(Dummy);
	if (!bSameSwing)
	{
		const TArray<FString> Links = Moves.Read(Tag, bReturnCut, Now);
		LastTag = Tag;
		LastName = Links.Num() > 0 ? Links[0] : Tag; // le rappel de lame, lu en premier, l'emporte
		LastAt = Now;
		Struck.Reset();
	}
	Struck.Add(Dummy);
	return LastName;
}

TArray<FString> BSTutorial::EventsOfHit(const FString& Tag)
{
	TArray<FString> Out;
	Out.Add(FString(TEXT("dummy_hit")));
	if (Tag == FString(TEXT("finisher")) || Tag == FString(TEXT("moulinet")))
	{
		Out.Add(FString(TEXT("combo_finisher")));
	}
	return Out;
}

bool BSTutorial::ClosesCombo(int32 Step, bool bFinisher, double DistanceM, float AimOffDeg)
{
	return (bFinisher || Step == 2) && DistanceM <= static_cast<double>(ComboNearM) && FMath::Abs(AimOffDeg) <= ComboAimDeg;
}

bool BSTutorial::IsUnset(const FString& KeyLabel) { return KeyLabel == FString(TEXT("à régler")); }

FString BSTutorial::MissedPhrase(const FBSMenuTexts& Texts, bool bPad)
{
	const FString Dash = KeyName(TEXT("dash"), bPad);
	return IsUnset(Dash) ? BS_TR("Touché  ·  sors de la zone rouge avant l'impact") : Texts.Format(TEXT("cue.telegraph_missed"), {SpokenKey(TEXT("dash"), bPad)});
}

FString BSTutorial::Phrase(const FBSMenuTexts& Texts, const FString& Key)
{
	struct FRow
	{
		const TCHAR* Key;
		const TCHAR* Text;
	};
	static const FRow Rows[] = {
		{TEXT("tuto.checklist_title"), BS_N("Tutoriel · %s   %d / %d")},
		{TEXT("tuto.done"), BS_N("Tutoriel terminé !")},
		{TEXT("tuto.rift.reward"), BS_N("Si tu survis, tu gagnes de l'or, de la poussière de Faille et une carte rare ou mieux.")},
		{TEXT("practice.sheet.dps"), BS_N("dégâts/s · 5 s")}};
	for (const FRow& Row : Rows)
	{
		if (Key == FString(Row.Key)) { return BSLangue::Tr(FString(Row.Text)); }
	}
	return Texts.Get(Key);
}

FString BSTutorial::ReservePhrase(bool bPad)
{
	const FString Open = KeyName(TEXT("open_offer"), bPad);
	return IsUnset(Open) ? BS_N("Tes prochaines cartes t'attendront. Donne une touche à la réserve dans les options.")
		: BS_PACK("Tes prochaines cartes t'attendront ici. [%s] les ouvre quand tu veux, même en plein combat.", SpokenKey(TEXT("open_offer"), bPad));
}

FString BSTutorial::CardPhrase(const FBSMenuTexts& Texts, const FString& Key, bool bReserve, bool bPad)
{
	if (bReserve && Key == FString(TEXT("tuto.cards.what")))
	{
		const FString Open = KeyName(TEXT("open_offer"), bPad);
		if (IsUnset(Open))
		{
			return BS_TR("Chaque niveau gagné met 3 cartes en réserve, mais aucune touche ne les ouvre. Le cadre et les segments donnent la rareté.");
		}
		return BS_SAY("Chaque niveau gagné met 3 cartes en réserve. Appuie sur [%s] quand tu veux : tu en gardes une. Le cadre et les segments donnent la rareté.",
			SpokenKey(TEXT("open_offer"), bPad));
	}
	return Phrase(Texts, Key);
}

FString BSTutorial::Emblem(const FBSFlatJson& Art, const FString& Id, const FString& Family, const FString& Hero, const FString& Kit)
{
	FString Key = Art.TextOr(FString(TEXT("items.")) + Id, FString());
	if (Key.IsEmpty() && !Hero.IsEmpty())
	{
		Key = Kit.IsEmpty() ? Hero : Hero + FString(TEXT("_")) + Kit;
	}
	if (Key.IsEmpty() && !Family.IsEmpty())
	{
		Key = Art.TextOr(FString(TEXT("families.")) + Family, Family);
	}
	if (Key.IsEmpty())
	{
		Key = Art.TextOr(TEXT("fallback"), TEXT("defaut"));
	}
	return BSCardArt::File(Art, Key);
}

TArray<FBSMenuPicked> BSTutorial::SampleCards(const FBSFlatJson& Loot, const FBSFlatJson& Art, const FString& HeroId, const TArray<FString>& Rarities)
{
	TArray<FBSMenuPicked> Out;
	const int32 NumItems = Loot.ArrayNum(TEXT("items"));
	for (const FString& Rarity : Rarities)
	{
		for (int32 I = 0; I < NumItems; ++I)
		{
			const FString Row = FBSFlatJson::Key(TEXT("items"), I);
			auto Get = [&Loot, &Row](const TCHAR* Field) { return Loot.TextOr(FBSFlatJson::Key(Row, FString(Field)), FString()); };
			if (Get(TEXT("rarity")) != Rarity)
			{
				continue;
			}
			const FString Hero = Get(TEXT("hero"));
			const FString Special = Get(TEXT("special"));
			const bool bOtherHero = !Hero.IsEmpty() && Hero != HeroId;
			if (bOtherHero || (!Special.IsEmpty() && Loot.TextOr(FString(TEXT("special_heroes.")) + Special, HeroId) != HeroId))
			{
				continue;
			}
			FBSMenuPicked P;
			P.Id = Get(TEXT("id"));
			P.Name = BSLangue::Tr(Get(TEXT("name")));
			P.Rarity = Rarity;
			P.Description = BSLangue::ShowLines(Get(TEXT("description")));
			P.Special = Special;
			P.Kit = Get(TEXT("kit"));
			P.Emblem = Emblem(Art, P.Id, Get(TEXT("family")), Hero, P.Kit);
			P.Ground = Art.TextOr(TEXT("ground"), FString());
			P.bAugment = !P.Kit.IsEmpty();
			const FString Stats = Row + FString(TEXT(".stats."));
			const auto Split = [&P](const FString& Key)
			{
				FString Word;
				for (int32 N = 0; N <= Key.Len(); ++N)
				{
					const FString Ch = N < Key.Len() ? Key.Mid(N, 1) : FString(TEXT("_"));
					if (Ch != FString(TEXT("_"))) { Word += Ch; }
					else if (!Word.IsEmpty()) { P.Tokens.Add(Word); Word = FString(); }
				}
			};
			for (const FBSFlatJson::FEntry& Entry : Loot.Entries)
			{
				if (Entry.Key.StartsWith(Stats)) { Split(Entry.Key.Mid(Stats.Len(), Entry.Key.Len() - Stats.Len())); }
			}
			Split(P.Special);
			Out.Add(P);
			break;
		}
	}
	return Out;
}

FString BSTutorial::ComboText(const FBSMenuTexts& Texts, const FString& Kind, bool bPad)
{
	return ComboTextFor(Texts, Kind, SpokenKey(TEXT("attack"), bPad));
}

FString BSTutorial::ComboTextFor(const FBSMenuTexts& Texts, const FString& Kind, const FString& Attack)
{
	struct FRow
	{
		const TCHAR* Kind;
		const TCHAR* Text;
		/** Action dont la touche remplit le texte ; vide : aucune. */
		const TCHAR* Action;
	};
	// hub.gd > _show_combo_cue : les autres repères se lisent déjà dans l'effet
	static const FRow Rows[] = {
		{TEXT("dash_followup"), TEXT("hub.percee_touchee_pour_enchainer"), TEXT("attack")},
		{TEXT("plunge_followup"), TEXT("hub.plongee_touchee_apres_la"), TEXT("attack")},
		{TEXT("return_cut_ready"), TEXT("hub.lame_receptionnee_maintenant"), TEXT("attack")},
		{TEXT("return_cut_spent"), TEXT("hub.charge_de_rappel_utilisee"), TEXT("")},
		{TEXT("charge_ready"), TEXT("cue.charge_ready"), TEXT("attack")},
		{TEXT("charge_full"), TEXT("cue.charge_full"), TEXT("")},
		{TEXT("charge_followup"), TEXT("cue.charge_followup"), TEXT("attack")},
		{TEXT("perfect_guard"), TEXT("cue.perfect_guard"), TEXT("")},
		{TEXT("esquive_lue"), TEXT("cue.read_dodge"), TEXT("")},
		// Frappe au rebond, propre à Unreal : un texte absent des traductions est rendu tel quel (FBSMenuTexts::Get)
		{TEXT("rebound_hint"), BS_N("FRAPPE AU REBOND  ·  un seul [%s], juste après l'impact : ton arme chauffe"), TEXT("attack")},
		{TEXT("rebound"), BS_N("CLIC JUSTE  ·  ton arme chauffe"), TEXT("")},
		{TEXT("rebound_full"), BS_N("ARME BRÛLANTE  ·  finis ton combo : c'est la Trempe"), TEXT("")},
		{TEXT("rebound_temper"), BS_N("TREMPE  ·  toute la chaleur dans un seul coup"), TEXT("")},
		{TEXT("rebound_lost"), BS_N("CHALEUR PERDUE  ·  un seul [%s], juste après l'impact"), TEXT("attack")},
		{TEXT("rush_tired"), BS_N("DASH ESSOUFFLÉ  ·  alterne avec ton combo, il revient en 3 s"), TEXT("")},
		{TEXT("echo_ripe"), BS_N("ÉCHO MÛR  ·  rappelle-la maintenant : il frappe bien plus fort"), TEXT("")},
		{TEXT("second_wind"), TEXT("cue.second_wind"), TEXT("")},
		{TEXT("second_wind_ready"), TEXT("cue.second_wind_ready"), TEXT("")}};
	for (const FRow& Row : Rows)
	{
		if (Kind == FString(Row.Kind))
		{
			const FString Action(Row.Action);
			return Action.IsEmpty() ? Texts.Get(Row.Text) : Texts.Format(Row.Text, {Attack});
		}
	}
	return FString();
}
