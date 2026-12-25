#pragma once

#include "CoreMinimal.h"

/** Ce qu'on dit au joueur la toute première fois qu'il croise un ennemi à règle. Pur, testé dans le cloud. */
namespace BSBestiaryLines
{
	/** Une ligne par ennemi ; faux si ce type n'a pas de règle à apprendre. */
	inline bool Line(const FString& TypeId, FString& OutTitle, FString& OutSub)
	{
		if (TypeId == TEXT("arpenteur"))
		{
			OutTitle = TEXT("Arpenteur");
			OutSub = TEXT("Il coupe le tracé de ton esquive. Esquive, puis fais un pas de côté.");
			return true;
		}
		if (TypeId == TEXT("bourdon"))
		{
			OutTitle = TEXT("Bourdon");
			OutSub = TEXT("Martelé, il sonne. Laisse-le se taire : ton coup d'après cogne plus fort.");
			return true;
		}
		if (TypeId == TEXT("glaneur"))
		{
			OutTitle = TEXT("Glaneur");
			OutSub = TEXT("Il ramasse les morts pour te les jeter. Frappe sa hotte, dans son dos.");
			return true;
		}
		return false;
	}
	/** Trace gardée dans le profil (guides_seen). */
	inline FString Flag(const FString& TypeId) { return FString(TEXT("ennemi.")) + TypeId; }
	/** Assez près pour le voir et lire, avant son premier coup (cm). */
	inline constexpr double MeetCm = 1700.0;
}
