#pragma once

#include "CoreMinimal.h"

/**
 * Gestionnaire de voix (GDD Sons & musique R2, R3, R4 ; CA-02, CA-04). Portage fidèle de `src/core/audio_voice_model.gd` :
 * logique pure, sans moteur audio. Décide si un son peut jouer et quelles voix couper ; le sous-système audio crée et
 * coupe les composants selon ses réponses.
 *
 * Priorités (échelle du Feedback) : 1 télégraphes et alertes de vie, 2 coups reçus, 3 coups portés / compétences / objets,
 * 4 ambiance et gemmes. Plus le nombre est petit, plus le son est important.
 *   - au plus MaxPerSound instances d'un même son : la plus ancienne est remplacée si le nouveau son est au moins aussi
 *     important, sinon le nouveau est refusé ;
 *   - au plus MaxVoices voix : la moins importante (puis la plus ancienne) est volée si elle ne l'est pas plus que le
 *     nouveau son ; une voix P1 n'est JAMAIS volée : un P1 joue toujours, quitte à dépasser la limite.
 *
 * Exemple :
 *   FBSVoiceModel Voices(48, 4);
 *   const FBSVoiceRequest R = Voices.Request(TEXT("explosion"), 2, NowMs);
 *   if (R.bOk) { for (int32 Id : R.Stop) StopComponent(Id); Play(...); garder R.Id ; Voices.Release(R.Id) à la fin }
 */
struct BESTSLAYER_API FBSVoiceRequest
{
	bool bOk = false;
	int32 Id = -1;
	/** Voix à couper avant de jouer (déjà libérées dans le modèle). */
	TArray<int32> Stop;
};

class BESTSLAYER_API FBSVoiceModel
{
public:
	static constexpr int32 P1 = 1;

	explicit FBSVoiceModel(int32 InMaxVoices = 48, int32 InMaxPerSound = 4);

	/** Demande de jouer Event (priorité Priority) à l'instant NowMs. */
	FBSVoiceRequest Request(const FString& Event, int32 Priority, int64 NowMs);
	/** La voix Id est terminée ou coupée (sans effet si elle n'existe plus). */
	void Release(int32 Id);
	int32 Count() const { return Voices.Num(); }
	int32 CountOf(const FString& Event) const;
	bool HasVoice(int32 Id) const;
	int32 GetMaxVoices() const { return MaxVoices; }

	/** Index de variante (R4) : jamais Last quand il y en a plusieurs. U ∈ [0, 1[ vient du hasard cosmétique. */
	static int32 PickVariant(int32 Variants, int32 Last, float U);
	/** Variation (R4) : UPitch, UVolume ∈ [−1, 1]. Hauteur = 1 ± PitchVar ; volume = ± VolumeVarDb / 2 (comme Godot). */
	static float VariationPitch(float UPitch, float PitchVar);
	static float VariationVolumeDb(float UVolume, float VolumeVarDb);

	/**
	 * Vrai si Event a déjà démarré il y a moins de WindowMs, au même endroit (≤ RadiusCm) ou sans position.
	 * Sert quand deux chemins jouent le même son pour le même coup (impact du héros sur plusieurs cibles au même tick).
	 */
	bool IsDuplicate(const FString& Event, bool bHasPos, const FVector& Pos, int64 NowMs, int32 WindowMs, float RadiusCm) const;
	void NoteStarted(const FString& Event, bool bHasPos, const FVector& Pos, int64 NowMs);

	/** Un télégraphe de boss commence : ducking pendant DurationMs (prolongé si un autre est en cours). */
	void StartDuck(int64 NowMs, int64 DurationMs);
	/** Atténuation à appliquer maintenant (DepthDb pendant le ducking, 0 sinon). */
	float DuckDb(int64 NowMs, float DepthDb = -4.f) const;

	/**
	 * F2 : volume plein jusqu'à FullM, décroissance (amplitude linéaire) jusqu'à SilentM, silence au-delà ; un P1 ne
	 * descend jamais sous P1FloorDb (il reste audible hors champ). Distance en MÈTRES. Renvoie des dB (0 plein, −80 silence).
	 */
	static float AttenuationDb(float DistanceM, int32 Priority, float FullM, float SilentM, float P1FloorDb);

private:
	struct FVoice
	{
		int32 Id = 0;
		FString Event;
		int32 Priority = 3;
		int64 Started = 0;
	};
	struct FRecent
	{
		FString Event;
		int64 T = 0;
		bool bHasPos = false;
		FVector Pos = FVector(0.0, 0.0, 0.0);
	};

	/** Voix la moins importante, puis la plus ancienne ; jamais un P1 ni une voix de Excluded. -1 si aucune. */
	int32 StealCandidate(const TArray<int32>& Excluded) const;

	int32 MaxVoices = 48;
	int32 MaxPerSound = 4;
	TArray<FVoice> Voices;
	TArray<FRecent> Recent;
	int32 NextId = 1;
	int64 DuckUntil = -1;
};

/** Conversions d'amplitude (identiques à linear_to_db / db_to_linear de Godot). */
namespace BSAudioMath
{
	BESTSLAYER_API float LinearToDb(float Linear);
	BESTSLAYER_API float DbToLinear(float Db);
}
