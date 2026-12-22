#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"

class FJsonObject;

/**
 * Source de nombres du PvP lue dans un JSON par Unreal (côté moteur seulement ; le cloud a son équivalent dans
 * `modules/pvp.fixture.sh`). Les clés à points descendent dans les objets et dans les listes (« lead_entry.1 ») ;
 * un booléen vaut 1 ou 0, les clés « _ » (documentation) ne sont pas listées par Children.
 */
class BESTSLAYER_API FBSPvpJsonNumbers : public IBSPvpNumbers
{
public:
	explicit FBSPvpJsonNumbers(TSharedPtr<FJsonObject> InRoot) : Root(MoveTemp(InRoot)) {}

	/** Lit Path ; une source vide (et une erreur) si le fichier manque ou est illisible. */
	static FBSPvpJsonNumbers FromFile(const FString& Path, TArray<FString>& OutErrors);

	bool IsValid() const { return Root.IsValid(); }
	virtual bool Number(const FString& Key, double& Out) const override;
	virtual bool Text(const FString& Key, FString& Out) const override;
	virtual TArray<FString> Children(const FString& Prefix) const override;

private:
	TSharedPtr<FJsonObject> Root;
};

/** Les trois jeux de réglages du Débordement, et le demi-côté de la cour. */
struct BESTSLAYER_API FBSPvpData
{
	FBSDebordementConfig Debordement;
	FBSPvpEconomyConfig Economy;
	FBSPvpCombatConfig Combat;
	/** arena_debordement.json > half (m). */
	float Half = 40.f;
};

namespace BSPvpData
{
	/** Lit pvp.json, arena_debordement.json et arena_waves.json dans DataDir (UBSGameDataSubsystem::ResolveDataDirectory). */
	BESTSLAYER_API bool Load(const FString& DataDir, FBSPvpData& Out, TArray<FString>& OutErrors);
}
