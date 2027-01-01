#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Loading/BSPreloadPlan.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/UObjectGlobals.h"
#include "BSRunPreload.generated.h"

class UPackage;
class UWorld;

/**
 * Charge en tâche de fond tout ce qu'une partie peut demander (modèles, clips, sons, effets, arène), et le garde en mémoire
 * jusqu'à la partie suivante : le premier ennemi d'une vague ne fige plus l'image. La liste vient de Data/prechargement.json
 * et des assets réellement importés, jamais d'une liste écrite dans le code.
 *
 *  - Accueil ouvert : tout ce qui est commun et les quatre héros arrivent doucement derrière le menu.
 *  - Partie ouverte (seul, hôte, invité, Débordement) : le voile attend la fin, avec un avancement vrai.
 *  - En vague : tout chargement qui bloque le jeu est nommé au journal et compté (`GetStalls`, play_report.json).
 *
 * Paquet par paquet et non par FStreamableManager : son lot d'assets déjà en mémoire peut faire tomber le moteur (5.7, 5.8,
 * forum d'Epic, sujet 2734148), et c'est exactement le cas de « Rejouer ».
 */
UCLASS()
class BESTSLAYER_API UBSRunPreload : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UBSRunPreload* Of(const UObject* Context);
	/** La carte d'une partie s'ouvre avec ces choix. `bWait` : le voile et la première vague attendent la fin (faux à l'accueil). */
	static void Prepare(const UObject* Context, const FBSPreloadRun& Run, bool bWait);
	/** La partie attend encore ses assets. */
	static bool IsHolding(const UObject* Context);
	/** Plus personne ne peut attendre : le voile se lève, le reste arrive en fond. */
	static void StopWaiting(const UObject* Context);
	/** Part chargée (0 à 1) ; négatif : rien n'est attendu. */
	static float Share(const UObject* Context);
	/** Un fichier vient d'être lu en bloquant le jeu (image d'écran) : compté si une vague est en cours. */
	static void NoteStall(const UObject* Context, const FString& What);

	/** Chargements qui ont bloqué une vague depuis le début de la partie, dans l'ordre. */
	const TArray<FString>& GetStalls() const { return Stalls; }
	const FBSPreloadGate& GetGate() const { return Gate; }

private:
	void Begin(const FBSPreloadRun& Run, bool bWait);
	bool Step(float DeltaTime);
	void Pump();
	void HandlePackage(const FName& PackageName, UPackage* Loaded, EAsyncLoadingResult::Type Result);
	void HandleSyncLoad(const FString& PackageName);
	bool InWave() const;
	bool ReadRules();
	static TArray<FString> Everything();
	static UObject* MainAsset(const FString& PackageName);

	FBSPreloadRules Rules;
	TArray<FBSPreloadHero> Heroes;
	bool bRulesRead = false;
	bool bRulesOk = false;

	/** Ce que la partie garde en mémoire. */
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Held;
	/** Partie d'avant : rendue seulement quand la suivante est complète, pour ne pas relire ce qui sert aux deux. */
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Before;
	TArray<FString> Queue;
	int32 Next = 0;
	TSet<FName> Flying;
	FBSPreloadGate Gate;
	bool bWaiting = false;
	double StartedAt = 0.0;
	double LastStep = 0.0;
	TArray<FString> Stalls;
	FTSTicker::FDelegateHandle StepHandle;
	FDelegateHandle SyncHandle;
};
