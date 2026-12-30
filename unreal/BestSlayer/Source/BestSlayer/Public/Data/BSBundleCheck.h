#pragma once

#include "CoreMinimal.h"

/** Un fichier ou un asset que le manifeste embarqué promet. */
struct FBSBundleItem
{
	/** « assets/data/hud.json » ou « /Game/BestSlayer/Maps/L_Fonderie ». */
	FString Path;
	/** Taille promise ; négative pour un asset Unreal (présent ou non, sans taille). */
	int64 Bytes = -1;
	/** Sans lui, la partie ne peut pas commencer. */
	bool bVital = false;
	bool bFound = false;
	int64 FoundBytes = -1;
};

enum class EBSBundleVerdict : uint8 { Whole, Poorer, Broken };

/** Bilan du jeu empaqueté au lancement : ce qui manque, et si la partie peut commencer. Logique pure. */
struct BESTSLAYER_API FBSBundleReport
{
	EBSBundleVerdict Verdict = EBSBundleVerdict::Whole;
	/** Chemins manquants ou tronqués, les vitaux d'abord. */
	TArray<FString> Missing;
	int32 VitalMissing = 0;
	int32 Checked = 0;

	/** `bManifestRead` faux : le dossier embarqué est absent ou illisible, rien ne peut être lu. */
	static FBSBundleReport Judge(const TArray<FBSBundleItem>& Items, bool bManifestRead);
	/** Message au joueur : ce qui se passe, ce qu'il peut faire, puis la liste (`MaxLines` lignes au plus). */
	FString PlayerText(const FString& ReportFile, int32 MaxLines = 12) const;
};
