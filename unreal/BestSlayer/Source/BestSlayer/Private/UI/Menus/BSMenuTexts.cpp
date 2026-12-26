#include "UI/Menus/BSMenuTexts.h"

#include "Core/BSLangue.h"

namespace BSMenuTextsDetail
{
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
	// Le fichier de réglages est lu à la suite : sa phrase remplace celle du jeu commun
	TArray<FEntry> Read;
	BSLangue::ReadPo(PoText, [&Read](const FString& Id, const FString& Value)
	{
		if (IsKey(Id)) { Read.Add(FEntry{Id, BSMenuFormat::Curly(Value)}); }
	});
	TArray<int32> Order;
	for (int32 I = 0; I < Read.Num(); ++I) { Order.Add(I); }
	Order.Sort([&Read](int32 A, int32 B) { return Read[A].Key == Read[B].Key ? A < B : Read[A].Key < Read[B].Key; });
	for (const int32 I : Order)
	{
		if (Entries.Num() > 0 && Entries.Last().Key == Read[I].Key) { Entries.Last() = Read[I]; }
		else { Entries.Add(Read[I]); }
	}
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
	if (!BSLangue::IsFrench())
	{
#ifdef BS_CLOUD_TESTS
		if (BSLangue::State().Now == EBSLangue::Essai) { const int32 At = Find(Key); return At >= 0 ? BSLangue::Tr(Entries[At].Text) : Key; }
#endif
		if (const FString* Found = BSLangue::Find(*Key)) { return *Found; }
		BSLangue::NoteMissing(Key);
	}
	const int32 I = Find(Key);
	return I >= 0 ? Entries[I].Text : Key;
}

FString FBSMenuTexts::Fill(const FString& Template, const TArray<FString>& Args) { return BSLangue::Fill(Template, Args); }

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
		Out = FString(BSLangue::Thousands()) + Digits + Out;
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
	return Seconds > 0.f && Pace < 0.999f ? BSLangue::Fill(BS_TR("%s à %d %%"), {Time, FString::FromInt(FMath::RoundToInt(Pace * 100.f))}) : Time;
}

FString BSMenuFormat::SignedPercent(float Multiplier)
{
	const int32 Percent = FMath::RoundToInt((Multiplier - 1.f) * 100.f);
	const FString Digits = BSLangue::Percent(Percent < 0 ? -Percent : Percent);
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
		return FString(TEXT("< ")) + BSLangue::Percent(1);
	}
	return BSLangue::Percent(FMath::RoundToInt(Ratio * 100.f));
}

FString BSMenuFormat::OneDecimal(float Value)
{
	const int32 Tenths = FMath::RoundToInt((Value < 0.f ? -Value : Value) * 10.f);
	const FString Digits = FString::FromInt(Tenths / 10) + FString(BSLangue::Comma()) + FString::FromInt(Tenths % 10);
	return Value < 0.f && Tenths > 0 ? FString(TEXT("−")) + Digits : Digits;
}

FString BSMenuFormat::Upper(const FString& Text) { return BSLangue::Upper(Text); }
