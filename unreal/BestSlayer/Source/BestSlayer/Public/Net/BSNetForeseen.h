#pragma once

#include "CoreMinimal.h"

/**
 * Coups que l'invité voit porter chez lui avant que l'hôte ne les confirme (sans moteur).
 *
 * Pendant le tick prédit de son héros, une réplique touchée par un geste (combo, finisher, percée, plongée…) répond « touché » :
 * enchaînement, étincelles, son et vibration partent tout de suite. Les dégâts restent à l'hôte : le chiffre s'affiche quand il
 * confirme. Le registre reconnaît alors ce coup et ne rejoue pas ses effets une seconde fois.
 */
class BESTSLAYER_API FBSNetForeseen
{
public:
	/** Au-delà (s), l'hôte n'a pas compté le coup : il est oublié. */
	static constexpr double KeepS = 1.0;
	static constexpr int32 Max = 64;

	/** Ouvert autour du tick prédit : hors de lui, rien n'est deviné. */
	class BESTSLAYER_API FScope
	{
	public:
		FScope(FBSNetForeseen& Book, double NowS);
		~FScope();
		FScope(const FScope&) = delete;
		FScope& operator=(const FScope&) = delete;
	private:
		FBSNetForeseen* Before = nullptr;
	};

	/** Vrai pendant le tick prédit du joueur de ce poste ; toujours faux en solo et chez l'hôte. */
	static bool IsGuessing();
	/** Registre du tick en cours ; nul hors de lui. */
	static FBSNetForeseen* Current();
	/** Geste du héros lui-même : il touche là où on le voit frapper. Faux pour un objet, un écho ou un ultime. */
	static bool IsGesture(const FString& Tag);

	/** Note un coup montré sur Target. */
	void Note(uint32 Target, const FString& Tag);
	/** L'hôte confirme un coup : vrai (et oublié) s'il a déjà été montré. */
	bool Confirm(uint32 Target, const FString& Tag, double NowS);
	void Reset() { Shown.Reset(); }
	int32 Num() const { return Shown.Num(); }

private:
	struct FShown
	{
		uint32 Target = 0;
		FString Tag;
		double AtS = 0.0;
	};
	TArray<FShown> Shown;
	double ClockS = 0.0;
};
