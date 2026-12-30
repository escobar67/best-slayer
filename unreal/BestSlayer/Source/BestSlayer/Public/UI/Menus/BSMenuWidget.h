#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "UI/Menus/BSMenuPage.h"
#include "BSMenuWidget.generated.h"

class FBSMenuHubOverlay;
class UTexture2D;
struct FImage;

/** Images d'assets/ui lues une fois sur le disque et gardées tant que le monde vit. */
UCLASS()
class BESTSLAYER_API UBSMenuTextures : public UObject
{
	GENERATED_BODY()

public:
	/** Pinceau d'une image (chemin relatif à assets/ui) ; nullptr si elle manque (signalé une fois au journal). */
	const FSlateBrush* Find(const FString& Path);
	/** Lit et décode l'image hors du fil de jeu, pour un écran qui va s'ouvrir. Sans effet si elle est connue ou en route. */
	void LoadAhead(const FString& Path);
	void LoadAhead(const TArray<FString>& Paths);
	/** Images encore attendues par LoadAhead. */
	int32 AheadLeft() const { return OnTheWay.Num() + Ahead.Num(); }
	/** Même image réduite à SmallPx : un emblème de 384 px dessiné à 44 px grésillerait, faute de mipmaps. Une carte peut avoir sa petite image peinte à part. */
	const FSlateBrush* FindSmall(const FString& Path);
	/** L'image à dessiner sur OnScreen pixels : l'entière ou la petite. nullptr aussi tant que LoadAhead la lit : elle n'est jamais décodée deux fois. */
	const FSlateBrush* Drawn(const FString& Path, float OnScreen);
	static constexpr int32 SmallPx = 112;
	/** Images lues à la fois hors du fil de jeu : une liste entière n'arrive pas en une seule image d'écran. */
	static constexpr int32 AheadAtOnce = 3;

private:
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UTexture2D>> Loaded;
	TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
	TArray<FString> OnTheWay;
	/** Demandées, pas encore commencées. */
	TArray<FString> Ahead;
	void PumpAhead();
	/** Attendue par LoadAhead ; celle qu'on demande passe devant les autres. */
	bool IsComing(const FString& Path);
	const FSlateBrush* Keep(const FString& Name, UTexture2D* Texture, const FString& File);
	/** Garde les deux tailles tirées d'une seule lecture. */
	const FSlateBrush* KeepBoth(const FString& Path, const FString& File, const FImage& Big, const FImage* Small);
};

/** Répétition d'une direction tenue (croix, stick, flèches du clavier passent par la répétition du système). */
struct FBSMenuStickRepeat
{
	float X = 0.f;
	float Y = 0.f;
	int32 Held = -1;
	float Wait = 0.f;
	/** Stick qui vient d'être choisi comme touche : muet jusqu'à son retour au centre. */
	bool bLocked = false;
};

/**
 * Affiche un écran de menu sans moteur (FBSMenuScreen) et lui traduit clavier, manette et souris. Plein écran, dessiné en
 * C++, sans .uasset. L'écran appartient à UBSMenuSubsystem, qui lit ses événements et ses sons.
 */
UCLASS()
class BESTSLAYER_API UBSMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Flèches, Entrée, Échap et leurs pareils à la manette : sans eux un écran ne se pilote plus. */
	static bool IsCoreKey(const FKey& Key);
	/** Dernière touche enfoncée dans un écran et pas encore relâchée. */
	const FKey& GetHeldKey() const { return HeldKey; }
	void Setup(UBSMenuTextures* InTextures) { Textures = InTextures; }
	void SetScreen(const TSharedPtr<FBSMenuScreen>& InScreen);
	/** « Reconnecté », par-dessus la partie qui reprend ; ne prend ni touche ni souris. */
	void ShowBack(bool bReduceMotion) { BackT = 0.f; bBackStill = bReduceMotion; }
	void HideBack() { BackT = -1.f; }
	/** Quelques mots au même endroit, plus longtemps et sans voile. */
	void ShowNote(const FString& Text, bool bReduceMotion) { Note = Text; NoteT = 0.f; bBackStill = bReduceMotion; }
	/** Étiquettes du hub, sous l'écran ouvert ; sans écran, le widget laisse passer la souris. */
	void SetOverlay(const TSharedPtr<FBSMenuHubOverlay>& InOverlay) { Overlay = InOverlay; }
	/** Largeur de l'écran dans la base 1080p. */
	float GetBaseWidth() const { return BaseWidth; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	/** Un autre écran prend le clavier : le relâchement n'arrivera plus ici, un maintien en cours s'annule. */
	virtual void NativeOnFocusLost(const FFocusEvent& InFocusEvent) override;
	virtual FReply NativeOnKeyChar(const FGeometry& InGeometry, const FCharacterEvent& InCharEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
	TSharedPtr<FBSMenuScreen> Screen;
	TSharedPtr<FBSMenuHubOverlay> Overlay;
	/** Mise en page des textes agrandis du Foyer, d'une image à l'autre. */
	mutable FBSTextFit::FMemory TextRoom;
	FBSMenuStickRepeat Stick;
	/** Dernière touche choisie dans la page des commandes, peut-être encore tenue. */
	FKey Taken;
	FKey HeldKey;
	/** La dernière touche enfoncée a servi de commande : son caractère n'est pas à écrire. */
	bool bCharTaken = false;
	/** Stick poussé pendant la capture : choisi seulement s'il le reste un instant, sans bouton (L3 l'incline souvent). */
	FKey StickWish;
	float StickWishS = 0.f;
	float BaseWidth = 1920.f;
	/** Secondes depuis le retour de la liaison ; négatif : rien à montrer. */
	float BackT = -1.f;
	bool bBackStill = false;
	FString Note;
	float NoteT = -1.f;

	FBSMenuPoint ToBase(const FGeometry& Geo, const FPointerEvent& Event) const;
	void TickStick(float Dt);
	/** Donne la touche à l'écran qui en attend une. */
	void Capture(const FKey& Key);
	void Take(const FKey& Key);
};
