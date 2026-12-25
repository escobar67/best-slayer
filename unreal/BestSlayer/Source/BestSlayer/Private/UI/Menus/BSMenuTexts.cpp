#include "UI/Menus/BSMenuTexts.h"

namespace BSMenuTextsDetail
{
	/** Contenu entre le premier et le dernier guillemet de la ligne [Start, End), échappements compris. */
	FString Quoted(const FString& All, int32 Start, int32 End)
	{
		const TCHAR* P = *All;
		int32 A = Start;
		while (A < End && P[A] != '"')
		{
			++A;
		}
		int32 B = End - 1;
		while (B > A && P[B] != '"')
		{
			--B;
		}
		FString Out;
		int32 Run = A + 1;
		for (int32 I = A + 1; I < B; ++I)
		{
			if (P[I] != '\\' || I + 1 >= B)
			{
				continue;
			}
			Out = Out + All.Mid(Run, I - Run);
			Out = Out + (P[I + 1] == 'n' ? FString(TEXT("\n")) : All.Mid(I + 1, 1));
			Run = I + 2;
			++I;
		}
		return Run < B ? Out + All.Mid(Run, B - Run) : Out;
	}

	bool LineStarts(const TCHAR* P, int32 Start, int32 End, const TCHAR* Word)
	{
		int32 I = Start;
		for (; *Word != 0; ++Word, ++I)
		{
			if (I >= End || P[I] != *Word)
			{
				return false;
			}
		}
		return true;
	}

	/** Clé à points sans espace : « pause.sheet.kills ». */
	bool IsKey(const FString& Id)
	{
		bool bDot = false;
		for (const TCHAR* P = *Id; *P != 0; ++P)
		{
			if (*P == ' ')
			{
				return false;
			}
			bDot = bDot || *P == '.';
		}
		return bDot;
	}

	FString TwoDigits(int32 V)
	{
		return V < 10 ? FString(TEXT("0")) + FString::FromInt(V) : FString::FromInt(V);
	}
}

int32 FBSMenuTexts::ParsePo(const FString& PoText)
{
	using namespace BSMenuTextsDetail;
	Entries.Reset();
	const TCHAR* P = *PoText;
	const int32 N = PoText.Len();
	FString Id;
	FString Value;
	int32 Mode = 0; // 1 : msgid en cours, 2 : msgstr en cours
	auto Flush = [&]()
	{
		if (Mode == 2 && !Value.IsEmpty() && IsKey(Id))
		{
			Entries.Add(FEntry{Id, BSMenuFormat::Curly(Value)});
		}
	};
	int32 Start = 0;
	for (int32 I = 0; I <= N; ++I)
	{
		if (I < N && P[I] != '\n')
		{
			continue;
		}
		if (LineStarts(P, Start, I, TEXT("msgid ")))
		{
			Flush();
			Id = Quoted(PoText, Start, I);
			Value = FString();
			Mode = 1;
		}
		else if (LineStarts(P, Start, I, TEXT("msgstr ")))
		{
			Value = Quoted(PoText, Start, I);
			Mode = 2;
		}
		else if (LineStarts(P, Start, I, TEXT("\"")))
		{
			if (Mode == 1)
			{
				Id = Id + Quoted(PoText, Start, I);
			}
			else if (Mode == 2)
			{
				Value = Value + Quoted(PoText, Start, I);
			}
		}
		Start = I + 1;
	}
	Flush();
	Entries.Sort([](const FEntry& A, const FEntry& B) { return A.Key < B.Key; });
	return Entries.Num();
}

void FBSMenuTexts::Put(const FString& Key, const FString& Text)
{
	const int32 At = Find(Key);
	if (At >= 0)
	{
		Entries[At].Text = Text;
		return;
	}
	Entries.Add(FEntry{Key, Text});
	Entries.Sort([](const FEntry& A, const FEntry& B) { return A.Key < B.Key; });
}

int32 FBSMenuTexts::Find(const FString& Key) const
{
	int32 Lo = 0;
	int32 Hi = Entries.Num() - 1;
	while (Lo <= Hi)
	{
		const int32 Mid = (Lo + Hi) / 2;
		if (Entries[Mid].Key == Key)
		{
			return Mid;
		}
		if (Entries[Mid].Key < Key)
		{
			Lo = Mid + 1;
		}
		else
		{
			Hi = Mid - 1;
		}
	}
	return -1;
}

FString FBSMenuTexts::Get(const FString& Key) const
{
	const int32 I = Find(Key);
	return I >= 0 ? Entries[I].Text : Key;
}

FString FBSMenuTexts::Fill(const FString& Template, const TArray<FString>& Args)
{
	const TCHAR* P = *Template;
	const int32 N = Template.Len();
	FString Out;
	int32 Run = 0;
	int32 Arg = 0;
	for (int32 I = 0; I < N; ++I)
	{
		if (P[I] != '%' || I + 1 >= N)
		{
			continue;
		}
		if (P[I + 1] == '%')
		{
			Out = Out + Template.Mid(Run, I + 1 - Run);
			Run = I + 2;
			++I;
			continue;
		}
		int32 J = I + 1;
		while (J < N && (P[J] == '.' || (P[J] >= '0' && P[J] <= '9')))
		{
			++J;
		}
		if (J < N && (P[J] == 'd' || P[J] == 's' || P[J] == 'f'))
		{
			Out = Out + Template.Mid(Run, I - Run);
			if (Args.IsValidIndex(Arg))
			{
				Out = Out + Args[Arg];
			}
			++Arg;
			Run = J + 1;
			I = J;
		}
	}
	return Run < N ? Out + Template.Mid(Run, N - Run) : Out;
}

FString BSMenuFormat::GroupDigits(int64 Value)
{
	int64 Rest = Value < 0 ? -Value : Value;
	FString Out;
	while (Rest >= 1000)
	{
		const int32 Part = static_cast<int32>(Rest % 1000);
		FString Digits = FString::FromInt(Part);
		while (Digits.Len() < 3)
		{
			Digits = FString(TEXT("0")) + Digits;
		}
		Out = FString(TEXT("\u00A0")) + Digits + Out;
		Rest /= 1000;
	}
	Out = FString::FromInt(static_cast<int32>(Rest)) + Out;
	return Value < 0 ? FString(TEXT("−")) + Out : Out;
}

FString BSMenuFormat::Clock(float Seconds)
{
	using namespace BSMenuTextsDetail;
	const int32 Total = FMath::Max(FMath::FloorToInt(Seconds), 0);
	const int32 Hours = Total / 3600;
	const int32 Minutes = (Total / 60) % 60;
	const FString Tail = FString(TEXT(":")) + TwoDigits(Total % 60);
	if (Hours > 0)
	{
		return FString::FromInt(Hours) + FString(TEXT(":")) + TwoDigits(Minutes) + Tail;
	}
	return FString::FromInt(Minutes) + Tail;
}

FString BSMenuFormat::ClockOrDash(float Seconds)
{
	return Seconds > 0.f ? Clock(Seconds) : FString(TEXT("—"));
}

FString BSMenuFormat::RecordTime(float Seconds, float Pace)
{
	const FString Time = ClockOrDash(Seconds);
	return Seconds > 0.f && Pace < 0.999f ? Time + FString(TEXT(" à ")) + FString::FromInt(FMath::RoundToInt(Pace * 100.f)) + FString(TEXT(" %")) : Time;
}

FString BSMenuFormat::SignedPercent(float Multiplier)
{
	const int32 Percent = FMath::RoundToInt((Multiplier - 1.f) * 100.f);
	const FString Digits = FString::FromInt(Percent < 0 ? -Percent : Percent) + FString(TEXT("\u00A0%"));
	if (Percent == 0)
	{
		return Digits;
	}
	return (Percent > 0 ? FString(TEXT("+")) : FString(TEXT("−"))) + Digits;
}

FString BSMenuFormat::Share(float Ratio)
{
	if (Ratio > 0.f && Ratio < 0.005f)
	{
		return FString(TEXT("< 1\u00A0%"));
	}
	return FString::FromInt(FMath::RoundToInt(Ratio * 100.f)) + FString(TEXT("\u00A0%"));
}

FString BSMenuFormat::OneDecimal(float Value)
{
	const int32 Tenths = FMath::RoundToInt((Value < 0.f ? -Value : Value) * 10.f);
	const FString Digits = FString::FromInt(Tenths / 10) + FString(TEXT(",")) + FString::FromInt(Tenths % 10);
	return Value < 0.f && Tenths > 0 ? FString(TEXT("−")) + Digits : Digits;
}

FString BSMenuFormat::Upper(const FString& Text)
{
#ifdef BS_CLOUD_TESTS
	// Cloud : chaînes UTF-8 d'octets ; les lettres accentuées latines (C3 A0..BE) passent en capitales (C3 80..9E)
	FString Out;
	const int32 N = Text.Len();
	const TCHAR* P = *Text;
	bool bAccent = false;
	for (int32 I = 0; I < N; ++I)
	{
		const unsigned char C = static_cast<unsigned char>(P[I]);
		TCHAR Up[2] = {P[I], 0};
		if (bAccent && C >= 0xA0 && C <= 0xBE && C != 0xB7)
		{
			Up[0] = static_cast<TCHAR>(C - 0x20);
		}
		else if (C >= 'a' && C <= 'z')
		{
			Up[0] = static_cast<TCHAR>(C - 32);
		}
		bAccent = C == 0xC3;
		Out = Out + (C == 0x27 ? FString(TEXT("’")) : FString(Up));
	}
	return Out;
#else
	// FString::ToUpper ne change que les lettres sans accent sur certaines plateformes : les accents français à la main
	const FString Upper = Text.ToUpper();
	FString Out;
	for (int32 I = 0; I < Upper.Len(); ++I)
	{
		const int32 C = static_cast<int32>(Upper[I]);
		if (C == 0x27)
		{
			Out.AppendChar(static_cast<TCHAR>(0x2019)); // apostrophe typographique, comme les noms écrits à la main
			continue;
		}
		const bool bLower = C >= 0x00E0 && C <= 0x00FE && C != 0x00F7;
		Out.AppendChar(static_cast<TCHAR>(bLower ? C - 0x20 : (C == 0x0153 ? 0x0152 : C)));
	}
	return Out;
#endif
}
