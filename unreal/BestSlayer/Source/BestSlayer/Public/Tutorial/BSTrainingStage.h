#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tutorial/BSTrainingDraw.h"
#include "UI/BSHudModels.h"
#include "UI/Menus/BSMenuPage.h"
#include "BSTrainingStage.generated.h"

class ABSTrainingController;
class ACharacter;
class UBSMatchHeroRig;

/**
 * Base du décor du tutoriel et du terrain d'Entraînement : relève l'état du héros pour l'affichage, reçoit les touches et
 * les demandes des écrans, garde l'ultime rempli quand le mode le veut. Avance après la caméra : les noms posés dans le
 * monde suivent l'image en cours.
 */
UCLASS(Abstract, NotBlueprintable)
class BESTSLAYER_API ABSTrainingStage : public AActor
{
	GENERATED_BODY()

public:
	ABSTrainingStage();
	/** Branche le joueur, une fois son héros en place ; faux si un fichier manque. */
	virtual bool Begin(ABSTrainingController& InPlayer);

	virtual void OnInteract() {}
	/** F1, ou bouton Affichage de la manette. */
	virtual void OnPanelKey() {}
	/** Ctrl 1 à 4 (Index 0 à 3). */
	virtual void OnHotkey(int32 Index) {}
	virtual void OnScreenEvent(const FBSMenuEvent& Event) {}
	/** Ce que la pause montre du héros : cartes prises, bonus, temps. */
	virtual void FillPause(FBSMenuRun& Run) const {}
	/** Réglages du joueur relus (départ, retour des options) : teintes de danger à refaire. */
	virtual void OnSettings() {}
	/** Niveau affiché par la pause. */
	virtual int32 GetHeroLevel() const { return 1; }

protected:
	TWeakObjectPtr<ABSTrainingController> Player;
	ACharacter* Hero() const;
	UBSMatchHeroRig* HeroRig() const;
	/** Pieds du héros (cm). */
	FVector HeroFeet() const;
	/** Vie, recharges, viseur et réglages du joueur, vers l'affichage. */
	void ReadHero(IBSTrainingOverlay& View) const;
	/** Branche les sons écrits sur l'affichage, qui doit vivre autant que la scène. */
	void WriteSounds(IBSTrainingOverlay& View);
	/** La jauge d'ultime remonte seule en RefillS secondes : elle se voit, et le signal « prêt » tombe au bon moment. */
	void RefillUltimate(float Dt) const;
	/** Teinte de danger vue par ce joueur (ui.json > daltonisme). */
	FBSMenuColor Adapted(const FBSMenuColor& Color) const;
	void PlayCue(const TCHAR* CueName) const;
	/** Événement d'audio.json posé dans le monde. */
	void PlayAt(const TCHAR* EventId, const FVector& At) const;
	/** Repère d'audio_cues.json (« hero.hurt », « match.group_spawn ») posé dans le monde. */
	void PlayCueAt(const TCHAR* CueName, const FVector& At, const FString& Who = FString()) const;

private:
	/** hud.json > aim_cursor : tenue puis retour du viseur après un coup (s). */
	float SpreadHoldS = 0.08f;
	float SpreadBackS = 0.15f;
	FBSTrainingAim Aim;
	FBSDangerPalette Palette;
};
