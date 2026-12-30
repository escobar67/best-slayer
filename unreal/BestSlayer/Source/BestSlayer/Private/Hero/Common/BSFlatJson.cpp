#include "Hero/Common/BSFlatJson.h"

void FBSFlatJson::AddNumber(const FString& Key, float Value)
{
	FEntry& E = Entries.AddDefaulted_GetRef();
	E.Key = Key;
	E.Number = Value;
	E.bIsNumber = true;
}

void FBSFlatJson::SetNumber(const FString& Key, float Value)
{
	for (FEntry& E : Entries)
	{
		if (E.Key == Key)
		{
			E.Number = Value;
			E.bIsNumber = true;
			return;
		}
	}
	AddNumber(Key, Value);
}

void FBSFlatJson::AddText(const FString& Key, const FString& Value)
{
	FEntry& E = Entries.AddDefaulted_GetRef();
	E.Key = Key;
	E.Text = Value;
	E.bIsNumber = false;
}

const FBSFlatJson::FEntry* FBSFlatJson::Find(const FString& Key) const
{
	for (const FEntry& E : Entries)
	{
		if (E.Key == Key)
		{
			return &E;
		}
	}
	return nullptr;
}

bool FBSFlatJson::Number(const FString& Key, float& Out) const
{
	const FEntry* E = Find(Key);
	if (E == nullptr || !E->bIsNumber)
	{
		return false;
	}
	Out = E->Number;
	return true;
}

float FBSFlatJson::NumberOr(const FString& Key, float Default) const
{
	float V = Default;
	return Number(Key, V) ? V : Default;
}

int32 FBSFlatJson::IntOr(const FString& Key, int32 Default) const
{
	float V = 0.f;
	return Number(Key, V) ? FMath::RoundToInt(V) : Default;
}

bool FBSFlatJson::BoolOr(const FString& Key, bool Default) const
{
	float V = 0.f;
	return Number(Key, V) ? V != 0.f : Default;
}

bool FBSFlatJson::Text(const FString& Key, FString& Out) const
{
	const FEntry* E = Find(Key);
	if (E == nullptr || E->bIsNumber)
	{
		return false;
	}
	Out = E->Text;
	return true;
}

FString FBSFlatJson::TextOr(const FString& Key, const FString& Default) const
{
	FString V;
	return Text(Key, V) ? V : Default;
}

bool FBSFlatJson::HasObject(const FString& Prefix) const
{
	const FString Dotted = Prefix + TEXT(".");
	for (const FEntry& E : Entries)
	{
		if (E.Key.StartsWith(Dotted))
		{
			return true;
		}
	}
	return false;
}

int32 FBSFlatJson::ArrayNum(const FString& Prefix) const
{
	int32 Count = 0;
	while (Has(Key(Prefix, Count)) || HasObject(Key(Prefix, Count)))
	{
		++Count;
	}
	return Count;
}

TArray<float> FBSFlatJson::Numbers(const FString& Prefix) const
{
	TArray<float> Out;
	float V = 0.f;
	for (int32 i = 0; Number(Key(Prefix, i), V); ++i)
	{
		Out.Add(V);
	}
	return Out;
}

TArray<FString> FBSFlatJson::Texts(const FString& Prefix) const
{
	TArray<FString> Out;
	FString V;
	for (int32 i = 0; Text(Key(Prefix, i), V); ++i)
	{
		Out.Add(V);
	}
	return Out;
}

bool FBSFlatJson::Range(const FString& Key, float& OutMin, float& OutMax) const
{
	float V = 0.f;
	if (Number(Key, V))
	{
		OutMin = V;
		OutMax = V;
		return true;
	}
	const TArray<float> Pair = Numbers(Key);
	if (Pair.Num() >= 2)
	{
		OutMin = Pair[0];
		OutMax = Pair[1];
		return true;
	}
	return false;
}

FString FBSFlatJson::Key(const FString& Prefix, int32 Index)
{
	return Prefix.IsEmpty() ? FString::FromInt(Index) : Prefix + TEXT(".") + FString::FromInt(Index);
}

FString FBSFlatJson::Key(const FString& Prefix, const FString& Field)
{
	return Prefix.IsEmpty() ? Field : Prefix + TEXT(".") + Field;
}

// --- Lecture avec erreurs ------------------------------------------------------------------------------------------

float FBSFlatReader::Num(const FString& Key) const
{
	float V = 0.f;
	if (!Json.Number(Key, V))
	{
		Errors.Add(File + TEXT(" > ") + Key + TEXT(" : nombre manquant"));
	}
	return V;
}

int32 FBSFlatReader::Int(const FString& Key) const
{
	return FMath::RoundToInt(Num(Key));
}

TArray<float> FBSFlatReader::Nums(const FString& Key, int32 MinCount) const
{
	TArray<float> Out = Json.Numbers(Key);
	if (Out.Num() < MinCount)
	{
		Errors.Add(File + TEXT(" > ") + Key + TEXT(" : liste trop courte"));
	}
	return Out;
}
