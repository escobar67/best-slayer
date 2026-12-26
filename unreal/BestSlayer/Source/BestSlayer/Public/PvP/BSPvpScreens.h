#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Input/Events.h"
#include "PvP/BSPvpDesk.h"
#include "PvP/BSPvpEnd.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpJsonNumbers.h"
#include "PvP/BSPvpLobby.h"
#include "PvP/BSPvpForgeBand.h"
#include "PvP/BSPvpOfferBand.h"
#include "PvP/BSPvpStick.h"
#include "PvP/BSPvpVitals.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuOptions.h"
#include "UI/Menus/BSMenuWidget.h"
#include "BSPvpScreens.generated.h"

class ABSBossBase;
class ABSMatchPlayerController;
class ABSPvpDirector;
class ABSPvpEndStage;
class APlayerCameraManager;
class UBSMatchHeroRig;
struct FBSPvpFighter;

/** Données communes aux écrans du PvP, lues une fois par ABSPvpHud et partagées : les écrans gardent des pointeurs dedans. */
struct FBSPvpScreenData
{
	FBSMenuCatalog Catalog;
	FBSHudTuning Tuning;
	FBSMenuSettings Options;
	FBSPvpHudConfig Hud;
	FBSPvpVitalsConfig Vitals;
	FBSPvpLobbyConfig Lobby;
	FBSPvpEndConfig End;
	FBSPvpBandConfig Band;
	/** Icônes des capacités par héros (dash, compétence, ultime), dans l'ordre de BSMenuCatalog::HeroIds. */
	TArray<FString> Icons;
	/** « id d'affixe → nom affiché » (enemies.json > elite.affixes). */
	TArray<FBSPvpArg> Affixes;
	FBSMenuColor Ally = FBSMenuColor::Hex(0xBCD0E6);
	FBSMenuColor Enemy = FBSMenuColor::Hex(0xE8A25A);

	/** Lit hud.json, pvp.json, fr.po, les héros et les options du joueur ; les manques vont au journal. */
	static TSharedRef<FBSPvpScreenData> Read();
	FString HeroName(const FString& HeroId) const;
};

/** HUD de la partie : bandeau des Fanaux, envois, vie, capacités, boss, viseur. Lit le directeur, ne décide de rien. */
UCLASS()
class BESTSLAYER_API UBSPvpHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(const TSharedRef<FBSPvpScreenData>& InData, UBSMenuTextures* InTextures, ABSPvpDirector* InDirector);
	/** Touche du menu des envois, des cartes ou de l'abandon ; vrai si elle est prise (le héros ne la reçoit pas). */
	bool TakeKey(const FKey& Key, bool bRepeat);
	/** Touche relâchée : fin du maintien de la relance. */
	void ReleaseKey(const FKey& Key);
	/** Souris pendant la question d'abandon ; vrai si elle est prise. ScreenAt : position absolue du curseur. */
	bool TakeMouse(const FVector2D& ScreenAt, bool bClick);
	/** Cartes d'une offre de la réserve, prêtes à montrer (ABSPvpHud) ; faux si elle n'existe plus. */
	TFunction<bool(int32 OfferId, FBSPvpBandOffer& Out)> ReadOffer;
	/** Relit les options du joueur : regard, mouvements réduits, plans, aide à la visée. */
	void ApplyOptions();
	/** Efface ou rend le HUD, en fondu. */
	void SetShown(bool bShow) { bShown = bShow; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	/** Point du monde vers la base 1080p ; faux derrière la caméra. OutFarM : distance à l'objectif. */
	bool Project(const FVector& World, FBSMenuPoint& Out, float& OutFarM) const;
	bool IsClearTo(const FVector& World, const AActor* Skip) const;
	bool IsFoeAimed(const UBSMatchHeroRig& Rig) const;
	bool ArePadKeys() const;
	/** Ouvre la forge, ou dit pourquoi elle reste fermée. */
	void OpenForge();
	void CloseForge();
	/** Touche de la forge ouverte ; faux : elle va au héros. */
	bool TakeForgeKey(const FKey& Key, bool bRepeat);
	void TickForge(float Dt);
	/** Raison d'un refus, même si une autre est encore affichée. */
	void SayRefusal(const FString& Key);
	/** Bande de cartes ouverte : le stick droit choisit au lieu de regarder. */
	void HoldStick(bool bHeld);
	/** Première offre de la réserve dans la bande ; vide : la bande se ferme. */
	void OpenBand(bool bContinuing);
	void CloseBand();
	/** Touche de la bande ouverte ; faux : elle va au héros. */
	bool TakeBandKey(const FKey& Key, bool bRepeat);
	void TickBand(const FBSPvpFighter& Me, float Dt);
	/** Suite d'une carte prise ou d'une relance, tout de suite ou quand l'hôte a répondu. */
	void SettleOffer(EBSPvpAnswer Answer);
	/** Question d'abandon : curseur montré, souris retirée au héros. */
	void AskQuit(bool bAsk);
	void Leave();
	void ReadVitals(const FBSPvpFighter& Me, FBSPvpVitalsFrame& Out);
	void ReadMonsters(FBSPvpVitalsFrame& Out, float Dt);
	/** Flèches de danger : boss commun, monstres de la moitié où se tient le héros, tirs qui viennent vers lui. */
	void ReadThreats(const FBSPvpFighter& Me, FBSPvpVitalsFrame& Out) const;
	void ReadPlayers(FBSPvpHudFrame& Out, float Dt);
	void WatchBoss();
	void WatchRig(UBSMatchHeroRig* Rig);
	void HandleHurt(const FVector& From);
	void PlaySounds();
	void KeepGuides();
	UFUNCTION() void HandleStagger(float Value, float Maximum);
	UFUNCTION() void HandleStaggered();

	TSharedPtr<FBSPvpScreenData> Data;
	TUniquePtr<FBSPvpHud> Hud;
	TUniquePtr<FBSPvpVitals> Vitals;
	TUniquePtr<FBSPvpOfferBand> Band;
	TUniquePtr<FBSPvpForgeBand> Smithy;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
	TWeakObjectPtr<ABSPvpDirector> Director;
	TWeakObjectPtr<ABSBossBase> SeenBoss;
	TWeakObjectPtr<UBSMatchHeroRig> HurtRig;
	/** Étiquettes des autres joueurs : relevées toutes les 0,1 s pour le décor, chaque image pour la place. */
	TArray<int32> HiddenSlots;
	float LookWait = 0.f;
	/** Vies de monstres cachées par le décor, relevées au même rythme. */
	TArray<int32> HiddenBars;
	float BarWait = 0.f;
	FVector HurtFrom = FVector::ZeroVector;
	float HurtAge = 100.f;
	float BaseWidth = 1920.f;
	float ShownK = 0.f;
	/** Message de fin : il reste quand le HUD s'efface, jusqu'au bilan. */
	float VerdictK = 0.f;
	bool bShown = true;
	bool bOptionsDue = true;
	/** Clic de stick tenu pour ouvrir les envois (s) ; négatif : relâché, ou déjà servi. */
	float SendsHeldS = -1.f;
	/** Temps à terre ; la réserve s'ouvre une fois par chute. */
	float DownFor = 0.f;
	/** Ce que la forge montrait (FBSPvpForge::StampOf) ; −1 : à refaire. */
	int32 ForgeStamp = -1;
	/** Dernier relevé des images à lire d'avance. */
	int32 ArtStamp = -1;
	float ArtIn = 0.f;
	/** Bande ou forge fermée à l'instant : Échap ne pose pas la question d'abandon en plein combat. */
	float EscapeIn = 0.f;
	/** Un achat était à portée à l'image d'avant ; temps avant que le son puisse le redire. */
	bool bWasWorth = false;
	float ChimeIn = 0.f;
	bool bDownOpened = false;
	/** Offre dont le choix ou la relance attend l'hôte ; 0 : aucune. La bande n'accepte rien d'autre d'ici là. */
	int32 AskedOffer = 0;
	bool bAskedReroll = false;
	/** Un achat attend l'hôte. */
	bool bBuyWaits = false;
	bool bQuitAsk = false;
	bool bQuitYes = false;
};

/** Écran plein du PvP (salon, fin) : traduit clavier, manette et souris, dessine avec IBSPvpCanvas. */
UCLASS(Abstract)
class BESTSLAYER_API UBSPvpPageWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	enum class EMove : uint8 { Up, Down, Left, Right };

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	/** Fenêtre quittée ou souris reprise : un maintien ne reste pas enfoncé. */
	virtual void NativeOnFocusLost(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

	virtual bool HasPage() const { return false; }
	virtual void PageTick(float Dt) {}
	virtual void PageDraw(IBSPvpCanvas& C) const {}
	/** bRepeat : la direction était déjà tenue. */
	virtual void PageMove(EMove Way, bool bRepeat) {}
	/** Entrée / A / Start, enfoncé ou relâché. */
	virtual void PageAccept(bool bPressed, bool bStart) {}
	virtual void PageCancel() {}
	virtual void PagePad(bool bPad) {}
	virtual void PageHover(const IBSPvpCanvas& C, const FBSMenuPoint& P) {}
	virtual void PageClick(const IBSPvpCanvas& C, const FBSMenuPoint& P, bool bPressed) {}

	void PlaySound(const FString& EventId) const;

	TSharedPtr<FBSPvpScreenData> Data;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;

private:
	/** Le voile d'un changement de carte cache l'écran : il ne répond pas à l'aveugle. */
	bool IsVeiled() const;
	FBSMenuPoint ToBase(const FGeometry& Geo, const FPointerEvent& Event) const;
	void TickStick(float Dt);
	FBSPvpStick Stick;
};

/** Salon : choix des quatre héros et mèche à maintenir. Le décor derrière est ABSPvpLobbyStage. */
UCLASS()
class BESTSLAYER_API UBSPvpLobbyWidget : public UBSPvpPageWidget
{
	GENERATED_BODY()

public:
	void Setup(const TSharedRef<FBSPvpScreenData>& InData, UBSMenuTextures* InTextures, const FString& LocalHero, int64 InSeed, const TArray<FString>& Choices);
	const FBSPvpLobby* GetLobby() const { return Lobby.Get(); }

protected:
	virtual bool HasPage() const override { return Lobby.IsValid(); }
	virtual void PageTick(float Dt) override;
	virtual void PageDraw(IBSPvpCanvas& C) const override;
	virtual void PageMove(EMove Way, bool bRepeat) override;
	virtual void PageAccept(bool bPressed, bool bStart) override;
	virtual void PageCancel() override;
	virtual void PagePad(bool bPad) override;
	virtual void PageHover(const IBSPvpCanvas& C, const FBSMenuPoint& P) override;
	virtual void PageClick(const IBSPvpCanvas& C, const FBSMenuPoint& P, bool bPressed) override;

private:
	TUniquePtr<FBSPvpLobby> Lobby;
};

/** Bilan de la partie : résultat, deux équipes, Rejouer, Salon, Accueil. */
UCLASS()
class BESTSLAYER_API UBSPvpEndWidget : public UBSPvpPageWidget
{
	GENERATED_BODY()

public:
	void Setup(const TSharedRef<FBSPvpScreenData>& InData, UBSMenuTextures* InTextures, const ABSPvpDirector& Director, ABSPvpEndStage* InStage);
	EBSPvpEndAnswer GetAnswer() const { return Screen.IsValid() ? Screen->GetAnswer() : EBSPvpEndAnswer::None; }

protected:
	virtual bool HasPage() const override { return Screen.IsValid(); }
	virtual void PageTick(float Dt) override;
	virtual void PageDraw(IBSPvpCanvas& C) const override;
	virtual void PageMove(EMove Way, bool bRepeat) override;
	virtual void PageAccept(bool bPressed, bool bStart) override;
	virtual void PageCancel() override;
	virtual void PagePad(bool bPad) override;
	virtual void PageHover(const IBSPvpCanvas& C, const FBSMenuPoint& P) override;
	virtual void PageClick(const IBSPvpCanvas& C, const FBSMenuPoint& P, bool bPressed) override;

private:
	TUniquePtr<FBSPvpEndScreen> Screen;
	/** Scène derrière l'écran ; nul : le voile. */
	TWeakObjectPtr<ABSPvpEndStage> Stage;
};
