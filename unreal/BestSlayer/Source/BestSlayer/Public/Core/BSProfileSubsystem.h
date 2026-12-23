#pragma once

#include "Containers/Ticker.h"
#include "Core/BSProfileStore.h"
#include "Core/BSSaveDiskEngine.h"
#include "Core/BSSaveNotice.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/UniquePtr.h"
#include "BSProfileSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnProfileMessage, const FString& /*Message*/);
DECLARE_MULTICAST_DELEGATE(FBSOnProfileSaved);
DECLARE_MULTICAST_DELEGATE(FBSOnProfileClosing);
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

	/** Partie finie : compte, puis prévient l'écran de fin (OnMatchRecorded). */
	void RecordMatch(EBSMatchResult Result, const FBSMatchMeasures& Measures);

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

private:
	TUniquePtr<FBSEngineDisk> Disk;
	TUniquePtr<FBSProfileStore> Store;
	FBSSaveNotice Notice;
	FTSTicker::FDelegateHandle Heartbeat;
	FDelegateHandle SettingsFailedHandle;

	void Say(const FString& Message);
	bool HandleHeartbeat(float DeltaTime);
	static FBSProfileConfig ReadConfig();
	/** Vrai si un profil Godot existe sur ce PC. */
	static bool ReadGodotProfile(std::string& Out, bool& bOutPresent);
};
