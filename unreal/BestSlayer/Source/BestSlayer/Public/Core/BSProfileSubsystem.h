#pragma once

#include "Containers/Ticker.h"
#include "Core/BSProfileStore.h"
#include "Core/BSRunSave.h"
#include "Core/BSSaveDiskEngine.h"
#include "Core/BSSaveNotice.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/UniquePtr.h"
#include "BSProfileSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnProfileMessage, const FString& /*Message*/);
DECLARE_MULTICAST_DELEGATE(FBSOnProfileSaved);
DECLARE_MULTICAST_DELEGATE(FBSOnProfileClosing);
DECLARE_MULTICAST_DELEGATE_TwoParams(FBSOnRunSuspending, UWorld* /*Monde*/, FBSRunSave& /*À compléter*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FBSOnRunResuming, UWorld* /*Monde*/, const FBSRunSave& /*Partie rendue*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnMatchRecorded, const FBSMetaReport& /*Bilan*/);

/**
 * Profil du joueur dans le moteur : lu au lancement, gardé dans Saved/Profil/profile.json avec ses secours, rendu à la
 * fermeture. Les parties sont comptées par UBSCoreWorldLink ; les écrans lisent GetStore().Summary() et GetLastReport().
 *
 * Premier lancement : reprend une fois le profil du jeu Godot de ce PC (%APPDATA%/Godot/app_userdata/BestSlayer), sans y
 * toucher.
 */
UCLASS()
class BESTSLAYER_API UBSProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Le profil du jeu ouvert ; nul dans un commandlet ou avant le lancement. */
	static UBSProfileSubsystem* Get();

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	FBSProfileStore& GetStore() { return *Store; }
	const FBSProfileStore& GetStore() const { return *Store; }

	/** Ce que le joueur n'a pas encore ouvert au Foyer (« carte », « mutateur », « arene »). */
	TArray<FString> HearthLocked(const char* Kind) const;

	/** Écriture en plein combat : un fichier tenu par un autre programme n'est pas attendu, l'image ne se fige pas. */
	void DuringPlay(TFunctionRef<void(FBSProfileStore&)> Work);

	/** Partie finie : compte, puis prévient l'écran de fin (OnMatchRecorded). */
	void RecordMatch(EBSMatchResult Result, const FBSMatchMeasures& Measures);

	/**
	 * Suspend la partie : vrai si le fichier est écrit. Save.Mode : « tranche », « complete »…, sans le préfixe du profil.
	 */
	bool SuspendRun(const FBSRunSave& Save);
	/**
	 * Accueil, « Reprendre la partie » : lit la partie, laissée sur le disque, et la tient prête pour la carte qui s'ouvre. Faux si elle
	 * ne peut pas être reprise ; le joueur en a été prévenu.
	 */
	bool PrepareResume();
	/** La partie tenue prête, sans la prendre ; nulle s'il n'y en a pas. */
	const FBSRunSave* GetPrepared() const { return Prepared.Get(); }
	/** Premier pas de la partie reprise : elle quitte le disque. Faux si le fichier résiste, elle ne doit pas commencer. */
	bool StartPrepared();
	/** Carte quittée avant ce premier pas : la partie est toujours sur le disque. */
	void ForgetPrepared() { Prepared.Reset(); }
	/** Même chose après une reprise ratée, en le disant au joueur. */
	void ReturnPrepared();
	/** Une nouvelle partie commence : celle qui attendait, compte comme un abandon. */
	void AbandonSuspend();

	/** Icône de sauvegarde et messages au joueur, profil et options confondus ; affichés par UBSSaveNoticeWidget. */
	FBSSaveNotice& GetNotice() { return Notice; }
	const FBSSaveNotice& GetNotice() const { return Notice; }

	/** Mêmes messages, pour qui veut les montrer autrement ; ceux du lancement sont déjà dans GetNotice. */
	FBSOnProfileMessage OnMessage;
	FBSOnProfileSaved OnSaved;
	/** Bilan de maîtrise de la partie finie, juste après l'annonce de la victoire ou de la défaite. Écran de fin. */
	FBSOnMatchRecorded OnMatchRecorded;
	/** Juste avant la fermeture : une partie encore ouverte se compte ici. */
	FBSOnProfileClosing OnClosing;
	/** Partie sur le point d'être écrite : un système que le directeur ne connaît pas (forge) y ajoute sa part. */
	FBSOnRunSuspending OnRunSuspending;
	/** Objets et cartes rendus, vie pas encore : le même système reprend sa part et pose ses stats. */
	FBSOnRunResuming OnRunResuming;

private:
	TUniquePtr<FBSEngineDisk> Disk;
	TUniquePtr<FBSProfileStore> Store;
	FBSSaveNotice Notice;
	TUniquePtr<FBSRunSave> Prepared;
	FTSTicker::FDelegateHandle Heartbeat;
	FDelegateHandle SettingsFailedHandle;

	void Say(const FString& Message);
	bool HandleHeartbeat(float DeltaTime);
	static FBSProfileConfig ReadConfig();
	/** Vrai si un profil Godot existe sur ce PC. */
	static bool ReadGodotProfile(std::string& Out, bool& bOutPresent);
};
