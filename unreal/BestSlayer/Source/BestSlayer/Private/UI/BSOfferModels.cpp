#include "UI/BSOfferModels.h"

namespace
{
	/** Règles d'étiquettes, dans l'ordre d'affichage (`levelup_model.gd > TAG_RULES`). */
	/** Mots d'une règle, terminés par nullptr. */
	struct FTagRule { EBSCardTag Tag; const TCHAR* Words[8]; };
	const FTagRule GTagRules[] = {
		{EBSCardTag::Fire, {TEXT("burn"), TEXT("fire"), TEXT("braise"), TEXT("blast"), nullptr}},
		{EBSCardTag::Lightning, {TEXT("lightning"), TEXT("shock"), TEXT("chain"), TEXT("overcharge"), nullptr}},
		{EBSCardTag::Rift, {TEXT("rift"), TEXT("void"), TEXT("faille"), TEXT("echo"), nullptr}},
		{EBSCardTag::Skill, {TEXT("skill"), TEXT("ult"), TEXT("seisme"), TEXT("rempart"), TEXT("ram"), nullptr}},
		{EBSCardTag::Defense, {TEXT("health"), TEXT("armor"), TEXT("heal"), TEXT("guard"), TEXT("vampire"), TEXT("breath"), nullptr}},
		{EBSCardTag::Crit, {TEXT("crit"), nullptr}},
		{EBSCardTag::Mobility, {TEXT("move"), TEXT("dash"), TEXT("runner"), nullptr}},
		{EBSCardTag::Attack, {TEXT("damage"), TEXT("attack"), TEXT("blade"), TEXT("crescent"), TEXT("recall"), TEXT("boomerang"), TEXT("finisher"), nullptr}},
		{EBSCardTag::Loot, {TEXT("luck"), TEXT("xp"), TEXT("pickup"), TEXT("gold"), nullptr}},
	};
}

// --- Formules ----------------------------------------------------------------------------------------------------

EBSRarity BSOfferMath::RarityFromId(const FString& Id)
{
	if (Id == FString(TEXT("rare"))) return EBSRarity::Rare;
	if (Id == FString(TEXT("super_rare"))) return EBSRarity::SuperRare;
	if (Id == FString(TEXT("epique"))) return EBSRarity::Epique;
	if (Id == FString(TEXT("legendaire"))) return EBSRarity::Legendaire;
	if (Id == FString(TEXT("unique"))) return EBSRarity::Unique;
	return EBSRarity::Commun;
}

int32 BSOfferMath::RarityRank(EBSRarity R)
{
	return static_cast<int32>(R);
}

EBSRarity BSOfferMath::BestRarity(const TArray<FBSOfferCard>& Cards)
{
	EBSRarity Best = EBSRarity::Commun;
	for (const FBSOfferCard& C : Cards)
	{
		if (RarityRank(C.Rarity) > RarityRank(Best))
		{
			Best = C.Rarity;
		}
	}
	return Best;
}

TArray<EBSCardTag> BSOfferMath::TagsFor(const FBSOfferCard& Card, int32 MaxTags)
{
	TArray<EBSCardTag> Out;
	if (Card.bHeroAugment)
	{
		if (Card.KitPiece == FString(TEXT("attack"))) { Out.Add(EBSCardTag::KitAttack); return Out; }
		if (Card.KitPiece == FString(TEXT("skill"))) { Out.Add(EBSCardTag::KitSkill); return Out; }
		if (Card.KitPiece == FString(TEXT("ultimate"))) { Out.Add(EBSCardTag::KitUltimate); return Out; }
		if (Card.KitPiece == FString(TEXT("passive"))) { Out.Add(EBSCardTag::KitPassive); return Out; }
	}
	for (const FTagRule& Rule : GTagRules)
	{
		if (Out.Num() >= MaxTags)
		{
			break;
		}
		bool bHit = false;
		for (const FString& Token : Card.Tokens)
		{
			for (int32 W = 0; Rule.Words[W] != nullptr; ++W)
			{
				if (Token == FString(Rule.Words[W]))
				{
					bHit = true;
					break;
				}
			}
			if (bHit)
			{
				break;
			}
		}
		if (bHit)
		{
			Out.Add(Rule.Tag);
		}
	}
	return Out;
}

bool BSOfferMath::OfferUnlocked(float SinceOpen, float SinceLastPress, float MinS, float QuietS, float MaxS)
{
	if (SinceOpen < MinS)
	{
		return false;
	}
	if (SinceOpen >= MaxS)
	{
		return true;
	}
	return SinceLastPress >= QuietS;
}

// --- Stick -------------------------------------------------------------------------------------------------------

int32 FBSStickStepper::Step(float Value, float Dt, const FBSHudTuning& T)
{
	const float Mag = FMath::Abs(Value);
	const int32 Sign = Value > 0.f ? 1 : (Value < 0.f ? -1 : 0);
	if (Mag < T.StickRearm || (Dir != 0 && Sign != Dir))
	{
		Dir = 0;
		HeldS = 0.f;
	}
	if (Dir == 0)
	{
		if (Mag < T.StickDeadzone)
		{
			return 0;
		}
		Dir = Sign;
		HeldS = 0.f;
		NextS = T.StickRepeatDelay;
		return Dir;
	}
	HeldS += Dt;
	if (HeldS >= NextS)
	{
		NextS += T.StickRepeatEvery;
		return Dir;
	}
	return 0;
}

// --- File d'offres -----------------------------------------------------------------------------------------------

void FBSOfferQueue::Enqueue(EBSOfferKind Kind, int32 Level)
{
	FEntry E{Kind, Level};
	if (Kind == EBSOfferKind::Boss)
	{
		int32 At = 0;
		while (At < Queue.Num() && Queue[At].Kind == EBSOfferKind::Boss)
		{
			++At;
		}
		Queue.Insert(E, At);
	}
	else
	{
		Queue.Add(E);
	}
	++BatchTotalCount;
}

bool FBSOfferQueue::OpenNext()
{
	if (bOpen || Queue.Num() == 0)
	{
		return bOpen;
	}
	Current = Queue[0];
	Queue.RemoveAt(0);
	bOpen = true;
	Cards.Reset();
	Sel = 0;
	OpenAge = 0.f;
	OpenedFor = 0.f;
	SinceLastPress = 1.0e9f;
	bUnlocked = false;
	bPressedLocked = false;
	return true;
}

void FBSOfferQueue::Skip()
{
	bOpen = false;
	Cards.Reset();
	++BatchDone;
}

void FBSOfferQueue::SetCards(const TArray<FBSOfferCard>& InCards)
{
	if (!bOpen)
	{
		return;
	}
	if (Cards.Num() == 0 && InCards.Num() > 0)
	{
		// Le verrou et l'apparition comptent depuis l'arrivée des cartes, pas depuis l'ouverture (serveur lent)
		OpenAge = 0.f;
		SinceLastPress = 1.0e9f;
		bUnlocked = false;
		bPressedLocked = false;
	}
	Cards = InCards;
	Sel = FMath::Clamp(Sel, 0, FMath::Max(Cards.Num() - 1, 0));
}

void FBSOfferQueue::Tick(float Dt)
{
	if (!bOpen)
	{
		return;
	}
	OpenedFor += Dt;
	if (!HasCards())
	{
		return;
	}
	OpenAge += Dt;
	SinceLastPress += Dt;
	if (!bUnlocked && BSOfferMath::OfferUnlocked(OpenAge, SinceLastPress, Tuning.OfferLockMin, Tuning.OfferLockQuiet, Tuning.OfferLockMax))
	{
		bUnlocked = true;
	}
}

void FBSOfferQueue::NotePress()
{
	if (bOpen && !bUnlocked)
	{
		SinceLastPress = 0.f;
		bPressedLocked = HasCards();
	}
}

float FBSOfferQueue::LockProgress() const
{
	if (bUnlocked)
	{
		return 1.f;
	}
	if (!HasCards())
	{
		return 0.f;
	}
	// Deux chemins vers l'ouverture : (Min écoulé ET Quiet sans appui) ou Max écoulé ; on montre le plus avancé
	const float Calm = FMath::Min(OpenAge / FMath::Max(Tuning.OfferLockMin, 0.001f), FMath::Min(SinceLastPress / FMath::Max(Tuning.OfferLockQuiet, 0.001f), 1.f));
	const float Cap = OpenAge / FMath::Max(Tuning.OfferLockMax, 0.001f);
	return FMath::Clamp(FMath::Max(Calm, Cap), 0.f, 1.f);
}

int32 FBSOfferQueue::MoveSelection(int32 Step)
{
	Sel = Cards.Num() <= 0 ? 0 : FMath::Clamp(Sel + Step, 0, Cards.Num() - 1);
	return Sel;
}

void FBSOfferQueue::SetSelected(int32 Index)
{
	if (Cards.IsValidIndex(Index))
	{
		Sel = Index;
	}
}

int32 FBSOfferQueue::Choose(int32 Index)
{
	if (!IsUnlocked() || !Cards.IsValidIndex(Index))
	{
		return -1;
	}
	Decisions.Add(OpenAge);
	bOpen = false;
	Cards.Reset();
	++BatchDone;
	if (Queue.Num() == 0)
	{
		BatchDone = 0;
		BatchTotalCount = 0;
	}
	return Index;
}

void FBSOfferQueue::Clear()
{
	Queue.Reset();
	Cards.Reset();
	bOpen = false;
	BatchDone = 0;
	BatchTotalCount = 0;
}

float FBSOfferQueue::AverageDecisionSeconds() const
{
	if (Decisions.Num() == 0)
	{
		return 0.f;
	}
	float Sum = 0.f;
	for (float S : Decisions)
	{
		Sum += S;
	}
	return Sum / static_cast<float>(Decisions.Num());
}
