#pragma once

#include "CoreMinimal.h"
#include "UI/BSHudModels.h"
#include "UI/Hud/BSRunHudAnnounce.h"
#include "UI/Hud/BSRunHudCaptions.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "UI/Hud/BSRunHudGauges.h"
#include "UI/Menus/BSTextFit.h"

class AActor;
class APlayerController;
class FSlateWindowElementList;
class UBSMenuTextures;
struct FGeometry;

/**
 * Ce que les deux HUD de partie (joueur seul ou hôte, et invité) lisent de la même façon : le calme, le viseur, la file
 * d'annonces, les sons écrits. Chaque HUD garde sa source de données et appelle Update puis Paint.
 */
class BESTSLAYER_API FBSHudReading
{
public:
	/** Lit hud.json et branche les sous-titres sur les sons de ce poste, tant que Owner vit. */
	void Start(UObject& Owner);

	/** Rythme et chaleur du héros, quel que soit son kit. */
	static FBSRunHudBeat BeatOf(const AActor& Hero);
	/** Bannière de vague ou de phase : elle entre dans la file à son début. */
	void Hear(const FBSBannerState& Banner);
	void Say(const FString& Title, const FString& Sub, const FLinearColor& Color, float LifeS);

	struct FNow
	{
		/** Héros debout ; nul : rien à lire. */
		const AActor* Hero = nullptr;
		/** Parts prêtes : esquive, compétence, ultime. */
		float Ready[FBSRunHudFocus::Skills] = {1.f, 1.f, 1.f};
		/** Un combat, une vie entamée, un compte à rebours qui finit : le HUD reste. */
		bool bBusy = true;
		/** La carte-titre d'un boss ou le K.O. ont la parole. */
		bool bHush = false;
	};
	void Update(const FNow& Now, float Dt);

	/** Autour du viseur ; Mid : sa place, en pixels du widget. */
	int32 PaintFocus(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, UBSMenuTextures* Pictures, const FVector2f& Mid, float Zoom,
		float Alpha, bool bReduceMotion, bool bPhotosensitive) const;
	/** L'annonce en cours, sous TopPx (pixels du widget) ; bSlim : une ligne, pendant un combat. */
	int32 PaintNews(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float TopPx, bool bSlim, float Zoom, float Alpha, bool bReduceMotion) const;
	/** Sons écrits, au-dessus de la lame. */
	int32 PaintCaptions(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const APlayerController* Player, const FBSRunHudGaugeLayout& Layout,
		float Zoom, float Alpha) const;

	/** Chaleur et crans pour la lame. */
	const FBSRunHudBeat& Beat() const { return Pulse; }

	FBSRunHudCalm Calm;
	FBSRunHudFocus Focus;
	FBSRunHudNewsQueue News;
	FBSRunHudCaptions Captions;
	bool bCaptions = false;
	/** Mise en page des textes agrandis, d'une image à l'autre. */
	mutable FBSTextFit::FMemory Gauges;
	mutable FBSTextFit::FMemory Board;
	mutable FBSTextFit::FMemory Said;

private:
	FBSRunHudBeat Pulse;
	EBSBannerKind HeardKind = EBSBannerKind::None;
	int32 HeardWave = 0;
};
