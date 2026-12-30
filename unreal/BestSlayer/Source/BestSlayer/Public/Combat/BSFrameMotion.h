#pragma once

#include "CoreMinimal.h"

/**
 * Le combat avance à 60 ticks par seconde, l'image à son propre rythme. Sous 60 images/s, le moteur déplace le héros une
 * fois pour plusieurs ticks : il reçoit la moyenne de leurs vitesses, puis le combat reprend la sienne. Unités libres.
 */
struct FBSFrameMotion
{
	void BeginFrame() { Sum = FVector(0, 0, 0); Ticks = 0; }
	void AddTick(const FVector& Velocity) { Sum = Sum + FVector(Velocity.X, Velocity.Y, 0.0); ++Ticks; }
	/** Vitesse à donner au moteur pour cette image ; la hauteur reste celle du dernier tick. */
	FVector EndFrame(const FVector& Last)
	{
		if (Ticks <= 1) { return Last; }
		Own = Last;
		Sent = FVector(Sum.X / Ticks, Sum.Y / Ticks, Last.Z);
		bSent = true;
		return Sent;
	}
	/** Vitesse d'où le combat repart : la sienne, sauf si le décor a freiné le héros (écart d'au moins Tolerance). */
	FVector Resume(const FVector& Current, double Tolerance)
	{
		if (!bSent) { return Current; }
		bSent = false;
		const FVector Gap = Current - Sent;
		return Gap.X * Gap.X + Gap.Y * Gap.Y < Tolerance * Tolerance ? FVector(Own.X, Own.Y, Current.Z) : Current;
	}
	void Reset() { bSent = false; BeginFrame(); }

private:
	FVector Sum = FVector(0, 0, 0);
	FVector Own = FVector(0, 0, 0);
	FVector Sent = FVector(0, 0, 0);
	int32 Ticks = 0;
	bool bSent = false;
};
