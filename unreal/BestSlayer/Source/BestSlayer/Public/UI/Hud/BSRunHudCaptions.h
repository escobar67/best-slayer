#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Sons de danger écrits à l'écran, avec leur direction (option « Sous-titrer les sons »), SANS moteur. La liste et les mots
 * viennent de hud.json > sound_captions : seuls les sons qui préviennent d'un danger ou d'un changement s'écrivent.
 */
class BESTSLAYER_API FBSRunHudCaptions
{
public:
	struct FWord
	{
		FString Cue;
		FString Text;
		/** Plus haut passe devant. */
		int32 Rank = 1;
	};
	struct FOne
	{
		FString Text;
		int32 Rank = 0;
		FVector At = FVector::ZeroVector;
		/** Faux : le son vient de partout, aucune flèche. */
		bool bPlace = false;
		float Age = 0.f;
	};

	void Load(const FBSFlatJson& Hud);
	void Load(const TArray<FWord>& InWords) { Words = InWords; }
	/** Un déclencheur sonore vient de partir ; les sons sans sous-titre sont ignorés. */
	/** Who : qui sonne ; une ligne « son@qui » passe avant celle du son seul. */
	void Hear(const FString& Cue, const FVector& At, bool bPlace, const FString& Who = FString());
	void Update(float Dt);
	void Clear() { Lines.Reset(); }
	/** Au plus deux lignes, la plus importante en bas ; rien au-dessus de Ceiling. */
	void Paint(IBSMenuCanvas& C, float X, float Bottom, const FVector& Ear, float YawDeg, float Alpha, float Ceiling = 0.f) const;

	/** Au-dessus du bloc du héros (Over), à toute taille de HUD et de texte : la même place dans tous les modes. */
	void PaintOver(IBSMenuCanvas& C, const FBSMenuRect& Over, float Zoom, const FVector& Ear, float YawDeg, float Alpha) const;

	const TArray<FOne>& Shown() const { return Lines; }
	const TArray<FWord>& Book() const { return Words; }
	/** Direction du son dans le plan, 0 devant, positif à droite (degrés). */
	static float TurnTo(const FVector& At, const FVector& Ear, float YawDeg);
	/** « à gauche », « derrière »… ; vide devant. */
	static FString Side(float TurnDeg);

	float LifeS = 1.8f;
	/** Au-delà, le son se perd dans le combat (cm). */
	float FarCm = 4500.f;
	static constexpr int32 MaxLines = 2;

private:
	TArray<FWord> Words;
	TArray<FOne> Lines;
};
