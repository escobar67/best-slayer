#pragma once

#include "CoreMinimal.h"
#include "Data/BSBundleCheck.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BSBundleGuard.generated.h"

/**
 * Au lancement du jeu empaqueté, relit le manifeste embarqué (unreal/tools/embarquer.py) et compare : fichiers, tailles, assets.
 * Pièce vitale absente : message du système, puis fermeture. Son ou image absent : message, puis le jeu s'ouvre.
 * Écrit toujours `Saved/Livraison/embarque.json`, relu par unreal/tools/livrer.ps1. Dans l'éditeur : rien, sauf -BSEmbarque.
 * Lancé avec -unattended : aucun message, code de sortie 3 quand une pièce vitale manque.
 */
UCLASS()
class BESTSLAYER_API UBSBundleGuard : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Code de sortie du programme quand une pièce vitale manque. */
	static constexpr uint8 BrokenExitCode = 3;
	static FString ReportPath();

private:
	static bool ReadManifest(TArray<FBSBundleItem>& Out, FString& OutCommit);
	static void WriteReport(const FBSBundleReport& Report, const FString& Commit, double Ms);
};
