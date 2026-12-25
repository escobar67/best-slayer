#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetUpnp.h"

struct FBSNetPortJob;

/**
 * Ouvre le port de l'hôte sur sa box sans jamais figer le jeu : recherche, renouvellement et suppression se font dans un
 * fil à part. La redirection a une durée finie, renouvelée à mi-vie ; un plantage ne la laisse donc pas ouverte.
 *
 *   Opener.Start(24680, Config);
 *   if (Opener.Poll(FPlatformTime::Seconds())) { … Opener.GetNat(), Opener.GetPublicAddress() … }   // à chaque image
 *   Opener.Stop();                                        // en quittant le salon, sans attente
 *   FBSNetPortOpener::Finish(Config.UpnpStopWaitMs);      // en fermant le jeu, attente bornée
 */
class BESTSLAYER_API FBSNetPortOpener
{
public:
	FBSNetPortOpener() = default;
	~FBSNetPortOpener();
	FBSNetPortOpener(const FBSNetPortOpener&) = delete;
	FBSNetPortOpener& operator=(const FBSNetPortOpener&) = delete;

	void Start(int32 Port, const FBSNetConfig& Config);
	/** Vrai quand le résultat vient de changer. */
	bool Poll(double NowS);
	/** Supprime la redirection, même si la recherche n'est pas finie. */
	void Stop();
	EBSNetNat GetNat() const { return Nat; }
	/** Adresse à donner aux amis ; vide si le port n'est pas ouvert. */
	const FString& GetPublicAddress() const { return PublicAddress; }
	/** Port à donner avec cette adresse. */
	int32 GetPublicPort() const { return PublicPort; }

	/** Attend les fils encore en cours, WaitMs au plus, puis leur demande d'abandonner. */
	static void Finish(int32 WaitMs);

private:
	TSharedPtr<FBSNetPortJob> Job;
	EBSNetNat Nat = EBSNetNat::None;
	FString PublicAddress;
	int32 PublicPort = 0;
	double RenewAtS = 0.0;
};
