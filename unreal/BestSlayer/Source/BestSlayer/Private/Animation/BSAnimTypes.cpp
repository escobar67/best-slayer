#include "Animation/BSAnimTypes.h"

float BSAnimMath::Wrap(float X, float L)
{
	if (L <= 0.f)
	{
		return 0.f;
	}
	const float N = static_cast<float>(static_cast<int64>(X / L));
	float R = X - N * L;
	if (R < 0.f)
	{
		R += L;
	}
	return R >= L ? 0.f : R;
}

float BSAnimMath::Lerp(float A, float B, float T)
{
	return A + (B - A) * T;
}

float BSAnimMath::SmoothK(float Rate, float Dt)
{
	return 1.f - FMath::Exp(-Rate * Dt);
}

FVector BSAnimMath::Cross(const FVector& A, const FVector& B)
{
	return FVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X);
}
