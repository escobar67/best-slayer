#include "Net/BSNetSlots.h"
#include "Net/BSNetConfig.h"

namespace BSNetSlotsText
{
	/** Chiffre hexadécimal d'un quartet. */
	FString Hex(int32 V)
	{
		static const TCHAR* const Digits = TEXT("0123456789abcdef");
		const TCHAR Pair[2] = { Digits[V & 15], TEXT('\0') };
		return FString(Pair);
	}
	int32 Digit(TCHAR C)
	{
		if (C >= TEXT('0') && C <= TEXT('9'))
		{
			return static_cast<int32>(C - TEXT('0'));
		}
		return C >= TEXT('a') && C <= TEXT('f') ? static_cast<int32>(C - TEXT('a')) + 10 : -1;
	}
	/** Entier positif écrit en décimal, au plus 15 chiffres ; −1 sinon. */
	int64 Whole(const FString& Text)
	{
		if (Text.IsEmpty() || Text.Len() > 15)
		{
			return -1;
		}
		int64 V = 0;
		const TCHAR* S = *Text;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			if (S[I] < TEXT('0') || S[I] > TEXT('9'))
			{
				return -1;
			}
			V = V * 10 + static_cast<int64>(S[I] - TEXT('0'));
		}
		return V;
	}
	FString Decimal(int64 V)
	{
		FString Out;
		do
		{
			Out = Hex(static_cast<int32>(V % 10)) + Out;
			V /= 10;
		}
		while (V > 0);
		return Out;
	}
}

FBSNetSlots::FBSNetSlots(IBSNetRandom& InRandom, int32 InMaxPlayers, int32 InGraceTicks)
	: Random(InRandom), MaxPlayers(InMaxPlayers), GraceTicks(InGraceTicks)
{
	Reset();
}

void FBSNetSlots::Reset()
{
	Entries.Reset();
	Entries.AddDefaulted_GetRef().Slot = HostSlot;
}

const FBSNetSlots::FEntry* FBSNetSlots::Find(int32 Slot) const
{
	for (const FEntry& E : Entries)
	{
		if (E.Slot == Slot)
		{
			return &E;
		}
	}
	return nullptr;
}

FBSNetSlots::FEntry* FBSNetSlots::Find(int32 Slot)
{
	for (FEntry& E : Entries)
	{
		if (E.Slot == Slot)
		{
			return &E;
		}
	}
	return nullptr;
}

int32 FBSNetSlots::Accept(int32 Peer)
{
	if (Peer <= 0 || SlotOf(Peer) > 0)
	{
		return -1;
	}
	for (int32 Slot = 1; Slot <= MaxPlayers; ++Slot)
	{
		if (Has(Slot))
		{
			continue;
		}
		FEntry E;
		E.Slot = Slot;
		E.Peer = Peer;
		for (int32 I = 0; I < SecretBytes; I += 4)
		{
			const uint32 Word = Random.Next();
			for (int32 B = 0; B < 4; ++B)
			{
				E.Secret.Add(static_cast<uint8>(Word >> (8 * B) & 0xFFu));
			}
		}
		Entries.Add(E);
		Entries.Sort([](const FEntry& A, const FEntry& B) { return A.Slot < B.Slot; });
		return Slot;
	}
	return -1;
}

int32 FBSNetSlots::SlotOf(int32 Peer) const
{
	for (const FEntry& E : Entries)
	{
		if (E.Peer == Peer && Peer > 0)
		{
			return E.Slot;
		}
	}
	return -1;
}

int32 FBSNetSlots::PeerOf(int32 Slot) const
{
	const FEntry* E = Find(Slot);
	return E != nullptr ? E->Peer : 0;
}

TArray<uint8> FBSNetSlots::SecretOf(int32 Slot) const
{
	const FEntry* E = Find(Slot);
	return E != nullptr ? E->Secret : TArray<uint8>();
}

bool FBSNetSlots::HoldsSecret(int32 Slot, const TArray<uint8>& Secret) const
{
	const FEntry* E = Find(Slot);
	if (E == nullptr || E->Secret.Num() != SecretBytes || Secret.Num() != SecretBytes)
	{
		return false;
	}
	int32 Difference = 0;
	for (int32 I = 0; I < SecretBytes; ++I)
	{
		Difference |= static_cast<int32>(E->Secret[I]) ^ static_cast<int32>(Secret[I]);
	}
	return Difference == 0;
}

int32 FBSNetSlots::PeerLost(int32 Peer, int64 Tick)
{
	FEntry* E = Find(SlotOf(Peer));
	if (E == nullptr)
	{
		return -1;
	}
	E->Peer = 0;
	E->AbsentSince = FMath::Max(Tick, static_cast<int64>(0));
	return E->Slot;
}

bool FBSNetSlots::TryRejoin(int32 Peer, int32 Slot, const TArray<uint8>& Secret, int64 Tick)
{
	FEntry* E = Find(Slot);
	if (E == nullptr || Peer <= 0 || SlotOf(Peer) > 0 || E->AbsentSince < 0 || Tick - E->AbsentSince > GraceTicks || !HoldsSecret(Slot, Secret))
	{
		return false;
	}
	E->Peer = Peer;
	E->AbsentSince = -1;
	return true;
}

TArray<int32> FBSNetSlots::Expire(int64 Tick)
{
	TArray<int32> Gone;
	for (const FEntry& E : Entries)
	{
		if (E.AbsentSince >= 0 && Tick - E.AbsentSince > GraceTicks)
		{
			Gone.Add(E.Slot);
		}
	}
	for (const int32 Slot : Gone)
	{
		Release(Slot);
	}
	return Gone;
}

void FBSNetSlots::Release(int32 Slot)
{
	Entries.RemoveAll([Slot](const FEntry& E) { return E.Slot == Slot; });
}

bool FBSNetSlots::IsAbsent(int32 Slot) const
{
	const FEntry* E = Find(Slot);
	return E != nullptr && E->AbsentSince >= 0;
}

TArray<int32> FBSNetSlots::All() const
{
	TArray<int32> Out;
	for (const FEntry& E : Entries)
	{
		Out.Add(E.Slot);
	}
	return Out;
}

TArray<int32> FBSNetSlots::Guests() const
{
	TArray<int32> Out;
	for (const FEntry& E : Entries)
	{
		if (E.Slot != HostSlot && E.AbsentSince < 0)
		{
			Out.Add(E.Slot);
		}
	}
	return Out;
}

FString FBSNetTicket::ToText() const
{
	const FString Bar(TEXT("|"));
	FString Hexa;
	for (const uint8 B : Secret)
	{
		Hexa = Hexa + BSNetSlotsText::Hex(B >> 4) + BSNetSlotsText::Hex(B);
	}
	return FString(TEXT("BSNET1")) + Bar + Target + Bar + BSNetSlotsText::Decimal(Slot) + Bar + Hexa + Bar + BSNetSlotsText::Decimal(AliveUnix) + Bar
		+ BSNetSlotsText::Decimal(DataVersion);
}

bool FBSNetTicket::FromText(const FString& Text)
{
	TArray<FString> Parts;
	const TCHAR* S = *Text;
	int32 From = 0;
	for (int32 I = 0; I <= Text.Len(); ++I)
	{
		if (I == Text.Len() || S[I] == TEXT('|'))
		{
			Parts.Add(Text.Mid(From, I - From));
			From = I + 1;
		}
	}
	if (Parts.Num() != 6 || Parts[0] != FString(TEXT("BSNET1")) || Parts[3].Len() != FBSNetSlots::SecretBytes * 2)
	{
		return false;
	}
	FBSNetTicket T;
	T.Target = Parts[1];
	const int64 SlotValue = BSNetSlotsText::Whole(Parts[2]);
	T.AliveUnix = BSNetSlotsText::Whole(Parts[4]);
	const int64 Version = BSNetSlotsText::Whole(Parts[5]);
	const TCHAR* H = *Parts[3];
	for (int32 I = 0; I < FBSNetSlots::SecretBytes; ++I)
	{
		const int32 High = BSNetSlotsText::Digit(H[2 * I]);
		const int32 Low = BSNetSlotsText::Digit(H[2 * I + 1]);
		if (High < 0 || Low < 0)
		{
			return false;
		}
		T.Secret.Add(static_cast<uint8>(High * 16 + Low));
	}
	if (SlotValue < 0 || SlotValue > 8 || T.AliveUnix < 0 || Version < 0 || Version > 0x7FFFFFFF)
	{
		return false;
	}
	T.Slot = static_cast<int32>(SlotValue);
	T.DataVersion = static_cast<int32>(Version);
	*this = T;
	return true;
}

bool FBSNetTicket::Usable(const FString& ForTarget, int64 NowUnix, double WindowS, int32 ForDataVersion) const
{
	const int64 Age = NowUnix - AliveUnix;
	return Target == ForTarget && DataVersion == ForDataVersion && Slot >= 2 && Secret.Num() == FBSNetSlots::SecretBytes && Age >= 0
		&& static_cast<double>(Age) <= WindowS;
}

double FBSNetTicket::WindowS(const FBSNetConfig& Config)
{
	return static_cast<double>(Config.ReconnectGraceS) + static_cast<double>(Config.TimeoutMaxMs) / 1000.0 + static_cast<double>(Config.RejoinTicketPeriodS);
}
