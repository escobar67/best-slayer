#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * File d'annonces du haut de l'écran, SANS moteur : une seule à la fois, la plus importante d'abord. Vague, phase de boss,
 * événement et trouvaille passent tous par ici ; aucun texte ne se pose donc sur un autre.
 */

/** Du moins au plus important : gain, événement, vague, phase ou rage d'un boss, réplique (elle répond à ce que tu viens de faire). */
enum class EBSAnnounce : uint8 { Gain, Event, Wave, Phase, Line };

struct FBSRunHudNews
{
	EBSAnnounce Kind = EBSAnnounce::Event;
	FString Title;
	FString Sub;
	FBSMenuColor Color;
	float LifeS = 2.f;
};

/** Durées (hud.json > announce_queue), en secondes. */
struct FBSRunHudNewsTuning
{
	/** Une annonce coupée revient tant qu'elle n'a pas été vue ce temps-là, en plusieurs fois s'il le faut. */
	float ReadS = 1.1f;
	/** Attendre plus longtemps que ça la rend fausse : elle est oubliée. */
	float StaleS = 6.f;
	/** Quand une autre attend, celle à l'écran ne dépasse pas ce temps. */
	float BusyS = 1.6f;
	float InS = 0.16f;
	float OutS = 0.22f;
	/** Face à un boss, une annonce ordinaire attend ce calme : entre deux coups rapprochés, elle ne ferait que clignoter. */
	float RestS = 1.2f;
};

class BESTSLAYER_API FBSRunHudNewsQueue
{
public:
	FBSRunHudNewsTuning Tuning;

	void Say(const FBSRunHudNews& News);
	/**
	 * bHold : une carte-titre, un K.O. ou un écran a la parole ; l'annonce en cours se retire et la file attend. bAsleep : le
	 * joueur est à terre, rien ne vieillit. bGrave : un boss frappe ; seules sa phase, sa rage et ses répliques parlent. bBoss : un boss
	 * est debout ; le reste attend alors un vrai répit, sans vieillir.
	 */
	void Update(bool bHold, float Dt, bool bAsleep = false, bool bGrave = false, bool bBoss = false);
	void Clear();

	bool IsShowing() const { return bShowing; }
	const FBSRunHudNews& Current() const { return Now.News; }
	/** Opacité de l'annonce à l'écran ; In : part de son entrée (0 à 1). */
	float Alpha() const;
	float In() const { return FMath::Clamp(Age / FMath::Max(Tuning.InS, 0.01f), 0.f, 1.f); }
	/** Temps qui lui reste, de 1 à 0. */
	float Left() const { return bShowing ? FMath::Clamp(1.f - Now.SeenS / FMath::Max(Now.News.LifeS, 0.01f), 0.f, 1.f) : 0.f; }
	int32 Waiting() const { return Line.Num(); }

private:
	struct FOne
	{
		FBSRunHudNews News;
		float WaitedS = 0.f;
		/** Temps passé à l'écran, toutes apparitions réunies. */
		float SeenS = 0.f;
	};
	FOne Now;
	bool bShowing = false;
	float Age = 0.f;
	/** ≥ 0 : elle s'en va, depuis ce temps. */
	float Leaving = -1.f;
	/** Depuis le dernier coup de boss. */
	float RestedS = 1.0e6f;
	TArray<FOne> Line;
	void Next(bool bShut);
	/** Celle à l'écran s'efface ; elle reviendra si elle n'a pas eu le temps d'être lue. */
	void PutOff();
};

namespace BSRunHudAnnounce
{
	/**
	 * Top : sous la ligne de vague ou la barre du boss. bSlim : une ligne basse, pendant un combat ; sinon un titre et son
	 * sous-titre. Rend le bas du dessin ; OutRoom : la plaque, vide s'il n'y a rien.
	 */
	BESTSLAYER_API float Paint(IBSMenuCanvas& C, const FBSRunHudNewsQueue& Queue, float Top, bool bSlim, float Alpha, bool bReduceMotion, FBSMenuRect* OutRoom = nullptr);
}
