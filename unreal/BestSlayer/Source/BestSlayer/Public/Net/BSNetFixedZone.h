#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * Zone fixe annoncée au sol qui frappe maintenant (disque, couloir, quartier). À poser autour de la boucle qui blesse : chez
 * l'hôte, le coup d'un invité attend le temps du trajet, puis ne se joue que si son héros est encore dans la zone. Il l'a vue
 * exploser plus tard que l'hôte : en être sorti à temps sur son écran suffit. Sans effet en solo ni sur les corps à corps, les
 * ondes, les charges et les tirs, qui n'ouvrent pas de zone.
 */
class BESTSLAYER_API FBSNetFixedZone
{
public:
	/**
	 * Rayon qui dure : temps (s) pendant lequel son allumage n'est peut-être pas encore à l'écran d'un invité. Au moins la plus
	 * longue attente d'un coup (vérifié par BestSlayer.Net.LeavingABlastInTimeCostsNothing).
	 */
	static constexpr float LightingS = 0.36f;

	/** Vrai si ce héros est dans la zone. Lue après coup : tout capturer par valeur, jamais l'ennemi lui-même. */
	using FInside = TFunction<bool(const AActor&)>;

	explicit FBSNetFixedZone(const FInside& Inside);
	/** Disque au sol (cm), élargi du rayon du héros. */
	FBSNetFixedZone(const FVector& Center, float RadiusCm);
	~FBSNetFixedZone();
	FBSNetFixedZone(const FBSNetFixedZone&) = delete;
	FBSNetFixedZone& operator=(const FBSNetFixedZone&) = delete;

	/** Zone en train de frapper ; vide sinon. */
	static const FInside& Current();

private:
	FInside Before;
};
