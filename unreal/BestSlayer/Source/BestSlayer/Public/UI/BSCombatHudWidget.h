#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Combat/BSHeroCombatComponent.h"
#include "UI/BSHudModels.h"
#include "BSCombatHudWidget.generated.h"

class ABSBossBase;
class ABSWaveDirector;
class UBSOfferScreenWidget;
class UTexture2D;

/**
 * HUD de combat de la partie courte (HUD v3 sobre, `hud.json > forged_hud`) :
 * - vie du héros en bas à gauche (chiffres, traînée de vie perdue, bande de couleur, éclats de coup et de soin) ;
 * - coup reçu : voile rouge bref aux bords et arc qui montre d'où vient le coup (hors du champ compris) ;
 * - vie basse : bords rouges pulsés, discrets (le centre et les bords restent lisibles) ;
 * - compteur de vague en haut au centre, remplacé en phase de boss par le nom et la barre de vie du boss
 *   (`hud_boss_bar.gd` : remplissage d'entrée, traînée, marques de phase qui éclatent, PHASE II, pourcentage) ;
 * - bannière « VAGUE 2 », nom et épithète du boss, VICTOIRE / DÉFAITE ;
 * - dash en bas à droite (icône du jeu, recharge, éclat quand il revient).
 * Tout est dessiné en C++ (NativePaint) : aucun .uasset. Logique pure dans BSHudModels (testée dans le cloud).
 * Le widget lit le héros possédé, la boucle de vagues et le boss ; il ne modifie jamais l'état du jeu.
 */
UCLASS()
class BESTSLAYER_API UBSCombatHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Réglages lus dans hud.json / progression.json (fait par ABSCombatHud à la création). */
	void SetTuning(const FBSHudTuning& InTuning);
	/** Palette daltonienne (feedback.json > colorblind). */
	void SetDangerPalette(const FBSDangerPalette& InPalette) { Palette = InPalette; }
	/** Dossier des images du HUD du jeu (assets/ui/v3), pour l'icône du dash. */
	void SetIconDirectory(const FString& Dir);
	/** Écran des cartes à suivre : le HUD s'efface dessous (hud.json > offer_screen). */
	void SetOfferScreen(UBSOfferScreenWidget* InOffer);

	/** Taille du HUD choisie par le joueur (bornée par hud_scale_min / max). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|HUD") void SetHudScale(float InScale);
	/** Opacité du HUD choisie par le joueur (bornée par hud_opacity_min / max). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|HUD") void SetHudOpacity(float InOpacity);
	/** Mode daltonien (0 aucun, 1 protanopie, 2 deutéranopie, 3 tritanopie), comme Settings.gameplay > colorblind_mode. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|HUD") void SetColorblindMode(int32 Mode);
	/** Réduire les mouvements : plus de secousse ni de pulsation, éclats gardés. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|HUD") void SetReduceMotion(bool bReduce);

	/** Polices (celles du jeu par défaut : Cormorant demi-gras pour les titres, Source Sans 3 pour le reste). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FSlateFontInfo TitleFont;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FSlateFontInfo BodyFont;
	/** Chiffres (Source Sans 3 gras, comme `ui_fonts.gd > number`). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FSlateFontInfo NumberFont;
	/** Touche du dash affichée sous son emplacement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FText DashKeyLabel;
	/** Libellé du dash à la manette (dernière entrée venue d'une manette). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FText DashPadLabel;

protected:
	/** Sons et effets (banque de sons, Niagara) : branchés dans un Blueprint dérivé. */
	/** Coup net reçu (PV perdus ; brûlures et tics additionnés jusqu'à 2 % du maximum). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnHeroHit(float Amount);
	/** Entrée (vrai) ou sortie (faux) de la vie basse : battement de cœur, filtre du mixage. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnLowHealthChanged(bool bLow);
	/** Bannière affichée : 1 vague, 2 dernière vague, 3 boss, 4 victoire, 5 défaite. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnBanner(int32 Kind, int32 WaveIndex);
	/** Marque de phase du boss franchie (Phase = nouvelle phase). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnBossPhaseMarker(int32 Phase);
	/** Le dash est de nouveau prêt. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnDashReady();

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FBSHudTuning Tuning;
	FBSDangerPalette Palette;
	EBSColorblindMode ColorMode = EBSColorblindMode::None;
	bool bReduceMotion = false;
	FBSHealthBarModel Health;
	FBSWaveHudModel Wave;
	FBSBossBarModel BossBar;
	FBSHudFadeModel Fade;
	float HudScale = 1.f;
	float HudOpacity = 1.f;
	float Clock = 0.f;
	bool bHasHero = false;
	bool bHasDirector = false;
	bool bWasLow = false;
	int32 SeenHits = 0;
	int32 SeenBossPhase = 1;
	EBSBannerKind SeenBanner = EBSBannerKind::None;
	/** Dernière phase donnée au modèle de vague : le boss n'est annoncé qu'une fois trouvé (nom connu). */
	EBSHudPhase FedPhase = EBSHudPhase::Prep;
	/** Coup reçu : voile des bords (s depuis le coup) et direction à l'écran (rad, 0 = devant, sens horaire). */
	float SinceHurt = 1.0e9f;
	float HurtAngle = 0.f;
	bool bHurtHasDirection = false;
	/** Dash : recharge restante (0..1) et éclat du retour. */
	float DashCooldown = 0.f;
	float SinceDashReady = 1.0e9f;
	/** Marges de sécurité de l'écran (téléviseurs, consoles), en pixels locaux : gauche, haut, droite, bas. */
	FVector4f SafePad = FVector4f(0.f, 0.f, 0.f, 0.f);
	float SafeRefresh = 0.f;
	/** Nom et épithète du boss (bosses.json), lus quand il apparaît. */
	FText BossName;
	int32 BossLangue = -1; // langue dans laquelle ces deux noms sont écrits
	FText BossEpithet;

	TWeakObjectPtr<ABSWaveDirector> Director;
	TWeakObjectPtr<ABSBossBase> Boss;
	TWeakObjectPtr<UBSHeroCombatComponent> BoundCombat;
	TWeakObjectPtr<UBSOfferScreenWidget> Offer;
	/** Images du HUD du jeu lues en textures (FImageUtils) : gardées par le ramasse-miettes, pinceaux Slate dessus. */
	UPROPERTY(Transient) TObjectPtr<UTexture2D> DashIconTex;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> SlotBackTex;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> BezelTex;
	TSharedPtr<FSlateBrush> DashIcon;
	/** Fond de case (slot.png, opaque) et biseau de fer par-dessus (bezel.png, centre transparent). */
	TSharedPtr<FSlateBrush> SlotBack;
	TSharedPtr<FSlateBrush> Bezel;
	/** Secondes de recharge du dash (affichées au-dessus de AbilitySecondsMin). */
	float DashSecondsLeft = 0.f;
	float DashCdStartRatio = 0.f;
	float DashCdElapsed = 0.f;
	/** Dernière entrée venue d'une manette (libellé du dash). */
	bool bGamepadLast = false;

	ABSWaveDirector* FindDirector();
	ABSBossBase* FindBoss();
	void BindHero(UBSHeroCombatComponent* Combat);
	void RefreshSafeZone(const FGeometry& Geo, float Dt);
	UFUNCTION() void HandleHeroHurt(const FBSHeroHurtInfo& Hurt);
	UFUNCTION() void HandleBossStagger(float Value, float Maximum);
	UFUNCTION() void HandleBossStaggered();
	void BindBoss(ABSBossBase* NewBoss);
	TWeakObjectPtr<ABSBossBase> BoundBoss;
	FLinearColor Danger(const FLinearColor& C) const;

	int32 PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const;
	int32 PaintDash(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const;
	/** Touche du dash choisie par le joueur, sinon DashKeyLabel ou DashPadLabel. */
	FText DashLabel() const;
	int32 PaintWaveLine(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const;
	int32 PaintBossBar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const;
	int32 PaintStagger(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A, float Top) const;
	int32 PaintBanner(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const;
	int32 PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
	int32 PaintHurtDirection(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
};
