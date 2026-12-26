#pragma once

#include "CoreMinimal.h"
#include "UI/BSHudModels.h"
#include "UI/Hud/BSRunHudAnnounce.h"
#include "UI/Hud/BSRunHudBoss.h"
#include "UI/Hud/BSRunHudCaptions.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "UI/Hud/BSRunHudGauges.h"
#include "UI/Menus/BSTextFit.h"

class AActor;
class ABSBossBase;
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
	/** Ce boss arme ou porte un coup : l'écran se tait pour qu'on l'esquive. */
	static bool Strikes(const ABSBossBase& Boss);
	/** Pince posée sur la cible de ce joueur, dans une image de Size pixels ; Size nul : celle de sa fenêtre. */
	static FBSLockSpot LockOf(const APlayerController* Player, const FVector2f& Size = FVector2f(0.f, 0.f));
	/** Bannière de vague ou de phase : elle entre dans la file à son début. */
	void Hear(const FBSBannerState& Banner);
	/** bNamed : la barre du boss est à l'écran et porte déjà son nom ; une réplique ne le redit pas. */
	void Say(const FString& Title, const FString& Sub, const FLinearColor& Color, float LifeS, EBSAnnounce Kind, bool bNamed);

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
		/** À terre : les annonces attendent sans vieillir. */
		bool bDown = false;
		/** Un boss arme ou porte un coup : ce qui n'aide pas à l'esquiver s'efface. */
		bool bStrike = false;
		/** Un boss est debout : les annonces ordinaires attendent un vrai répit. */
		bool bBoss = false;
		/** Compte ce boss, s'il est debout. */
		void See(const ABSBossBase& Boss);
	};
	void Update(const FNow& Now, float Dt);

	/** Autour du viseur ; Mid : sa place, en pixels du widget ; Player : sa pince, s'il fixe une cible. */
	int32 PaintFocus(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, UBSMenuTextures* Pictures, const APlayerController* Player, const FVector2f& Mid,
		float Zoom, float Alpha, bool bReduceMotion, bool bPhotosensitive) const;
	/** L'annonce en cours, sous TopPx (pixels du widget) ; bSlim : une ligne, pendant un combat. */
	int32 PaintNews(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float TopPx, bool bSlim, float Zoom, float Alpha, bool bReduceMotion) const;
	/** Plaques du haut à la dernière image (base 1080) : la colonne du boss ou de la vague, puis l'annonce. */
	const TArray<FBSMenuRect>& TopPlates() const { return Plates; }
	/** Sons écrits, au-dessus de la lame. */
	int32 PaintCaptions(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const APlayerController* Player, const FBSRunHudGaugeLayout& Layout,
		float Zoom, float Alpha) const;

	/** Barre du boss, la même pour tous ; OutBottom : bas du bloc (pixels du widget), où se rangent les annonces. */
	static int32 PaintBoss(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FBSRunHudBoss& Bar, const FBSBossBarModel& Model, float Alpha, float Under,
		float Zoom, FBSTextFit::FMemory& Memory, float& OutBottom);
	/** Couleur de Slate, telle que les menus l'attendent. */
	static FBSMenuColor Ink(const FLinearColor& Color);

	/** Chaleur et crans pour la lame. */
	const FBSRunHudBeat& Beat() const { return Pulse; }
	/** Opacité de ce qui se lit plus tard (niveau, ressources, objets, horloge) : au calme et pendant un coup de boss, il s'efface. */
	float Aside() const { return Calm.Alpha() * Quiet; }
	/** Part gardée pendant un coup de boss, sans le calme. */
	float Still() const { return Quiet; }
	/** Ligne de vague : elle reste tant qu'un compte à rebours, un événement ou une escorte attend le joueur. */
	float Goal(bool bWaiting) const { return bWaiting ? 1.f : Calm.Alpha(); }

	FBSRunHudCalm Calm;
	FBSRunHudFocus Focus;
	FBSRunHudNewsQueue News;
	FBSRunHudCaptions Captions;
	bool bCaptions = false;
	/** Mise en page des textes agrandis, d'une image à l'autre. */
	mutable FBSTextFit::FMemory Gauges;
	mutable FBSTextFit::FMemory Board;
	mutable FBSTextFit::FMemory Said;
	mutable FBSTextFit::FMemory BossText;

private:
	FBSRunHudBeat Pulse;
	float Quiet = 1.f;
	mutable TArray<FBSMenuRect> Plates;
	EBSBannerKind HeardKind = EBSBannerKind::None;
	int32 HeardWave = 0;
};
