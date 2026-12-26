#pragma once

#include "CoreMinimal.h"
#include "UI/BSHudModels.h"

/**
 * Phrases du HUD de partie, SANS moteur : les mêmes chez l'hôte (BSMatchHud), chez l'invité (BSNetGuestHud) et à
 * l'Entraînement (BSPracticeStage). Réunies ici pour être mesurées dans les deux langues avec les vraies polices
 * (Private/Tests/BSHudWordsTest.cpp).
 */
namespace BSHudWords
{
	/** Ligne de vague ; vide : rien à dire. bBoss : la pause mène à un boss. */
	BESTSLAYER_API FString Wave(const FBSWaveLine& Line, bool bBoss, const FString& Special);
	/** Sous la ligne de vague : « 12 ennemis  ·  reste 0:42 » ; Remain vide : les ennemis seuls. */
	BESTSLAYER_API FString Foes(int32 Alive, const FString& Remain);
	/** Convoi suivi (Percent de 0 à 100), ou arrêté faute de héros auprès de lui. */
	BESTSLAYER_API FString Escort(bool bNear, int32 Percent);

	/** Case d'un article de l'étal (px à 1080p) : haut de l'effet, haut de la malédiction, et lignes d'effet permises. */
	constexpr float StallTextTop = 64.f;
	constexpr float StallCurseTop = 134.f;
	constexpr int32 StallLines(bool bCursed) { return bCursed ? 3 : 4; }

	/** Boniment du marchand ; vide : il n'a plus rien. */
	BESTSLAYER_API FString Patter(const FString& Pitch);
	BESTSLAYER_API FString Curse(const FString& Words);
	/** Prix d'un article ; Short au-dessus de 0 : l'or qui manque. */
	BESTSLAYER_API FString Price(bool bSold, int32 Gold, int32 Short);

	/** Refus de l'hôte dit à un invité ; vide : rien à dire. */
	BESTSLAYER_API FString GuestRefusal(const FString& Code);
	/** Nom d'un allié ; à terre, ce qu'il attend et à quelle distance (m). */
	BESTSLAYER_API FString Plate(const FString& Name, bool bDown, int32 FarM);

	/** Où en est l'écran de choix d'une partie sans menus. */
	enum class EChoice : uint8 { Start, Pause, Over, ConfirmQuit, ConfirmNew };
	/** Ce que fait chaque touche ; bLeave : la touche qui quitte, bNew : celle qui relance, sinon celle qui avance. */
	struct FKeySaid
	{
		FString Words;
		bool bLeave = false;
		bool bNew = false;
	};
	BESTSLAYER_API TArray<FKeySaid> Choice(EChoice At);

	/** Bandeau de l'Entraînement : boss vaincu, phase atteinte, terrain plein. */
	BESTSLAYER_API FString Beaten(const FString& Boss);
	BESTSLAYER_API FString Phase(const FString& Boss, int32 Number);
	BESTSLAYER_API FString FieldFull(int32 Max);
}
