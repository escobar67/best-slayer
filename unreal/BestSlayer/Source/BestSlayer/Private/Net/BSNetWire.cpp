#include "Net/BSNetWire.h"

#include <cmath>
#include <cstring>

namespace BSNetWire
{
	int32 RoundAway(double V)
	{
		return static_cast<int32>(V < 0.0 ? -std::floor(-V + 0.5) : std::floor(V + 0.5));
	}

	double PosMod(double V, double M)
	{
		const double R = std::fmod(V, M);
		return R < 0.0 ? R + M : R;
	}

	double WrapPi(double Yaw)
	{
		return Yaw - TwoPi * std::floor((Yaw + OnePi) / TwoPi);
	}

	bool Finite(double V)
	{
		return std::isfinite(V);
	}

	bool FiniteVec(const FVector& V)
	{
		return Finite(V.X) && Finite(V.Y) && Finite(V.Z);
	}

	int32 Q16(double V, double Lo, double Hi)
	{
		const double Safe = Finite(V) ? V : Lo;
		const double Part = (Safe - Lo) / (Hi - Lo);
		return Part <= 0.0 ? 0 : (Part >= 1.0 ? 65535 : RoundAway(Part * 65535.0));
	}

	double DQ16(int32 Q, double Lo, double Hi)
	{
		return Lo + static_cast<double>(Q) / 65535.0 * (Hi - Lo);
	}

	int32 Q8(double Ratio)
	{
		return Ratio >= 1.0 ? 255 : (Ratio > 0.0 ? RoundAway(Ratio * 255.0) : 0);
	}

	double LerpAngle(double A, double B, double W)
	{
		const double Diff = std::fmod(B - A, TwoPi);
		return A + (std::fmod(2.0 * Diff, TwoPi) - Diff) * W;
	}
}

void FBSNetWriter::U16(int32 V)
{
	U8(V);
	U8(V >> 8);
}

void FBSNetWriter::U32(uint32 V)
{
	U16(static_cast<int32>(V & 0xFFFFu));
	U16(static_cast<int32>(V >> 16));
}

void FBSNetWriter::F32(double V)
{
	const float Narrow = BSNetWire::Finite(V) ? static_cast<float>(V) : 0.f;
	uint32 Bits = 0;
	std::memcpy(&Bits, &Narrow, sizeof(Bits));
	U32(Bits);
}

void FBSNetWriter::Vec(const FVector& V)
{
	F32(V.X);
	F32(V.Y);
	F32(V.Z);
}

void FBSNetWriter::VecQ(const FVector& V, const FVector& Lo, const FVector& Hi)
{
	U16(BSNetWire::Q16(V.X, Lo.X, Hi.X));
	U16(BSNetWire::Q16(V.Y, Lo.Y, Hi.Y));
	U16(BSNetWire::Q16(V.Z, Lo.Z, Hi.Z));
}

void FBSNetWriter::Text(const FString& V)
{
	const int32 Count = FMath::Min(V.Len(), 255);
	U8(Count);
	const TCHAR* Chars = *V;
	for (int32 I = 0; I < Count; ++I)
	{
		U16(static_cast<int32>(Chars[I]) & (sizeof(TCHAR) == 1 ? 0xFF : 0xFFFF));
	}
}

void FBSNetWriter::Blob(const TArray<uint8>& V)
{
	U16(V.Num());
	Raw(V);
}

void FBSNetWriter::Raw(const TArray<uint8>& V)
{
	for (const uint8 B : V)
	{
		Bytes.Add(B);
	}
}

bool FBSNetReader::Need(int32 Count)
{
	if (bBad || Count < 0 || Count > Left())
	{
		bBad = true;
		return false;
	}
	return true;
}

int32 FBSNetReader::U8()
{
	return Need(1) ? static_cast<int32>(Source[At++]) : 0;
}

int32 FBSNetReader::U16()
{
	if (!Need(2))
	{
		return 0;
	}
	const int32 Low = U8();
	return Low | (U8() << 8);
}

uint32 FBSNetReader::U32()
{
	if (!Need(4))
	{
		return 0;
	}
	const uint32 Low = static_cast<uint32>(U16());
	return Low | (static_cast<uint32>(U16()) << 16);
}

float FBSNetReader::F32()
{
	const uint32 Bits = U32();
	float Out = 0.f;
	std::memcpy(&Out, &Bits, sizeof(Out));
	if (!BSNetWire::Finite(Out))
	{
		bBad = true;
		return 0.f;
	}
	return Out;
}

bool FBSNetReader::Bool()
{
	const int32 V = U8();
	if (V > 1)
	{
		bBad = true;
	}
	return V == 1;
}

FVector FBSNetReader::Vec()
{
	const float X = F32();
	const float Y = F32();
	const float Z = F32();
	return FVector(X, Y, Z);
}

FVector FBSNetReader::VecQ(const FVector& Lo, const FVector& Hi)
{
	const int32 X = U16();
	const int32 Y = U16();
	const int32 Z = U16();
	return FVector(BSNetWire::DQ16(X, Lo.X, Hi.X), BSNetWire::DQ16(Y, Lo.Y, Hi.Y), BSNetWire::DQ16(Z, Lo.Z, Hi.Z));
}

FString FBSNetReader::Text(int32 MaxLen)
{
	const int32 Count = U8();
	FString Out;
	if (Count > MaxLen || !Need(Count * 2))
	{
		bBad = true;
		return Out;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		const int32 Code = U16();
		if (Code == 0)
		{
			bBad = true;   // un zéro couperait le texte en silence
			return FString();
		}
		const TCHAR One[2] = { static_cast<TCHAR>(Code), static_cast<TCHAR>(0) };
		Out = Out + FString(One);
	}
	return Out;
}

TArray<uint8> FBSNetReader::Blob(int32 MaxLen)
{
	const int32 Count = U16();
	TArray<uint8> Out;
	if (Count > MaxLen || !Need(Count))
	{
		bBad = true;
		return Out;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		Out.Add(static_cast<uint8>(U8()));
	}
	return Out;
}
