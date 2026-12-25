#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/BSFoeBars.h"

class AActor;
class ABSEnemyBase;
class ACharacter;
class APlayerController;

/** Ennemis et héros vus par la caméra d'un joueur, pour les barres de vie : la même lecture en solo, chez l'invité et en PvP. */
struct BESTSLAYER_API FBSFoeBarsSight
{
	/** Width : largeur de l'écran en base 1080. */
	FBSFoeBarsSight(const APlayerController* Player, float Width);
	bool IsValid() const { return bValid; }
	/** Barre de cet ennemi ; faux : derrière la caméra, hors de l'image, trop loin ou intouchable. bElite élargit la portée. */
	bool Read(const ABSEnemyBase& Foe, bool bElite, FBSRunHudFoe& Out) const;
	/** Même chose en solo et en coop : l'Élite et ses affixes se lisent sur l'ennemi, dont l'étiquette du décor se tait. */
	bool Read(ABSEnemyBase& Foe, FBSRunHudFoe& Out) const;
	/** Des pieds à la tête, à la profondeur du héros. */
	FBSMenuRect Hero(const ACharacter& Me, float TallM, float WideM) const;
	/** Viseur, descente devant un boss comprise. */
	FBSMenuPoint Reticle() const;
	/** Point de la tête, au-dessus du corps. */
	static FVector Above(const ABSEnemyBase& Foe);

private:
	const APlayerController* Eye = nullptr;
	const AActor* Locked = nullptr;
	FVector From = FVector::ZeroVector;
	FRotator Look = FRotator::ZeroRotator;
	float TanHalf = 1.f;
	float W = 1920.f;
	bool bValid = false;
};
