#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Vfx/BSVfxTypes.h"

class ABSGrandRecycleur;
class ABSRecyclerScraps;
class ACameraActor;
class APlayerController;
class FBSAssembleModel;
class FBSBossArrival;
class UAudioComponent;
class UMaterialInstanceDynamic;

/**
 * Le Grand Recycleur dans le moteur, tenu par UBSBossStage : son corps se forme pièce par pièce pendant l'arrivée (une
 * section de matériau par pièce, glb_split_parts.py), gros plan sur les scies d'épaule, puis scies qui tournent et
 * crachent des étincelles tant qu'il vit (`rouages_vivants.gd`). À sa mort, ses morceaux retombent dans l'arène.
 */
class BESTSLAYER_API FBSRecyclerShow
{
public:
	/** À l'apparition du boss, avec ou sans mise en scène. */
	void Begin(ABSGrandRecycleur& Boss, ABSRecyclerScraps* InScraps, const FBSFlatJson& BossJson);
	/** Prépare le corps vide ; à appeler quand l'arrivée est réglée. */
	void BeginBuild(ABSGrandRecycleur& Boss);
	/** Une image de l'arrivée. ShakeOffset : secousse (cm, repère de la caméra) à appliquer au gros plan. */
	void TickBuild(ABSGrandRecycleur& Boss, FBSBossArrival& Arrival, APlayerController* Viewer, float Dt, const FVector& ShakeCm);
	/** Corps complet et caméra rendue (fin normale ou entrée coupée). */
	void EndBuild(ABSGrandRecycleur* Boss);
	/** Scies : à chaque image, du début de l'arrivée à la mort. */
	void TickSaws(ABSGrandRecycleur& Boss, float Dt);
	/** Le boss a quitté le jeu : flou et bruit des scies s'arrêtent. */
	void Silence(UObject* Context);
	/** Attente de la retombée après la mort ; vrai quand tout est fini. */
	bool TickDeath(const FVector& At, float Dt);
	bool IsBuilding() const { return bBuilding; }

private:
	struct FSection
	{
		int32 Slot = 0;
		int32 Part = 0;
		TWeakObjectPtr<UMaterialInstanceDynamic> Look;
	};
	struct FSaw
	{
		FBSBoneSpin Spin;
		float Dir = 1.f;
		int32 Bursts = 0;
		float NextBurst = 0.6f;
	};
	FBSVfxSheet Arrive;
	FBSVfxSheet SawLook;
	TArray<FSection> Sections;
	/** Os de chaque pièce : leur milieu est la place où les morceaux s'accrochent. */
	TArray<TArray<FName>> PartBones;
	TArray<FSaw> Saws;
	TWeakObjectPtr<ABSRecyclerScraps> Scraps;
	TWeakObjectPtr<UAudioComponent> Whine;
	TWeakObjectPtr<ACameraActor> CloseUp;
	TWeakObjectPtr<APlayerController> Watcher;
	/** Une seconde prise : la caméra du joueur reprend son sujet quand le gros plan finit. */
	bool bShot = false;
	/** Gros plan voulu par le joueur ; vide : pas encore lu. */
	TOptional<bool> CloseUpWanted;
	bool bBuilding = false;
	bool bScattered = false;
	/** Régime des scies, 0 à 1 : l'horloge de l'arrivée le tient, puis plein régime. */
	float Power = 1.f;
	float WhineDb = -30.f;
	/** Réglage d'animation du corps à rendre après l'assemblage. */
	uint8 PoseOption = 0;
	float StreamDebt = 0.f;
	float StreamClock = 0.f;
	float TrailClock = 0.f;
	float DeadFor = 0.f;

	FVector SawsMiddle(const ABSGrandRecycleur& Boss) const;
	bool SawEdge(const ABSGrandRecycleur& Boss, const FSaw& Saw, FVector& OutAt, FVector& OutAlong) const;
	void TickShot(ABSGrandRecycleur& Boss, const FBSAssembleModel& Build, float T, APlayerController* Viewer, const FVector& ShakeCm);
	void EndShot();
	/** Bruit des scies : monte en gros plan, puis reste au second plan, plus bas avec la distance. */
	void TickWhine(ABSGrandRecycleur& Boss);
	void DrawBlur(ABSGrandRecycleur& Boss, float Rpm);
};
