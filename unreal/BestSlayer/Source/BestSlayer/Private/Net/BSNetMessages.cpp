#include "Net/BSNetMessages.h"

#include "Core/BSLangue.h"
#include "Hero/Common/BSFlatJson.h"
#include "Net/BSNetWire.h"

namespace BSNetMessagesImpl
{
	constexpr int32 NameMax = 64;

	/** Nombre d'éléments d'une liste, borné. */
	int32 Count(FBSNetReader& R, int32 Max)
	{
		const int32 N = R.U16();
		if (N > Max)
		{
			R.Fail();
			return 0;
		}
		return R.Ok() ? N : 0;
	}

	/** Premiers segments distincts des clés, dans l'ordre du fichier. */
	TArray<FString> RootKeys(const FBSFlatJson& Json, const FString& Prefix)
	{
		TArray<FString> Out;
		for (const FBSFlatJson::FEntry& E : Json.Entries)
		{
			if (!E.Key.StartsWith(*Prefix))
			{
				continue;
			}
			const TCHAR* S = *E.Key;
			int32 End = Prefix.Len();
			while (End < E.Key.Len() && S[End] != TEXT('.'))
			{
				++End;
			}
			const FString Id = E.Key.Mid(Prefix.Len(), End - Prefix.Len());
			if (End < E.Key.Len() && !Out.Contains(Id))   // « . » après : c'est un objet, pas une valeur seule
			{
				Out.Add(Id);
			}
		}
		return Out;
	}

	template <typename T>
	bool SameList(const TArray<T>& A, const TArray<T>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 I = 0; I < A.Num(); ++I)
		{
			if (!(A[I] == B[I]))
			{
				return false;
			}
		}
		return true;
	}

	float Positive(FBSNetReader& R) { return FMath::Max(R.F32(), 0.f); }
}

bool FBSNetCatalog::Load(const FBSFlatJson& MapsJson, const FBSFlatJson& Waves, const FBSFlatJson& Hud, TArray<FString>& Errors)
{
	const int32 Before = Errors.Num();
	Heroes = { FString(TEXT("fantassin")), FString(TEXT("severe")), FString(TEXT("demain_9")), FString(TEXT("breche")) };
	Modes = { FString(TEXT("complete")), FString(TEXT("tranche")), Pvp() };
	Difficulties = BSNetMessagesImpl::RootKeys(Waves, FString(TEXT("difficulties.")));
	Maps.Reset();
	for (const FString& Id : BSNetMessagesImpl::RootKeys(MapsJson, FString(TEXT("maps."))))
	{
		if (MapsJson.BoolOr(FBSFlatJson::Key(FBSFlatJson::Key(FString(TEXT("maps")), Id), FString(TEXT("online"))), false) && Id != Pvp())
		{
			Maps.Add(Id);
		}
	}
	DefaultMap = MapsJson.TextOr(FString(TEXT("default")), FString());
	SignalCooldownMs = FMath::RoundToInt(Hud.NumberOr(FString(TEXT("team_signal.cooldown_s")), 0.6f) * 1000.f);
	SignalBoundM = static_cast<double>(Hud.NumberOr(FString(TEXT("team_signal.bound_m")), 300.f));
	if (Difficulties.Num() == 0)
	{
		Errors.Add(FString(TEXT("arena_waves.json > difficulties : aucune difficulté")));
	}
	if (!Maps.Contains(DefaultMap))
	{
		Errors.Add(FString(TEXT("arena_maps.json > default : arène absente du jeu en ligne")));
	}
	return Errors.Num() == Before;
}

void FBSNetCatalog::LoadTrials(const FBSFlatJson& Mutators)
{
	Trials.Reset();
	for (const FString& Id : BSNetMessagesImpl::RootKeys(Mutators, FString(TEXT("mutators."))))
	{
		if (Mutators.NumberOr(FString(TEXT("mutators.")) + Id + TEXT(".epreuve"), 0.f) > 0.f && Trials.Num() < 255) { Trials.Add(Id); }
	}
}

void FBSNetOptions::Tidy(const FBSNetCatalog& Catalog)
{
	TArray<FString> Kept;
	for (const FString& Id : Catalog.Trials)
	{
		if (!IsPvp() && Trials.Contains(Id)) { Kept.Add(Id); }
	}
	Trials = Kept;
}

FString FBSNetOptions::TrialText() const
{
	FString Out;
	for (const FString& Id : Trials) { Out = Out.IsEmpty() ? Id : Out + FString(TEXT(",")) + Id; }
	return Out;
}

void FBSNetOptions::SetTrialText(const FString& Text)
{
	Trials.Reset();
	int32 From = 0;
	for (int32 At = 0; At <= Text.Len(); ++At)
	{
		if (At < Text.Len() && Text.Mid(At, 1) != TEXT(",")) { continue; }
		if (At > From) { Trials.Add(Text.Mid(From, At - From)); }
		From = At + 1;
	}
}

void FBSNetOptions::Write(FBSNetWriter& W) const
{
	W.Text(Mode);
	W.Text(Difficulty);
	W.Text(Map);
	W.U8(Trials.Num());
	for (const FString& Id : Trials) { W.Text(Id); }
}

void FBSNetOptions::Read(FBSNetReader& R)
{
	Mode = R.Text(BSNetMessagesImpl::NameMax);
	Difficulty = R.Text(BSNetMessagesImpl::NameMax);
	Map = R.Text(BSNetMessagesImpl::NameMax);
	Trials.Reset();
	const int32 Num = R.U8();
	for (int32 I = 0; I < Num && R.Ok(); ++I) { Trials.Add(R.Text(BSNetMessagesImpl::NameMax)); }
}

bool FBSNetOptions::Valid(const FBSNetCatalog& Catalog) const
{
	return Catalog.Modes.Contains(Mode) && Catalog.Difficulties.Contains(Difficulty)
		&& (IsPvp() ? Map == FBSNetCatalog::Pvp() : Catalog.Maps.Contains(Map));
}

// --- Salon -----------------------------------------------------------------------------------------------------------

const FBSNetPlayer* FBSNetLobby::Find(int32 Slot) const
{
	for (const FBSNetPlayer& P : Players)
	{
		if (P.Slot == Slot)
		{
			return &P;
		}
	}
	return nullptr;
}

FBSNetPlayer* FBSNetLobby::Find(int32 Slot)
{
	for (FBSNetPlayer& P : Players)
	{
		if (P.Slot == Slot)
		{
			return &P;
		}
	}
	return nullptr;
}

bool FBSNetLobby::AllReady() const
{
	for (const FBSNetPlayer& P : Players)
	{
		if (P.Slot != 1 && !P.bReady && !P.bBot)
		{
			return false;
		}
	}
	return true;
}

FString BSNetName::Clean(const FString& Typed)
{
	const auto IsHidden = [](int32 Code)
	{
		// Les accolades sont les marques des phrases de fr.po : un nom ne doit pas en remplir une
		return Code < 0x20 || Code == 0x7F || Code == 0x7B || Code == 0x7D || (sizeof(TCHAR) > 1
			&& ((Code >= 0x80 && Code < 0xA0) || (Code >= 0x200B && Code <= 0x200F) || (Code >= 0x2028 && Code <= 0x202E)
				|| (Code >= 0x2060 && Code <= 0x206F) || Code == 0xFEFF));
	};
	FString Out;
	const TCHAR* Chars = *Typed;
	bool bGap = false;
	int32 Last = 0;
	for (int32 I = 0; I < Typed.Len() && Out.Len() < MaxLen; ++I)
	{
		const int32 Code = static_cast<int32>(Chars[I]) & (sizeof(TCHAR) == 1 ? 0xFF : 0xFFFF);
		if (Code == 0x20 || Code == 0x09)
		{
			bGap = Out.Len() > 0;
			continue;
		}
		if (IsHidden(Code))
		{
			continue;
		}
		if (bGap && Out.Len() + 1 >= MaxLen)
		{
			break;
		}
		const TCHAR One[2] = { Chars[I], static_cast<TCHAR>(0) };
		Out = bGap ? Out + FString(TEXT(" ")) + FString(One) : Out + FString(One);
		bGap = false;
		Last = Code;
	}
	// Première moitié d'un caractère double restée seule au bord de la coupe
	return sizeof(TCHAR) > 1 && Last >= 0xD800 && Last < 0xDC00 ? Out.Mid(0, Out.Len() - 1) : Out;
}

FString BSNetName::Shown(const FString& Name, int32 Slot)
{
	return Name.IsEmpty() ? BS_SAY("J%d", Slot) : Name;
}

void FBSNetLobby::Write(FBSNetWriter& W) const
{
	W.U8(MaxPlayers);
	Options.Write(W);
	W.U8(Players.Num());
	for (const FBSNetPlayer& P : Players)
	{
		W.U8(P.Slot);
		W.Text(P.HeroId);
		W.Text(P.Name);
		W.Bool(P.bReady);
	}
}

void FBSNetLobby::Read(FBSNetReader& R, const FBSNetCatalog& Catalog, int32 MaxAllowed)
{
	FBSNetLobby Next;
	Next.MaxPlayers = FMath::Clamp(R.U8(), 1, MaxAllowed);
	Next.Options.Read(R);
	const int32 Num = R.U8();
	for (int32 I = 0; I < Num && R.Ok(); ++I)
	{
		FBSNetPlayer P;
		P.Slot = R.U8();
		P.HeroId = R.Text(BSNetMessagesImpl::NameMax);
		P.Name = BSNetName::Clean(R.Text(64));
		P.bReady = R.Bool();
		if (P.Slot >= 1 && P.Slot <= MaxAllowed && Catalog.ValidHero(P.HeroId) && Next.Find(P.Slot) == nullptr)
		{
			Next.Players.Add(P);
		}
	}
	if (!R.Done())
	{
		R.Fail();
		return;
	}
	Next.Options.Tidy(Catalog);
	if (!Next.Options.Valid(Catalog))
	{
		Next.Options = Options;
	}
	Next.Players.Sort([](const FBSNetPlayer& A, const FBSNetPlayer& B) { return A.Slot < B.Slot; });
	*this = Next;
}

void FBSNetLobby::FillWithBots(int32 Count, const TArray<FString>& BotHeroes)
{
	int32 Given = 0;
	for (int32 Slot = 1; Slot <= Count && BotHeroes.Num() > 0; ++Slot)
	{
		if (Find(Slot) == nullptr)
		{
			FBSNetPlayer P;
			P.Slot = Slot;
			P.HeroId = BotHeroes[Given % BotHeroes.Num()];
			P.bBot = true;
			Players.Add(P);
			++Given;
		}
	}
	Players.Sort([](const FBSNetPlayer& A, const FBSNetPlayer& B) { return A.Slot < B.Slot; });
}

// --- Départ ----------------------------------------------------------------------------------------------------------

void FBSNetSetup::Write(FBSNetWriter& W, int32 ForSlot) const
{
	W.I32(Seed);
	W.I32(RunKey);
	Options.Write(W);
	W.U8(ForSlot);
	W.U8(Players.Num());
	for (const FBSNetPlayer& P : Players)
	{
		W.U8(P.Slot);
		W.Text(P.HeroId);
		W.Bool(P.bBot);
	}
}

bool FBSNetSetup::Read(FBSNetReader& R, const FBSNetCatalog& Catalog, int32 ExpectedSlot, int32 MaxAllowed)
{
	*this = FBSNetSetup();
	Seed = R.I32();
	RunKey = R.I32();
	Options.Read(R);
	Options.Tidy(Catalog);
	MySlot = R.U8();
	const int32 Num = R.U8();
	bool bOk = Num <= MaxAllowed && MySlot == ExpectedSlot && Options.Valid(Catalog);
	bool bMine = false;
	TArray<int32> Seen;
	for (int32 I = 0; I < Num && bOk && R.Ok(); ++I)
	{
		FBSNetPlayer P;
		P.Slot = R.U8();
		P.HeroId = R.Text(BSNetMessagesImpl::NameMax);
		P.bBot = R.Bool();
		bOk = P.Slot >= 1 && P.Slot <= MaxAllowed && !Seen.Contains(P.Slot) && Catalog.ValidHero(P.HeroId)
			&& (!P.bBot || (Options.IsPvp() && P.Slot != ExpectedSlot));
		bMine = bMine || P.Slot == ExpectedSlot;
		Seen.Add(P.Slot);
		Players.Add(P);
	}
	return bOk && bMine && R.Done();
}

// --- Objets et héros -------------------------------------------------------------------------------------------------

void FBSNetCard::Write(FBSNetWriter& W) const
{
	W.Text(Id);
	if (!IsUnique())
	{
		W.Bool(bAltered);
	}
	if (!IsWhole())
	{
		return;
	}
	W.Text(Name);
	W.Text(Special);
	W.Text(Family);
	W.I32(Budget);
	W.U8(Stats.Num());
	for (const FStat& S : Stats)
	{
		W.Text(S.Key);
		W.F32(S.Value);
	}
}

void FBSNetCard::Read(FBSNetReader& R)
{
	*this = FBSNetCard();
	Id = R.Text(BSNetMessagesImpl::NameMax);
	if (Id.IsEmpty())
	{
		R.Fail();
		return;
	}
	bAltered = !IsUnique() && R.Bool();
	if (!IsWhole())
	{
		return;
	}
	Name = R.Text(96);
	Special = R.Text(BSNetMessagesImpl::NameMax);
	Family = R.Text(BSNetMessagesImpl::NameMax);
	Budget = R.I32();
	const int32 Num = R.U8();
	if (Num > 16)
	{
		R.Fail();
		return;
	}
	for (int32 I = 0; I < Num && R.Ok(); ++I)
	{
		FStat S;
		S.Key = R.Text(BSNetMessagesImpl::NameMax);
		S.Value = R.F32();
		Stats.Add(S);
	}
}

void BSNetCards::Write(FBSNetWriter& W, const TArray<FBSNetCard>& Items)
{
	const int32 Num = FMath::Min(Items.Num(), FBSNetHeroSave::ItemsMax);
	W.U16(Num);
	for (int32 I = 0; I < Num; ++I)
	{
		Items[I].Write(W);
	}
}

bool BSNetCards::Read(FBSNetReader& R, TArray<FBSNetCard>& Out)
{
	Out.Reset();
	const int32 Num = BSNetMessagesImpl::Count(R, FBSNetHeroSave::ItemsMax);
	for (int32 I = 0; I < Num && R.Ok(); ++I)
	{
		FBSNetCard Card;
		Card.Read(R);
		Out.Add(Card);
	}
	return R.Ok();
}

TArray<FBSNetCard> BSNetCards::Missing(const TArray<FString>& HaveIds, const TArray<FBSNetCard>& Items)
{
	TArray<FString> Left = HaveIds;
	TArray<FBSNetCard> Out;
	for (const FBSNetCard& Card : Items)
	{
		int32 At = Left.Num() - 1;
		while (At >= 0 && Left[At] != Card.Id) { --At; }
		if (At < 0)
		{
			Out.Add(Card);
		}
		else
		{
			Left.RemoveAt(At);
		}
	}
	return Out;
}

void FBSNetRun::Write(FBSNetWriter& W) const
{
	W.I32(Wave);
	W.I32(Kills);
	W.I32(Damage);
	W.I32(Level);
	W.I32(RespawnsUsed);
	W.F32(DurationS);
	W.I32(MaxStreak);
	W.I32(BossesKilled);
	W.F32(BestBossS);
	W.U8(Killer);
	W.U8(Bosses);
	W.U8(Stamps);
}

void FBSNetRun::Read(FBSNetReader& R)
{
	Wave = FMath::Max(R.I32(), 0);
	Kills = FMath::Max(R.I32(), 0);
	Damage = FMath::Max(R.I32(), 0);
	Level = FMath::Max(R.I32(), 0);
	RespawnsUsed = FMath::Max(R.I32(), 0);
	DurationS = BSNetMessagesImpl::Positive(R);
	MaxStreak = FMath::Max(R.I32(), 0);
	BossesKilled = FMath::Max(R.I32(), 0);
	BestBossS = BSNetMessagesImpl::Positive(R);
	Killer = R.U8();
	Bosses = R.U8();
	Stamps = R.U8();
}

bool FBSNetRun::operator==(const FBSNetRun& O) const
{
	return Wave == O.Wave && Kills == O.Kills && Damage == O.Damage && Level == O.Level && RespawnsUsed == O.RespawnsUsed
		&& DurationS == O.DurationS && MaxStreak == O.MaxStreak && BossesKilled == O.BossesKilled && BestBossS == O.BestBossS
		&& Killer == O.Killer && Bosses == O.Bosses && Stamps == O.Stamps;
}

void FBSNetHeroSave::Write(FBSNetWriter& W) const
{
	W.F32(Health);
	W.F32(Ult);
	W.F32(SkillCd);
	W.F32(GuardArmor);
	W.I32(BreathKills);
	W.F32(PlayedS);
	BSNetCards::Write(W, Items);
}

void FBSNetHeroSave::Read(FBSNetReader& R)
{
	*this = FBSNetHeroSave();
	Health = BSNetMessagesImpl::Positive(R);
	Ult = BSNetMessagesImpl::Positive(R);
	SkillCd = BSNetMessagesImpl::Positive(R);
	GuardArmor = BSNetMessagesImpl::Positive(R);
	BreathKills = FMath::Clamp(R.I32(), 0, 10000);
	PlayedS = BSNetMessagesImpl::Positive(R);
	BSNetCards::Read(R, Items);
}

void FBSNetGo::Write(FBSNetWriter& W) const
{
	W.U8(Slots.Num());
	for (const int32 S : Slots)
	{
		W.U8(S);
	}
	W.U8(Mutators.Num());
	for (const FString& M : Mutators)
	{
		W.Text(M);
	}
	W.Bool(bResume);
	if (bResume)
	{
		Hero.Write(W);
	}
}

bool FBSNetGo::Read(FBSNetReader& R)
{
	*this = FBSNetGo();
	const int32 SlotNum = R.U8();
	for (int32 I = 0; I < SlotNum && R.Ok(); ++I)
	{
		Slots.Add(R.U8());
	}
	const int32 MutatorNum = R.U8();
	for (int32 I = 0; I < MutatorNum && R.Ok(); ++I)
	{
		Mutators.Add(R.Text(BSNetMessagesImpl::NameMax));
	}
	bResume = R.Bool();
	if (bResume)
	{
		Hero.Read(R);
	}
	return R.Done();
}

// --- Forge d'un joueur -------------------------------------------------------------------------------------------------

namespace BSNetMessagesImpl
{
	constexpr int32 ForgeListMax = 128;
	constexpr int32 ForgeChoicesMax = 8;
	constexpr int32 ForgeRankMax = 99;

	/** Borné comme à la lecture : une liste trop longue ferait refuser tout l'état du joueur. */
	template <typename ItemType, typename WriteType>
	void WriteList(FBSNetWriter& W, const TArray<ItemType>& List, int32 Max, const WriteType& WriteOne)
	{
		const int32 Num = FMath::Min(List.Num(), Max);
		W.U16(Num);
		for (int32 I = 0; I < Num; ++I) { WriteOne(List[I]); }
	}

	void WriteForge(FBSNetWriter& W, const FBSForgeSnapshot& F)
	{
		const auto Word = [&W](const FString& Text) { W.Text(Text); };
		WriteList(W, F.Tracks, ForgeListMax, [&W](const FBSForgeSnapshot::FTrack& T)
		{
			W.Text(T.Id);
			W.U8(T.Rank);
		});
		WriteList(W, F.Mutations, ForgeListMax, Word);
		WriteList(W, F.Enchants, ForgeListMax, [&W](const FBSForgeSnapshot::FEnchant& E)
		{
			W.Text(E.ItemId);
			W.Text(E.EnchantId);
			W.Text(E.Rarity);
		});
		WriteList(W, F.Offers, ForgeListMax, [&W, &Word](const FBSForgeSnapshot::FOffer& O)
		{
			W.Text(O.ItemId);
			WriteList(W, O.Choices, ForgeChoicesMax, Word);
		});
		W.U16(FMath::Min(F.Rerolls, 0xFFFF));
		W.U8(FMath::Min(F.Debts, ForgeRankMax));
		W.U8(FMath::Min(F.DebtsSpent, ForgeRankMax));
		WriteList(W, F.Burned, ForgeListMax, Word);
		WriteList(W, F.Gifts, ForgeListMax, Word);
	}

	void ReadForge(FBSNetReader& R, FBSForgeSnapshot& Out)
	{
		Out = FBSForgeSnapshot();
		for (int32 I = Count(R, ForgeListMax); I > 0 && R.Ok(); --I)
		{
			FBSForgeSnapshot::FTrack T;
			T.Id = R.Text(NameMax);
			T.Rank = FMath::Min(R.U8(), ForgeRankMax);
			Out.Tracks.Add(T);
		}
		for (int32 I = Count(R, ForgeListMax); I > 0 && R.Ok(); --I) { Out.Mutations.Add(R.Text(NameMax)); }
		for (int32 I = Count(R, ForgeListMax); I > 0 && R.Ok(); --I)
		{
			FBSForgeSnapshot::FEnchant E;
			E.ItemId = R.Text(NameMax);
			E.EnchantId = R.Text(NameMax);
			E.Rarity = R.Text(NameMax);
			Out.Enchants.Add(E);
		}
		for (int32 I = Count(R, ForgeListMax); I > 0 && R.Ok(); --I)
		{
			FBSForgeSnapshot::FOffer O;
			O.ItemId = R.Text(NameMax);
			for (int32 K = Count(R, ForgeChoicesMax); K > 0 && R.Ok(); --K) { O.Choices.Add(R.Text(NameMax)); }
			Out.Offers.Add(O);
		}
		Out.Rerolls = R.U16();
		Out.Debts = FMath::Min(R.U8(), ForgeRankMax);
		Out.DebtsSpent = FMath::Min(R.U8(), ForgeRankMax);
		for (int32 I = Count(R, ForgeListMax); I > 0 && R.Ok(); --I) { Out.Burned.Add(R.Text(NameMax)); }
		for (int32 I = Count(R, ForgeListMax); I > 0 && R.Ok(); --I) { Out.Gifts.Add(R.Text(NameMax)); }
	}

	bool SameForge(const FBSForgeSnapshot& A, const FBSForgeSnapshot& B)
	{
		FBSNetWriter Left;
		FBSNetWriter Right;
		WriteForge(Left, A);
		WriteForge(Right, B);
		bool bSame = Left.Bytes.Num() == Right.Bytes.Num();
		for (int32 I = 0; bSame && I < Left.Bytes.Num(); ++I) { bSame = Left.Bytes[I] == Right.Bytes[I]; }
		return bSame;
	}
}

// --- État d'un joueur ------------------------------------------------------------------------------------------------

int32 FBSNetSlotState::Changed(const FBSNetSlotState& B) const
{
	bool bMotion = false;
	for (int32 I = 0; I < MotionStats; ++I)
	{
		bMotion = bMotion || MotionValues[I] != B.MotionValues[I];
	}
	int32 Out = 0;
	Out |= Xp != B.Xp || XpNeeded != B.XpNeeded || HeroLevel != B.HeroLevel ? static_cast<int32>(Level) : 0;
	Out |= bEconomy != B.bEconomy || !BSNetMessagesImpl::SameList(Purse, B.Purse) ? static_cast<int32>(Wallet) : 0;
	Out |= RerollsLeft != B.RerollsLeft || BossRerolls != B.BossRerolls ? static_cast<int32>(Rerolls) : 0;
	Out |= bForgeOpen != B.bForgeOpen || !BSNetMessagesImpl::SameForge(Forged, B.Forged) ? static_cast<int32>(Forge) : 0;
	Out |= PactCount != B.PactCount ? static_cast<int32>(Pacts) : 0;
	Out |= bMotion ? static_cast<int32>(Motion) : 0;
	Out |= LeadTicks != B.LeadTicks ? static_cast<int32>(Lead) : 0;
	Out |= RunStats == B.RunStats ? 0 : static_cast<int32>(Run);
	return Out;
}

void FBSNetSlotState::Write(FBSNetWriter& W, int32 Groups) const
{
	W.U8(Groups);
	if ((Groups & Level) != 0)
	{
		W.I32(Xp);
		W.I32(XpNeeded);
		W.I32(HeroLevel);
	}
	if ((Groups & Wallet) != 0)
	{
		W.Bool(bEconomy);
		W.U16(Purse.Num());
		for (const FBSNetAmount& A : Purse)
		{
			W.Text(A.Id);
			W.I32(A.Count);
		}
	}
	if ((Groups & Rerolls) != 0)
	{
		W.I32(RerollsLeft);
		W.I32(BossRerolls);
	}
	if ((Groups & Forge) != 0)
	{
		W.Bool(bForgeOpen);
		BSNetMessagesImpl::WriteForge(W, Forged);
	}
	if ((Groups & Pacts) != 0)
	{
		W.I32(PactCount);
	}
	if ((Groups & Motion) != 0)
	{
		for (const float V : MotionValues)
		{
			W.F32(V);
		}
	}
	if ((Groups & Lead) != 0)
	{
		W.I32(LeadTicks);
	}
	if ((Groups & Run) != 0)
	{
		RunStats.Write(W);
	}
}

void FBSNetSlotState::Read(FBSNetReader& R, int32& OutGroups)
{
	FBSNetSlotState Next = *this;
	OutGroups = R.U8();
	if ((OutGroups & Level) != 0)
	{
		Next.Xp = FMath::Max(R.I32(), 0);
		Next.XpNeeded = FMath::Max(R.I32(), 1);
		Next.HeroLevel = FMath::Clamp(R.I32(), 0, 999);
	}
	if ((OutGroups & Wallet) != 0)
	{
		Next.bEconomy = R.Bool();
		Next.Purse.Reset();
		const int32 Num = BSNetMessagesImpl::Count(R, 32);
		for (int32 I = 0; I < Num && R.Ok(); ++I)
		{
			FBSNetAmount A;
			A.Id = R.Text(BSNetMessagesImpl::NameMax);
			A.Count = FMath::Max(R.I32(), 0);
			Next.Purse.Add(A);
		}
	}
	if ((OutGroups & Rerolls) != 0)
	{
		Next.RerollsLeft = FMath::Max(R.I32(), 0);
		Next.BossRerolls = FMath::Max(R.I32(), 0);
	}
	if ((OutGroups & Forge) != 0)
	{
		Next.bForgeOpen = R.Bool();
		BSNetMessagesImpl::ReadForge(R, Next.Forged);
	}
	if ((OutGroups & Pacts) != 0)
	{
		Next.PactCount = FMath::Max(R.I32(), 0);
	}
	if ((OutGroups & Motion) != 0)
	{
		for (float& V : Next.MotionValues)
		{
			V = FMath::Clamp(R.F32(), 0.f, 10.f);
		}
	}
	if ((OutGroups & Lead) != 0)
	{
		Next.LeadTicks = R.I32();
	}
	if ((OutGroups & Run) != 0)
	{
		Next.RunStats.Read(R);
	}
	if (R.Done())
	{
		*this = Next;
	}
	else
	{
		R.Fail();
		OutGroups = 0;
	}
}

// --- Offres, étal, demandes ------------------------------------------------------------------------------------------

void FBSNetOffer::Write(FBSNetWriter& W) const
{
	W.I32(Id);
	W.Bool(bBoss);
	W.I32(Level);
	W.U8(Cards.Num());
	for (const FBSNetCard& C : Cards)
	{
		C.Write(W);
	}
}

bool FBSNetOffer::Read(FBSNetReader& R)
{
	*this = FBSNetOffer();
	Id = R.I32();
	bBoss = R.Bool();
	Level = R.I32();
	const int32 Num = R.U8();
	for (int32 I = 0; I < Num && I < 8 && R.Ok(); ++I)
	{
		FBSNetCard C;
		C.Read(R);
		Cards.Add(C);
	}
	return Id > 0 && R.Done();
}

void FBSNetShop::Write(FBSNetWriter& W) const
{
	W.Text(Prompt);
	W.Bool(bPromptActs);
	W.Bool(bPromptTaken);
	W.Bool(bOpen);
	const int32 Num = FMath::Min(Stock.Num(), StockMax);
	W.U8(Num);
	for (int32 I = 0; I < Num; ++I)
	{
		Stock[I].Card.Write(W);
		W.I32(Stock[I].Price);
		W.Bool(Stock[I].bSold);
		W.Text(Stock[I].Curse);
		W.Text(Stock[I].Pitch);
		W.U8(FMath::Clamp(Stock[I].Discount, 0, 100));
	}
}

bool FBSNetShop::operator==(const FBSNetShop& O) const
{
	if (bOpen != O.bOpen || Prompt != O.Prompt || bPromptActs != O.bPromptActs || bPromptTaken != O.bPromptTaken || Stock.Num() != O.Stock.Num())
	{
		return false;
	}
	for (int32 I = 0; I < Stock.Num(); ++I)
	{
		const FItem& A = Stock[I];
		const FItem& B = O.Stock[I];
		if (A.Card.Id != B.Card.Id || A.Price != B.Price || A.bSold != B.bSold || A.Curse != B.Curse || A.Pitch != B.Pitch || A.Discount != B.Discount)
		{
			return false;
		}
	}
	return true;
}

bool FBSNetShop::Read(FBSNetReader& R)
{
	*this = FBSNetShop();
	Prompt = R.Text(255);
	bPromptActs = R.Bool();
	bPromptTaken = R.Bool();
	bOpen = R.Bool();
	const int32 Num = R.U8();
	if (Num > StockMax)
	{
		R.Fail();
	}
	for (int32 I = 0; I < Num && R.Ok(); ++I)
	{
		FItem Item;
		Item.Card.Read(R);
		Item.Price = FMath::Max(R.I32(), 0);
		Item.bSold = R.Bool();
		Item.Curse = R.Text(255);
		Item.Pitch = R.Text(255);
		Item.Discount = FMath::Min(R.U8(), 100);
		Stock.Add(Item);
	}
	return R.Done();
}

void FBSNetSignal::Write(FBSNetWriter& W) const
{
	W.U8(Slot);
	W.U8(static_cast<int32>(Kind));
	W.Vec(Pos);
	W.I32(Ref);
}

bool FBSNetSignal::Read(FBSNetReader& R, double BoundM)
{
	*this = FBSNetSignal();
	Slot = R.U8();
	const int32 Raw = R.U8();
	Pos = R.Vec();
	Ref = R.I32();
	Kind = static_cast<EBSNetSignal>(FMath::Min(Raw, static_cast<int32>(EBSNetSignal::Rally)));
	if (Kind == EBSNetSignal::Rally)
	{
		Ref = 0;
	}
	return R.Ok() && Raw <= static_cast<int32>(EBSNetSignal::Rally) && FMath::Abs(Pos.X) <= BoundM && FMath::Abs(Pos.Y) <= BoundM
		&& FMath::Abs(Pos.Z) <= BoundM;
}

void FBSNetRequest::Write(FBSNetWriter& W) const
{
	W.U8(static_cast<int32>(Kind));
	if (Kind == EKind::Signal)
	{
		Sig.Write(W);
		return;
	}
	W.I32(Id);
	W.I32(Index);
	W.Bool(bOn);
	W.Text(Text);
	W.Text(Extra);
}

bool FBSNetRequest::Read(FBSNetReader& R, double SignalBoundM)
{
	*this = FBSNetRequest();
	const int32 Raw = R.U8();
	if (!R.Ok() || Raw >= static_cast<int32>(EKind::Count))
	{
		return false;
	}
	Kind = static_cast<EKind>(Raw);
	if (Kind == EKind::Signal)
	{
		return Sig.Read(R, SignalBoundM) && R.Done();
	}
	Id = R.I32();
	Index = R.I32();
	bOn = R.Bool();
	Text = R.Text(BSNetMessagesImpl::NameMax);
	Extra = R.Text(32);
	return R.Done();
}

void FBSNetAnswer::Write(FBSNetWriter& W) const
{
	W.U8(static_cast<int32>(Kind));
	W.I32(Id);
	W.I32(Index);
	W.Text(Reason);
}

bool FBSNetAnswer::Read(FBSNetReader& R)
{
	*this = FBSNetAnswer();
	const int32 Raw = R.U8();
	Id = R.I32();
	Index = R.I32();
	Reason = R.Text(BSNetMessagesImpl::NameMax);
	Kind = static_cast<FBSNetRequest::EKind>(FMath::Min(Raw, static_cast<int32>(FBSNetRequest::EKind::Count) - 1));
	return R.Done() && Raw < static_cast<int32>(FBSNetRequest::EKind::Count);
}

void FBSNetEnded::Write(FBSNetWriter& W) const
{
	W.U8(static_cast<int32>(Result));
	W.Text(Reason);
	Run.Write(W);
	W.U8(PvpWinner);
	W.Text(PvpReason);
	W.U8(Boss);
	W.U8(BossLeft);
	const int32 Mates = FMath::Min(Team.Num(), TeamMax);
	W.U8(Mates);
	for (int32 I = 0; I < Mates; ++I)
	{
		W.U8(Team[I].Slot);
		W.Text(Team[I].HeroId);
		W.I32(Team[I].Kills);
		W.I32(Team[I].Damage);
		W.U8(FMath::Min(Team[I].Revives, 255));
		W.U8(FMath::Min(Team[I].Falls, 255));
	}
}

bool FBSNetEnded::Read(FBSNetReader& R)
{
	*this = FBSNetEnded();
	const int32 Raw = R.U8();
	Reason = R.Text(BSNetMessagesImpl::NameMax);
	Run.Read(R);
	PvpWinner = R.U8();
	PvpReason = R.Text(BSNetMessagesImpl::NameMax);
	Boss = R.U8();
	BossLeft = FMath::Min(R.U8(), 100);
	const int32 Mates = R.U8();
	if (Mates > TeamMax) { return false; }
	for (int32 I = 0; I < Mates; ++I)
	{
		FBSTeamMate M;
		M.Slot = R.U8();
		M.HeroId = R.Text(BSNetMessagesImpl::NameMax);
		M.Kills = FMath::Max(R.I32(), 0);
		M.Damage = FMath::Max(R.I32(), 0);
		M.Revives = R.U8();
		M.Falls = R.U8();
		Team.Add(M);
	}
	Result = static_cast<EResult>(FMath::Min(Raw, static_cast<int32>(EResult::Abandoned)));
	return R.Done() && Raw <= static_cast<int32>(EResult::Abandoned) && PvpWinner <= 2;
}
