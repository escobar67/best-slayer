#include "Net/BSNetPvpMirror.h"

#include "Net/BSNetWire.h"

namespace BSNetPvpMirror
{
	namespace
	{
		constexpr int32 TextMax = 48;
		constexpr int32 TeamMask = 1;
		constexpr int32 WinnerShift = 1;
		constexpr int32 OnBit = 8;
		constexpr int32 WarnBit = 16;
		constexpr int32 SentBit = 32;
		constexpr int32 MiniBit = 64;
		constexpr int32 EliteBit = 128;
		constexpr int32 ReasonShift = 8;
		constexpr int32 ReasonMax = static_cast<int32>(EBSPvpRefusal::Nothing);
		constexpr int32 WinnerMax = static_cast<int32>(EBSPvpWinner::Nul) > static_cast<int32>(EBSPvpWinner::Bleu)
			? static_cast<int32>(EBSPvpWinner::Nul) : static_cast<int32>(EBSPvpWinner::Bleu);
		const TCHAR* const FactKind = TEXT("fact");

		/** Nombre lu ; un nombre infini ou démesuré rend le paquet faux. */
		float Num(FBSNetReader& R, float Lo = -1.0e7f, float Hi = 1.0e7f)
		{
			const float V = R.F32();
			if (!BSNetWire::Finite(V) || V < Lo || V > Hi)
			{
				R.Fail();
				return 0.f;
			}
			return V;
		}

		int32 Below(FBSNetReader& R, int32 Max)
		{
			const int32 V = R.U8();
			if (V > Max) { R.Fail(); return 0; }
			return V;
		}
	}

	TArray<uint8> Encode(const FBSPvpMirrorState& S)
	{
		FBSNetWriter W;
		W.U8(Version);
		W.U32(static_cast<uint32>(S.Tick));
		// Millisecondes : l'horloge et le tick partent ensemble, l'erreur ne grandit pas avec la partie
		W.U32(static_cast<uint32>(FMath::Max(S.Clock, 0.0) * 1000.0 + 0.5));
		W.U8((S.bSudden ? 1 : 0) | (S.bFinished ? 2 : 0) | (S.bBoss ? 4 : 0));
		W.U8(static_cast<int32>(S.Winner));
		W.Text(S.Reason);
		for (const FBSPvpMirrorState::FTeam& T : S.Teams)
		{
			W.F32(T.FanalHp);
			W.F32(T.Weight);
			W.F32(FMath::Max(T.Rancune, 0.f));
			W.U8(T.Tier);
			W.U16(T.Wave);
			const int32 Lines = FMath::Min(T.Menu.Num(), MenuMax);
			W.U8(Lines);
			for (int32 I = 0; I < Lines; ++I)
			{
				W.U8(static_cast<int32>(T.Menu[I].Reason));
				W.F32(T.Menu[I].ReadyAt);
			}
			W.U8(T.Pending.Kind + 1);
			if (T.Pending.Kind >= 0)
			{
				W.Text(T.Pending.Affix);
				W.U8(T.Pending.BySlot);
				W.F32(T.Pending.Price);
				W.F32(T.Pending.AskedAt);
			}
			const int32 Cursed = FMath::Min(T.Curses.Num(), CursesMax);
			W.U8(Cursed);
			for (int32 I = 0; I < Cursed; ++I)
			{
				W.U8(T.Curses[I].Kind + 1);
				W.F32(T.Curses[I].Until);
			}
			W.I32(T.Summary.Spent);
			W.I32(T.Summary.Sends);
			W.I32(T.Summary.Bosses);
		}
		W.F32(S.BossHp);
		W.F32(S.BossMax);
		W.F32(S.BossDealt[0]);
		W.F32(S.BossDealt[1]);
		W.U16(S.BossSlots);
		const int32 Gifts = FMath::Min(S.Gifts.Num(), GiftsMax);
		W.U8(Gifts);
		for (int32 I = 0; I < Gifts; ++I)
		{
			const FBSPvpMirrorState::FGift& G = S.Gifts[I];
			W.I32(G.Id);
			W.U8(BSPvpTeams::Index(G.Target));
			W.F32(static_cast<float>(G.At.X));
			W.F32(static_cast<float>(G.At.Y));
			W.F32(G.Born);
			W.F32(G.Until);
		}
		for (const float Back : S.BackAt) { W.F32(Back); }
		W.U8(FMath::Min(S.Players.Num(), 4));
		for (int32 I = 0; I < FMath::Min(S.Players.Num(), 4); ++I)
		{
			const FBSPvpPlayerSummary& P = S.Players[I];
			W.U8(P.Slot);
			W.I32(P.HeroDamage);
			W.U16(P.Kos);
			W.U16(P.Deaths);
			W.F32(P.FanalDamage);
		}
		if (S.bFinished)
		{
			for (const int32 Count : S.Kills) { W.U16(FMath::Clamp(Count, 0, 65535)); }
		}
		return W.Bytes;
	}

	bool Decode(const TArray<uint8>& Bytes, FBSPvpMirrorState& Out)
	{
		if (Bytes.Num() > BytesMax) { return false; }
		FBSNetReader R(Bytes);
		FBSPvpMirrorState S;
		if (R.U8() != Version) { return false; }
		S.Tick = R.U32();
		S.Clock = static_cast<double>(R.U32()) / 1000.0;
		const int32 Flags = R.U8();
		S.bSudden = (Flags & 1) != 0;
		S.bFinished = (Flags & 2) != 0;
		S.bBoss = (Flags & 4) != 0;
		S.Winner = static_cast<EBSPvpWinner>(Below(R, WinnerMax));
		S.Reason = R.Text(TextMax);
		for (FBSPvpMirrorState::FTeam& T : S.Teams)
		{
			T.FanalHp = Num(R, 0.f);
			T.Weight = Num(R, 0.f);
			T.Rancune = Num(R, 0.f);
			T.Tier = Below(R, 2);
			T.Wave = R.U16();
			const int32 Lines = Below(R, MenuMax);
			for (int32 I = 0; I < Lines && R.Ok(); ++I)
			{
				FBSPvpMirrorState::FLine Line;
				Line.Reason = static_cast<EBSPvpRefusal>(Below(R, ReasonMax));
				Line.ReadyAt = Num(R);
				T.Menu.Add(Line);
			}
			T.Pending.Kind = Below(R, MenuMax) - 1;
			if (T.Pending.Kind >= 0)
			{
				T.Pending.Affix = R.Text(TextMax);
				T.Pending.BySlot = Below(R, 8);
				T.Pending.Price = Num(R);
				T.Pending.AskedAt = Num(R);
			}
			const int32 Cursed = Below(R, CursesMax);
			for (int32 I = 0; I < Cursed && R.Ok(); ++I)
			{
				FBSPvpMirrorState::FCurse C;
				C.Kind = Below(R, MenuMax) - 1;
				C.Until = Num(R);
				T.Curses.Add(C);
			}
			T.Summary.Spent = R.I32();
			T.Summary.Sends = R.I32();
			T.Summary.Bosses = R.I32();
		}
		S.BossHp = Num(R, 0.f, 1.0e9f);
		S.BossMax = Num(R, 0.f, 1.0e9f);
		S.BossDealt[0] = Num(R, 0.f, 1.0e9f);
		S.BossDealt[1] = Num(R, 0.f, 1.0e9f);
		S.BossSlots = R.U16();
		const int32 Gifts = Below(R, GiftsMax);
		for (int32 I = 0; I < Gifts && R.Ok(); ++I)
		{
			FBSPvpMirrorState::FGift G;
			G.Id = R.I32();
			G.Target = BSPvpTeams::At(Below(R, 1));
			G.At.X = Num(R, -1000.f, 1000.f);
			G.At.Y = Num(R, -1000.f, 1000.f);
			G.Born = Num(R);
			G.Until = Num(R);
			S.Gifts.Add(G);
		}
		for (float& Back : S.BackAt) { Back = Num(R); }
		const int32 Players = Below(R, 4);
		for (int32 I = 0; I < Players && R.Ok(); ++I)
		{
			FBSPvpPlayerSummary P;
			P.Slot = Below(R, 8);
			P.HeroDamage = R.I32();
			P.Kos = R.U16();
			P.Deaths = R.U16();
			P.FanalDamage = Num(R, 0.f);
			S.Players.Add(P);
		}
		if (S.bFinished)
		{
			for (int32& Count : S.Kills) { Count = R.U16(); }
		}
		if (!R.Done()) { return false; }
		Out = S;
		return true;
	}

	TArray<uint8> KeyOf(const FBSPvpMirrorState& State)
	{
		FBSPvpMirrorState Still = State;
		Still.Tick = 0;
		Still.Clock = 0.0;
		return Encode(Still);
	}

	FBSNetEvent Fact(const FBSPvpEvent& E)
	{
		// L'annonce d'un monstre se dit avec les champs communs : son genre, sa place, la durée de sa lueur et sa taille
		const bool bMonster = E.Type == EBSPvpEventType::MonsterAnnounced;
		const FBSPvpMonster& M = E.Monster;
		const int32 Bits = BSPvpTeams::Index(bMonster ? M.Zone : E.Team) | static_cast<int32>(E.Winner) << WinnerShift | (E.bOn ? OnBit : 0) | (E.bWarn ? WarnBit : 0)
			| (bMonster && M.bSent ? SentBit : 0) | (bMonster && M.bMiniboss ? MiniBit : 0) | (bMonster && M.Entry.bElite ? EliteBit : 0)
			| static_cast<int32>(E.Reason) << ReasonShift;
		const FVector2D At = bMonster ? M.At : E.At;
		return FBSNetEvent(EBSNetEvent::PvpEvent).Text(FString(FactKind)).Int(static_cast<int32>(E.Type)).Int(Bits).Int(bMonster ? BSPvpTeams::Index(M.Sender) : E.Slot)
			.Int(bMonster ? M.Id : E.Id).Int(bMonster ? M.Wave : E.Count).Num(bMonster ? M.MarkerS : E.Amount).Num(bMonster ? M.VisualScale : E.Extra)
			.Num(bMonster ? M.RadiusM : E.Extra2).Vec(FVector(At.X, At.Y, 0.0)).Text(bMonster ? M.Entry.TypeId : E.Kind).Text(bMonster ? M.Entry.Affix : E.Text);
	}

	bool IsRecall(const FBSPvpEvent& E) { return E.bOn && (E.Type == EBSPvpEventType::ItemTaken || E.Type == EBSPvpEventType::ItemMoment); }

	bool ReadFact(const FBSNetEvent& N, FBSPvpEvent& Out)
	{
		if (N.Type != EBSNetEvent::PvpEvent || !(N.TextAt(0) == FString(FactKind))) { return false; }
		const int32 Type = N.IntAt(1);
		const int32 Bits = N.IntAt(2);
		const int32 Winner = Bits >> WinnerShift & 3;
		const int32 Reason = Bits >> ReasonShift;
		if (Type < 0 || Type > static_cast<int32>(EBSPvpEventType::Decided) || !FBSPvpMatch::IsTold(static_cast<EBSPvpEventType>(Type)) || Bits < 0
			|| Winner > WinnerMax || Reason > ReasonMax)
		{
			return false;
		}
		FBSPvpEvent E;
		E.Type = static_cast<EBSPvpEventType>(Type);
		E.Team = BSPvpTeams::At(Bits & TeamMask);
		E.Winner = static_cast<EBSPvpWinner>(Winner);
		E.Reason = static_cast<EBSPvpRefusal>(Reason);
		E.bOn = (Bits & OnBit) != 0;
		E.bWarn = (Bits & WarnBit) != 0;
		E.Slot = N.IntAt(3);
		E.Id = N.IntAt(4);
		E.Count = N.IntAt(5);
		E.Amount = N.NumAt(6);
		E.Extra = N.NumAt(7);
		E.Extra2 = N.NumAt(8);
		E.At = FVector2D(N.VecAt(9).X, N.VecAt(9).Y);
		E.Kind = N.TextAt(10);
		E.Text = N.TextAt(11);
		if (E.Type == EBSPvpEventType::MonsterAnnounced)
		{
			FBSPvpMonster& M = E.Monster;
			M.Id = E.Id;
			M.Zone = E.Team;
			M.Sender = BSPvpTeams::At(E.Slot == 0 ? 0 : 1);
			M.At = E.At;
			M.Wave = E.Count;
			M.MarkerS = E.Amount;
			M.VisualScale = E.Extra;
			M.RadiusM = E.Extra2;
			M.Entry.TypeId = E.Kind;
			M.Entry.Affix = E.Text;
			M.Entry.bElite = (Bits & EliteBit) != 0;
			M.bSent = (Bits & SentBit) != 0;
			M.bMiniboss = (Bits & MiniBit) != 0;
			M.bNoPool = M.bMiniboss; // sa colonne le pose : aucun repère chez l'invité non plus
		}
		Out = E;
		return true;
	}
}
