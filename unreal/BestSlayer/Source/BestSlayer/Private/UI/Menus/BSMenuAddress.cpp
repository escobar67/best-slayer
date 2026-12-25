#include "UI/Menus/BSMenuAddress.h"

#include "Net/BSNetCode.h"

namespace BSMenuAddressDetail
{
	constexpr int32 PortMin = 1024;
	constexpr int32 PortMax = 65535;

	bool IsDigit(TCHAR C) { return C >= TEXT('0') && C <= TEXT('9'); }
	bool IsLetter(TCHAR C) { return (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')); }
	bool IsHex(TCHAR C) { return IsDigit(C) || (C >= TEXT('a') && C <= TEXT('f')) || (C >= TEXT('A') && C <= TEXT('F')); }
	TCHAR At(const FString& S, int32 I) { return (*S)[I]; }
	TCHAR Low(TCHAR C) { return C >= TEXT('A') && C <= TEXT('Z') ? static_cast<TCHAR>(C + (TEXT('a') - TEXT('A'))) : C; }

	int32 IndexOf(const FString& S, TCHAR C, int32 From = 0)
	{
		for (int32 I = From; I < S.Len(); ++I)
		{
			if (At(S, I) == C) { return I; }
		}
		return -1;
	}

	/** Nombre décimal de Max au plus ; −1 sinon. */
	int32 Decimal(const FString& S, int32 Max)
	{
		if (S.IsEmpty() || S.Len() > 5) { return -1; }
		int32 Out = 0;
		for (int32 I = 0; I < S.Len(); ++I)
		{
			if (!IsDigit(At(S, I))) { return -1; }
			Out = Out * 10 + static_cast<int32>(At(S, I) - TEXT('0'));
		}
		return Out <= Max ? Out : -1;
	}

	TArray<FString> Cut(const FString& S, TCHAR By)
	{
		TArray<FString> Out;
		int32 From = 0;
		for (int32 I = 0; I <= S.Len(); ++I)
		{
			if (I == S.Len() || At(S, I) == By)
			{
				Out.Add(S.Mid(From, I - From));
				From = I + 1;
			}
		}
		return Out;
	}

	struct FParts
	{
		FString Host;
		FString Port;
		bool bPort = false;
		/** Crochets mal fermés. */
		bool bBroken = false;
	};

	FParts Split(const FString& S)
	{
		FParts P;
		P.Host = S;
		const int32 Colon = IndexOf(S, TEXT(':'));
		if (S.StartsWith(TEXT("[")))
		{
			const int32 End = IndexOf(S, TEXT(']'));
			P.bBroken = End < 0 || (End + 1 < S.Len() && At(S, End + 1) != TEXT(':'));
			if (!P.bBroken)
			{
				P.Host = S.Mid(1, End - 1);
				P.Port = S.Mid(End + 2, FMath::Max(S.Len() - End - 2, 0));
				P.bBroken = IndexOf(P.Host, TEXT(':')) < 0;
			}
		}
		else if (Colon >= 0 && IndexOf(S, TEXT(':'), Colon + 1) < 0) // plusieurs « : » : IPv6 nue, sans port
		{
			P.Host = S.Mid(0, Colon);
			P.Port = S.Mid(Colon + 1, S.Len() - Colon - 1);
		}
		P.bPort = !P.Port.IsEmpty();
		return P;
	}

	bool IsNumbers(const FString& Host)
	{
		for (int32 I = 0; I < Host.Len(); ++I)
		{
			if (!IsDigit(At(Host, I)) && At(Host, I) != TEXT('.')) { return false; }
		}
		return !Host.IsEmpty();
	}

	bool ReadV4(const FString& Host, int32 (&Out)[4])
	{
		const TArray<FString> Parts = Cut(Host, TEXT('.'));
		if (!IsNumbers(Host) || Parts.Num() != 4) { return false; }
		for (int32 I = 0; I < 4; ++I)
		{
			Out[I] = Parts[I].Len() <= 3 ? Decimal(Parts[I], 255) : -1;
			if (Out[I] < 0) { return false; }
		}
		return true;
	}

	bool IsV6(const FString& Whole)
	{
		const int32 Zone = IndexOf(Whole, TEXT('%'));
		const FString Host = Zone >= 0 ? Whole.Mid(0, Zone) : Whole;
		const TArray<FString> Groups = Cut(Host, TEXT(':'));
		if (Groups.Num() < 3) { return false; }
		int32 Full = 0;
		int32 Gaps = 0; // « :: » à l'intérieur : un groupe vide ; au bord : deux
		for (int32 I = 0; I < Groups.Num(); ++I)
		{
			if (Groups[I].IsEmpty())
			{
				Gaps += I > 0 && I < Groups.Num() - 1 ? 1 : 0;
				const int32 Beside = I == 0 ? 1 : I - 1;
				if ((I == 0 || I == Groups.Num() - 1) && !Groups[Beside].IsEmpty()) { return false; } // « :1234 » tout seul au bord
				continue;
			}
			for (int32 K = 0; K < Groups[I].Len(); ++K)
			{
				if (!IsHex(At(Groups[I], K))) { return false; }
			}
			if (Groups[I].Len() > 4) { return false; }
			++Full;
		}
		return Full > 0 && ((Gaps == 0 && Full == 8) || (Gaps == 1 && Full < 8));
	}

	bool IsName(const FString& Host)
	{
		if (IsNumbers(Host) || Host.Len() > 253) { return false; }
		for (const FString& Label : Cut(Host, TEXT('.')))
		{
			if (Label.IsEmpty() || Label.Len() > 63 || At(Label, 0) == TEXT('-') || At(Label, Label.Len() - 1) == TEXT('-')) { return false; }
			for (int32 I = 0; I < Label.Len(); ++I)
			{
				const TCHAR C = At(Label, I);
				if (!IsDigit(C) && !IsLetter(C) && C != TEXT('-') && C != TEXT('_')) { return false; }
			}
		}
		return true;
	}

	bool IsIp(const FString& Host)
	{
		int32 V4[4];
		return ReadV4(Host, V4) || IsV6(Host);
	}

	bool PortOk(const FParts& P) { return !P.bPort || Decimal(P.Port, PortMax) >= PortMin; }
}

FString BSMenuAddress::Fault(const FString& Address)
{
	using namespace BSMenuAddressDetail;
	if (Address.IsEmpty()) { return FString(TEXT("fail.empty")); }
	if (BSNetCode::IsMeant(Address))
	{
		const FString Wrong = BSNetCode::Read(Address).Error;
		return Wrong.IsEmpty() ? FString() : FString(TEXT("fail.")) + Wrong;
	}
	const FParts P = Split(Address);
	if (P.bBroken || Address.Len() > MaxLen || !(IsIp(P.Host) || IsName(P.Host))) { return FString(TEXT("fail.bad_address")); }
	return PortOk(P) ? FString() : FString(TEXT("fail.bad_port"));
}

FString BSMenuAddress::Find(const FString& Text)
{
	using namespace BSMenuAddressDetail;
	if (const FString Code = BSNetCode::Find(Text); !Code.IsEmpty()) { return Code; }
	TArray<FString> Words;
	int32 From = 0;
	for (int32 I = 0; I <= Text.Len(); ++I)
	{
		const TCHAR C = I < Text.Len() ? At(Text, I) : TEXT(' ');
		if (IsDigit(C) || IsLetter(C) || C == TEXT('.') || C == TEXT(':') || C == TEXT('-') || C == TEXT('_') || C == TEXT('[') || C == TEXT(']') || C == TEXT('%')) { continue; }
		int32 To = I;
		// Ponctuation de la phrase autour de l'adresse
		while (To > From && (At(Text, To - 1) == TEXT('.') || At(Text, To - 1) == TEXT('-') || (At(Text, To - 1) == TEXT(':') && !(To - From > 1 && At(Text, To - 2) == TEXT(':'))))) { --To; }
		while (From < To && (At(Text, From) == TEXT('.') || At(Text, From) == TEXT('-'))) { ++From; }
		if (To > From) { Words.Add(Text.Mid(From, To - From)); }
		From = I + 1;
	}
	for (const FString& Word : Words)
	{
		const FParts P = Split(Word);
		if (!P.bBroken && Word.Len() <= MaxLen && IsIp(P.Host)) { return Word; }
	}
	for (const FString& Word : Words)
	{
		// Un nom de machine ressemble à un mot : dans une phrase, il lui faut un point et un port ; seul, l'un des deux
		const FParts P = Split(Word);
		const bool bPort = P.bPort && Decimal(P.Port, 99999) >= 0;
		const bool bDot = P.Host.Contains(TEXT(".")) || P.Host == FString(TEXT("localhost"));
		if (!P.bBroken && (bPort || !P.bPort) && Word.Len() <= MaxLen && IsName(P.Host) && (Words.Num() == 1 ? bPort || bDot : bPort && bDot)) { return Word; }
	}
	return FString();
}

bool BSMenuAddress::IsPublic(const FString& Address)
{
	using namespace BSMenuAddressDetail;
	if (Address.IsEmpty()) { return false; }
	if (BSNetCode::IsDoubtful(Address)) { return true; } // peut-être un code à un signe près : il en dirait trop
	if (BSNetCode::IsMeant(Address))
	{
		// Un code contient l'adresse : c'est elle qu'on juge. Mal recopié, il en dit encore presque tout : masqué
		const BSNetCode::FRead Code = BSNetCode::Read(Address);
		return !Code.IsOk() || IsPublic(Code.Address);
	}
	const FString Host = Split(Address).Host;
	int32 V[4];
	if (ReadV4(Host, V))
	{
		return !(V[0] == 10 || V[0] == 127 || (V[0] == 192 && V[1] == 168) || (V[0] == 172 && V[1] >= 16 && V[1] <= 31) || (V[0] == 169 && V[1] == 254)
			|| (V[0] == 100 && V[1] >= 64 && V[1] <= 127)); // 100.64.0.0/10 : réseaux privés Tailscale
	}
	if (IsV6(Host))
	{
		const TCHAR A = Low(At(Host, 0));
		const TCHAR B = Low(At(Host, 1));
		const TCHAR C = Host.Len() > 2 ? Low(At(Host, 2)) : TEXT(' ');
		return !(Host == FString(TEXT("::1")) || (A == TEXT('f') && (B == TEXT('c') || B == TEXT('d'))) || (A == TEXT('f') && B == TEXT('e') && (C == TEXT('8') || C == TEXT('9') || C == TEXT('a') || C == TEXT('b'))));
	}
	if (IsName(Host))
	{
		return Host.Contains(TEXT(".")) && !Host.EndsWith(TEXT(".local")) && !Host.EndsWith(TEXT(".lan"));
	}
	return true; // illisible : peut-être une adresse publique mal recopiée
}
