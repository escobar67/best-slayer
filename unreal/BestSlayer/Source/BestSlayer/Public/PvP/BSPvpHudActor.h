#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Items/BSTransformations.h"
#include "Match/BSMatchHud.h"
#include "PvP/BSPvpEnd.h"
#include "UI/Hud/BSRunHudStats.h"
#include "BSPvpHudActor.generated.h"

class ABSPvpDirector;
class ABSPvpEndStage;
class FBSPvpLobby;
class UBSMenuTextures;
class UBSPvpEndWidget;
class UBSPvpHudWidget;
class UBSPvpLobbyWidget;
struct FBSPvpScreenData;
struct FBSPvpBandOffer;

/**
 * Écrans du Débordement : salon, HUD de la partie avec sa bande de cartes, et bilan. Remplace le
 * HUD de la partie solo. ABSPvpGameMode ouvre le salon ou la partie et lit la réponse du bilan.
 */
UCLASS()
class BESTSLAYER_API ABSPvpHud : public ABSMatchHud
{
	GENERATED_BODY()

public:
	/** Salon sur les choix donnés (vide : LocalHero et trois bots tirés au sort). */
	void OpenLobby(const FString& LocalHero, int64 Seed, const TArray<FString>& Choices);
	/** Ferme le salon et rend la souris et le clavier au héros. */
	void CloseLobby();
	void OpenMatch(ABSPvpDirector& InDirector);

	/** nullptr hors du salon. */
	const FBSPvpLobby* GetLobby() const;
	EBSPvpEndAnswer GetEndAnswer() const;
	bool IsEndOpen() const { return EndPage != nullptr; }
	/** Caméras de cinéma permises par les options du joueur. */
	bool AllowsMotion();
	/** Touche pendant la partie, avant le héros ; vrai si un menu du PvP la prend. */
	bool TakeKey(const FKey& Key, bool bRepeat);
	void ReleaseKey(const FKey& Key);
	/** Souris pendant la question d'abandon ; vrai si elle est prise. */
	bool TakeMouse(const FVector2D& ScreenAt, bool bClick);

	virtual void SetCombatHudVisible(bool bShow) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	TSharedRef<FBSPvpScreenData> EnsureData();
	void LoadCardTexts();
	/** Offre du joueur prête pour la bande de cartes. */
	bool ReadOffer(int32 OfferId, FBSPvpBandOffer& Out);
	void OpenEnd();
	/** Souris et clavier à l'écran donné. */
	void GiveInputTo(class UUserWidget& Page);

	UPROPERTY(Transient) TObjectPtr<UBSPvpHudWidget> Vitals;
	UPROPERTY(Transient) TObjectPtr<UBSPvpLobbyWidget> LobbyPage;
	UPROPERTY(Transient) TObjectPtr<UBSPvpEndWidget> EndPage;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Images;
	UPROPERTY(Transient) TObjectPtr<ABSPvpEndStage> EndStage;

	TSharedPtr<FBSPvpScreenData> Data;
	TWeakObjectPtr<ABSPvpDirector> Director;
	FBSFlatJson CardArt;
	FBSTransformations Forms;
	/** Fiche du héros, relue s'il change. */
	FBSRunHudStatBook Book;
	TArray<FBSFlatJson> HeroSheets;
	/** Heure réelle de la fin de partie ; négatif : elle court. */
	double EndedAt = -1.0;
};
