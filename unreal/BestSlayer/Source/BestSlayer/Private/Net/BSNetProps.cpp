#include "Net/BSNetProps.h"
#include "Net/BSNetWire.h"

#include <cmath>

bool FBSNetPropState::Same(const FBSNetPropState& Other) const
{
	return bVisible == Other.bVisible && FMath::Abs(Alpha - Other.Alpha) < 0.004f && (Origin - Other.Origin).Size() < 0.01
		&& (AxisX - Other.AxisX).Size() < 0.01 && (AxisY - Other.AxisY).Size() < 0.01 && (AxisZ - Other.AxisZ).Size() < 0.01;
}

int32 BSNetProps::ToHalf(double Value)
{
	if (!BSNetWire::Finite(Value))
	{
		return 0;
	}
	const int32 SignBit = Value < 0.0 ? 0x8000 : 0;
	const double Size = FMath::Min(FMath::Abs(Value), 60000.0);
	if (Size < 6.103515625e-05)   // sous-normal : pas de 2^-24
	{
		return SignBit | static_cast<int32>(std::nearbyint(Size * 16777216.0));
	}
	int32 Power = 0;
	const double Part = std::frexp(Size, &Power);   // Part dans [0,5 ; 1[
	// Une mantisse arrondie à 1024 passe d'elle-même à l'exposant suivant
	return SignBit | (((Power + 14) << 10) + static_cast<int32>(std::nearbyint((Part * 2.0 - 1.0) * 1024.0)));
}

double BSNetProps::FromHalf(int32 Bits)
{
	const double SignOf = (Bits & 0x8000) != 0 ? -1.0 : 1.0;
	const int32 Power = (Bits >> 10) & 31;
	const double Part = static_cast<double>(Bits & 1023);
	if (Power == 31)
	{
		return std::nan("");
	}
	return SignOf * (Power == 0 ? Part / 16777216.0 : std::ldexp(1.0 + Part / 1024.0, Power - 15));
}

void BSNetProps::Pack(TArray<uint8>& Out, const FBSNetPropState& State, const FVector& Lo, const FVector& Hi)
{
	FBSNetWriter W;
	W.U16(State.Id);
	W.VecQ(State.Origin, Lo, Hi);
	const FVector* Axes[3] = { &State.AxisX, &State.AxisY, &State.AxisZ };
	for (const FVector* Axis : Axes)
	{
		W.U16(ToHalf(Axis->X));
		W.U16(ToHalf(Axis->Y));
		W.U16(ToHalf(Axis->Z));
	}
	const bool bAlpha = State.Alpha >= 0.f;
	W.U8(bAlpha ? BSNetWire::Q8(State.Alpha) : 255);
	W.U8((State.bVisible ? 1 : 0) | (bAlpha ? 2 : 0));
	for (const uint8 B : W.Bytes)
	{
		Out.Add(B);
	}
}

bool BSNetProps::Unpack(const TArray<uint8>& Bytes, const FVector& Lo, const FVector& Hi, TArray<FBSNetPropState>& Out)
{
	Out.Reset();
	if (Bytes.Num() % UpdateBytes != 0)
	{
		return false;
	}
	FBSNetReader R(Bytes);
	while (R.Left() > 0)
	{
		FBSNetPropState S;
		S.Id = R.U16();
		S.Origin = R.VecQ(Lo, Hi);
		FVector* Axes[3] = { &S.AxisX, &S.AxisY, &S.AxisZ };
		for (FVector* Axis : Axes)
		{
			const double X = FromHalf(R.U16());
			const double Y = FromHalf(R.U16());
			const double Z = FromHalf(R.U16());
			*Axis = FVector(X, Y, Z);
			if (!BSNetWire::FiniteVec(*Axis))
			{
				Out.Reset();
				return false;
			}
		}
		const int32 Alpha = R.U8();
		const int32 Flags = R.U8();
		S.bVisible = (Flags & 1) != 0;
		S.Alpha = (Flags & 2) != 0 ? static_cast<float>(Alpha) / 255.f : -1.f;
		Out.Add(S);
	}
	return true;
}
