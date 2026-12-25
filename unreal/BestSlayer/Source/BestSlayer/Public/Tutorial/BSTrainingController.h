#pragma once

#include "CoreMinimal.h"
#include "Match/BSMatchPlayerController.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuOptions.h"
#include "UI/Menus/BSMenuPage.h"
#include "BSTrainingController.generated.h"

class ABSTrainingStage;
class IBSTrainingOverlay;
class UBSMenuTextures;
class UBSMenuWidget;
class UBSTrainingWidget;

/** Ce que le jeu devient sous un écran ouvert. */
enum class EBSTrainingHold : uint8
{
	/** Le monde vit, le héros attend (panneaux du tutoriel et de l'Entraînement). */
	Hero,
	/** Tout est figé (pause). */
	World
};

/**
 * Commandes du tutoriel et de l'Entraînement : celles d'une partie (ABSMatchPlayerController), plus l'interaction avec les
 * stations (F, X à la manette), le panneau (F1, bouton Affichage), les raccourcis Ctrl 1 à 4 et leur propre pause. Porte
 * l'affichage et l'écran ouvert ; le décor (ABSTrainingStage) décide de ce qu'ils montrent.
 */
UCLASS()
class BESTSLAYER_API ABSTrainingController : public ABSMatchPlayerController
{
	GENERATED_BODY()

public:
	ABSTrainingController();
	virtual void PlayerTick(float DeltaTime) override;

	/** Branche le décor ; faux si les textes ou les héros du menu manquent (erreurs au journal). */
	bool Attach(ABSTrainingStage* InStage);
	const FBSMenuCatalog& GetCatalog() const { return Catalog; }
	const FBSMenuSettings& GetSettings() const { return Settings; }
	void SetOverlay(const TSharedPtr<IBSTrainingOverlay>& InOverlay);

	/** Ouvre un écran ; Hold : ce qui s'arrête dessous. Un écran déjà ouvert est remplacé. */
	void ShowScreen(const TSharedPtr<FBSMenuScreen>& InScreen, EBSTrainingHold InHold);
	void CloseScreen();
	bool IsScreenOpen() const { return Screen.IsValid(); }
	/** Le héros n'est pas aux commandes : écran, pause, cartes de niveau ou options. */
	bool IsBusy() const;
	/** Pause que le joueur n'a pas demandée (fenêtre quittée, manette coupée) ; un panneau ouvert reste en place. */
	void PauseAway(const FString& Why) { if (!Screen.IsValid()) { OpenPause(Why); } }
	/** Quitte le mode vers l'accueil. */
	void GoHome();
	/** Son d'interface (audio_cues.json). */
	void PlaySound(EBSMenuSound Sound) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Avant les écrans : ils gardent une référence vers lui. */
	FBSMenuCatalog Catalog;
	/** Langue des noms du catalogue (BSLangue::Revision). */
	int32 CatalogLangue = 0;
	/** Lit textes et héros ; de nouveau quand la langue change dans les options. */
	bool ReadCatalog();
	FBSMenuSettings Settings;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
	UPROPERTY(Transient) TObjectPtr<UBSTrainingWidget> ViewWidget;
	UPROPERTY(Transient) TObjectPtr<UBSMenuWidget> ScreenWidget;
	TWeakObjectPtr<ABSTrainingStage> Stage;
	TSharedPtr<FBSMenuScreen> Screen;
	EBSTrainingHold Hold = EBSTrainingHold::Hero;
	/** L'écran ouvert est la pause de ce contrôleur. */
	bool bPauseScreen = false;
	/** Les options du jeu sont ouvertes par-dessus la pause. */
	bool bOptions = false;
	/** Un panneau s'est effacé devant les cartes de niveau : souris et clavier à rendre au jeu ensuite. */
	bool bYielded = false;
	/** La dernière touche d'ouverture venait de la manette. */
	bool bOpenedByPad = false;
	/** Périphérique pour lequel l'écran est construit. */
	bool bScreenPad = false;

	/** Les cartes de niveau s'ouvrent sous un panneau : il se retire sans leur reprendre la souris. */
	void WatchOffers();
	void OpenPause(const FString& Away = FString());
	void OnPauseEvent(const FString& Id);
	/** Donne la souris et le clavier à l'écran ouvert. */
	void FocusScreen();
	void WatchOptions();
	void Dispatch();
	void ReadKeys();
	void ApplySettings();
	void LockHero(bool bLocked) const;
};
