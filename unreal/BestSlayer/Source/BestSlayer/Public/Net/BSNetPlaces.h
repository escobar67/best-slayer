#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetEvents.h"

/** Lieu à rejoindre, montré par une flèche, son nom, sa distance et son temps restant (autel, marchand, Faille). */
struct BESTSLAYER_API FBSNetPlace
{
	/** Faux : un événement en cours sans endroit précis, seulement sa ligne sous la vague. */
	bool bSpot = true;
	FString Title;
	/** Mètres, repère du protocole : la hauteur que vise la flèche. */
	FVector At = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	/** Secondes restantes ; −1 : aucune limite. */
	float Seconds = -1.f;
};

/** Les lieux d'une partie sur le réseau (EBSNetEvent::Places) : la liste entière à chaque changement. */
namespace BSNetPlaces
{
	/** Écart (s) entre le décompte de l'invité et celui de l'hôte à partir duquel la liste repart. */
	constexpr float DriftS = 0.4f;

	BESTSLAYER_API FBSNetEvent ToEvent(const TArray<FBSNetPlace>& Places);
	BESTSLAYER_API bool FromEvent(const FBSNetEvent& Event, TArray<FBSNetPlace>& Out);
	/** Mêmes lieux, décompte mis à part ? Une flèche ne bouge pas pour moins d'un demi-mètre. */
	BESTSLAYER_API bool SamePlaces(const TArray<FBSNetPlace>& A, const TArray<FBSNetPlace>& B);
	/** Fait couler les décomptes chez l'invité, jamais sous zéro. */
	BESTSLAYER_API void Elapse(TArray<FBSNetPlace>& Places, float Seconds);
}

/** Côté hôte : dit quand la liste doit repartir. L'invité décompte seul entre deux envois. */
class BESTSLAYER_API FBSNetPlaceFeed
{
public:
	/** Vrai si la liste présente doit partir (un lieu change, ou son décompte s'est écarté : pause, prolongation). */
	bool Due(const TArray<FBSNetPlace>& Now, int64 Tick);

private:
	TArray<FBSNetPlace> Sent;
	int64 SentTick = 0;
	bool bAny = false;
};
