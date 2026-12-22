#include "BSSelfTestMore.h"
void ABSSelfAbstrait::Demande_Implementation() { Appelee(); }
float ABSSelfAbstrait::SansCorps() const
{
	const double Grand = 2.0;
	const int32 Petit{Grand};   // ATTENDU: narrow
	const FVector* Temporaire = &FVector(1.0, 2.0, 3.0);   // ATTENDU: temporary
	return Temporaire ? 1.f : float(Petit);
}
