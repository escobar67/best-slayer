#include "Net/BSNetCode.h"

#include "Net/BSNetHandshake.h"

namespace BSNetCodeImpl
{
	const TCHAR* const Signs = TEXT("23456789ABCDEFGHJKMNPQRSTUVWXYZ");
	constexpr int32 Base = 31;
	constexpr int32 Data = BSNetCode::Len - 1;
	/** 31^7 : valeurs possibles avant le signe de contrôle. */
	constexpr uint64 Room = 27512614111ull;
	/** Brasse la valeur : deux postes voisins n'ont pas des codes presque pareils, faciles à confondre. */
	constexpr uint64 Stir = 184467443ull;

	int32 ValueOf(TCHAR C)
	{
		const TCHAR Big = C >= TEXT('a') && C <= TEXT('z') ? static_cast<TCHAR>(C - TEXT('a') + TEXT('A')) : C;
		for (int32 I = 0; I < Base; ++I)
		{
			if (Signs[I] == Big) { return I; }
		}
		return -1;
	}

	bool IsGap(TCHAR C) { return C == TEXT('-') || C == TEXT(' '); }
	bool IsAlnum(TCHAR C) { return (C >= TEXT('0') && C <= TEXT('9')) || (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')); }

	FString Sign(int32 Value)
	{
		const TCHAR One[2] = {Signs[Value], TEXT('\0')};
		return FString(One);
	}

	FString Compact(const FString& Text)
	{
		FString Out;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			if (!IsGap((*Text)[I])) { Out = Out + Text.Mid(I, 1); }
		}
		return Out;
	}

	/** Inverse de Stir modulo Room (Euclide étendu). */
	uint64 Unstir()
	{
		int64 A = static_cast<int64>(Stir);
		int64 B = static_cast<int64>(Room);
		int64 X = 1;
		int64 Y = 0;
		while (B != 0)
		{
			const int64 Q = A / B;
			const int64 R = A - Q * B;
			A = B;
			B = R;
			const int64 Z = X - Q * Y;
			X = Y;
			Y = Z;
		}
		return static_cast<uint64>(X < 0 ? X + static_cast<int64>(Room) : X);
	}

	bool Bytes(const FString& Address, uint64& Out)
	{
		const BSNetAddress::EKind Kind = BSNetAddress::KindOf(Address);
		if (Kind == BSNetAddress::EKind::None) { return false; }
		uint64 Whole = 0;
		uint64 Part = 0;
		for (int32 I = 0; I <= Address.Len(); ++I)
		{
			if (I == Address.Len() || (*Address)[I] == TEXT('.'))
			{
				Whole = Whole * 256 + Part;
				Part = 0;
			}
			else { Part = Part * 10 + static_cast<uint64>((*Address)[I] - TEXT('0')); }
		}
		const uint64 First = Whole >> 24;
		Out = Whole;
		return First != 0 && First < 224; // ni « toutes les adresses », ni multidiffusion
	}
}

FString BSNetCode::Alphabet() { return FString(BSNetCodeImpl::Signs); }

FString BSNetCode::Make(const FString& Address, int32 PortStep)
{
	using namespace BSNetCodeImpl;
	uint64 Ip = 0;
	if (PortStep < 0 || PortStep >= Ports || !Bytes(Address, Ip)) { return FString(); }
	uint64 V = ((static_cast<uint64>(PortStep) << 32) + Ip) * Stir % Room;
	int32 Digits[Data] = {};
	for (int32 I = Data - 1; I >= 0; --I)
	{
		Digits[I] = static_cast<int32>(V % Base);
		V /= Base;
	}
	FString Out;
	int32 Sum = 0;
	for (int32 I = 0; I < Data; ++I)
	{
		Out = Out + Sign(Digits[I]);
		Sum += Digits[I] * (I + 2);
	}
	return Pretty(Out + Sign(Sum % Base));
}

BSNetCode::FRead BSNetCode::Read(const FString& Text)
{
	using namespace BSNetCodeImpl;
	const FString Code = Compact(Text);
	FRead Out;
	uint64 V = 0;
	int32 Sum = 0;
	for (int32 I = 0; I < Code.Len(); ++I)
	{
		const int32 Value = ValueOf((*Code)[I]);
		if (Value < 0)
		{
			Out.Error = TEXT("code_letters");
			return Out;
		}
		if (I < Data)
		{
			V = V * Base + static_cast<uint64>(Value);
			Sum += Value * (I + 2);
		}
		else if (I == Data) { Sum = (Sum + Base - Value) % Base; }
	}
	if (Code.Len() != Len)
	{
		Out.Error = TEXT("code_length");
		return Out;
	}
	static const uint64 Back = Unstir();
	// Produit de deux nombres de 35 bits : par moitiés, pour tenir dans 64
	const uint64 High = (V >> 18) * Back % Room;
	const uint64 Plain = ((High << 18) % Room + (V & 0x3FFFF) * Back % Room) % Room;
	const uint64 Step = Plain >> 32;
	const FString Ip = FString::FromInt(static_cast<int32>((Plain >> 24) & 255)) + TEXT(".") + FString::FromInt(static_cast<int32>((Plain >> 16) & 255)) + TEXT(".")
		+ FString::FromInt(static_cast<int32>((Plain >> 8) & 255)) + TEXT(".") + FString::FromInt(static_cast<int32>(Plain & 255));
	uint64 Check = 0;
	if (Sum != 0 || Step >= static_cast<uint64>(Ports) || !Bytes(Ip, Check))
	{
		Out.Error = TEXT("code_typo");
		return Out;
	}
	Out.Address = Ip;
	Out.PortStep = static_cast<int32>(Step);
	return Out;
}

bool BSNetCode::IsPartial(const FString& Text)
{
	int32 Seen = 0;
	for (int32 I = 0; I < Text.Len(); ++I)
	{
		if (BSNetCodeImpl::IsGap((*Text)[I])) { continue; }
		if (BSNetCodeImpl::ValueOf((*Text)[I]) < 0) { return false; }
		++Seen;
	}
	return Seen > 0 && Seen <= Len;
}

namespace BSNetCodeImpl
{
	/** « gamespc2 », « SALON » : des lettres, puis des chiffres ou rien, comme un nom de machine. Un vrai code sur sept a cette forme : son contrôle tranche. */
	bool LooksLikeName(const FString& Text)
	{
		bool bEnd = false;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			const bool bNumber = (*Text)[I] >= TEXT('0') && (*Text)[I] <= TEXT('9');
			if (I == 0 ? bNumber : bEnd && !bNumber) { return false; }
			bEnd = bNumber;
		}
		return !Text.IsEmpty();
	}
}

bool BSNetCode::IsDoubtful(const FString& Text)
{
	const bool bCut = Text.Len() == Len + 1 && (*Text)[Len / 2] == TEXT('-');
	const FString Word = bCut ? Text.Mid(0, Len / 2) + Text.Mid(Len / 2 + 1, Len / 2) : Text;
	return Word.Len() == Len && IsPartial(Word) && BSNetCodeImpl::LooksLikeName(Word) && !Read(Word).IsOk();
}

bool BSNetCode::IsMeant(const FString& Text)
{
	if (IsDoubtful(Text)) { return false; }
	int32 Gaps = 0;
	int32 At = -1;
	bool bDigit = false;
	bool bLetter = false;
	for (int32 I = 0; I < Text.Len(); ++I)
	{
		const TCHAR C = (*Text)[I];
		if (BSNetCodeImpl::IsGap(C))
		{
			++Gaps;
			At = I;
			continue;
		}
		if (!BSNetCodeImpl::IsAlnum(C)) { return false; }
		const bool bNumber = C >= TEXT('0') && C <= TEXT('9');
		bDigit = bDigit || bNumber;
		bLetter = bLetter || !bNumber;
	}
	const int32 Count = Text.Len() - Gaps;
	if (Gaps == 0 && BSNetCodeImpl::LooksLikeName(Text)) { return Read(Text).IsOk(); }
	if (Gaps == 1) { return At == Len / 2 && Count >= Len - 2 && Count <= Len + 1; }
	return Gaps == 0 && ((Count == Len && IsPartial(Text)) || (bDigit && bLetter && Count >= Len - 2 && Count <= Len + 1));
}

FString BSNetCode::Pretty(const FString& Text)
{
	const FString Code = BSNetCodeImpl::Compact(Text);
	FString Out;
	for (int32 I = 0; I < Code.Len(); ++I)
	{
		const int32 Value = BSNetCodeImpl::ValueOf((*Code)[I]);
		if (I == Len / 2) { Out = Out + TEXT("-"); }
		Out = Out + (Value >= 0 ? BSNetCodeImpl::Sign(Value) : Code.Mid(I, 1));
	}
	return Out;
}

FString BSNetCode::Find(const FString& Text)
{
	using namespace BSNetCodeImpl;
	TArray<FString> Words;
	int32 From = 0;
	for (int32 I = 0; I <= Text.Len(); ++I)
	{
		const TCHAR C = I < Text.Len() ? (*Text)[I] : TEXT(' ');
		if (IsAlnum(C) || C == TEXT('-')) { continue; }
		if (I > From) { Words.Add(Text.Mid(From, I - From)); }
		From = I + 1;
	}
	for (const FString& Word : Words)
	{
		// Un mot de huit lettres passe parfois le contrôle : dans une phrase, il faut le tiret que le jeu écrit toujours
		const bool bCut = Word.Len() == Len + 1 && (*Word)[Len / 2] == TEXT('-');
		if ((bCut || Words.Num() == 1) && Read(Word).IsOk()) { return Pretty(Word); }
	}
	if (Words.Num() == 2 && Words[0].Len() == Len / 2 && Words[1].Len() == Len / 2 && Read(Words[0] + Words[1]).IsOk()) { return Pretty(Words[0] + Words[1]); }
	return Words.Num() == 1 && IsMeant(Words[0]) ? Pretty(Words[0]) : FString();
}

FString BSNetCode::Spoken(const FString& Code)
{
	// Mots du monde du jeu, loin les uns des autres à l'oreille : B, D, P, T ou M, N se confondent au téléphone
	static const TCHAR* const Words[] = {TEXT("Acier"), TEXT("Braise"), TEXT("Cuivre"), TEXT("Dague"), TEXT("Enclume"), TEXT("Forge"), TEXT("Garde"), TEXT("Hache"), TEXT("Javelot"),
		TEXT("Kilo"), TEXT("Marteau"), TEXT("Nuit"), TEXT("Piston"), TEXT("Quai"), TEXT("Rouille"), TEXT("Scie"), TEXT("Treuil"), TEXT("Usine"), TEXT("Vapeur"), TEXT("Wagon"),
		TEXT("Xylophone"), TEXT("Yack"), TEXT("Zinc")};
	const FString Plain = BSNetCodeImpl::Compact(Code);
	FString Out;
	for (int32 I = 0; I < Plain.Len(); ++I)
	{
		const int32 Value = BSNetCodeImpl::ValueOf((*Plain)[I]);
		if (Value < 0) { return FString(); }
		Out = Out + (I == 0 ? TEXT("") : I == Len / 2 ? TEXT(", ") : TEXT(" ")) + (Value < 8 ? BSNetCodeImpl::Sign(Value) : FString(Words[Value - 8]));
	}
	return Out;
}

uint32 BSNetCode::Mark(const FString& Code)
{
	const FString Plain = Pretty(Code);
	if (Plain.IsEmpty()) { return 0; }
	uint32 Hash = 2166136261u;
	for (int32 I = 0; I < Plain.Len(); ++I) { Hash = (Hash ^ static_cast<uint32>((*Plain)[I])) * 16777619u; }
	return Hash == 0 ? 1 : Hash;
}
