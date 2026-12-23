#pragma once

#include "Core/BSSaveDisk.h"

/**
 * Vrai disque : un dossier du joueur (Saved/Profil ; dans un jeu livré, %LOCALAPPDATA%/BestSlayer/Saved/Profil). Chaque
 * écriture est poussée jusqu'au disque avant de se dire réussie.
 */
class BESTSLAYER_API FBSEngineDisk : public IBSSaveDisk
{
public:
	/** Crée le dossier s'il manque. */
	explicit FBSEngineDisk(const FString& InFolder);
	/** Dossier des sauvegardes ; -BSProfil=<nom> en ouvre un autre (deux joueurs sur un PC, essais). */
	static FString PlayerFolder();
	/** Lit un fichier entier, n'importe où ; faux s'il manque ou dépasse 32 Mo. */
	static bool ReadWhole(const FString& Path, std::string& Out);

	const FString& GetFolder() const { return Folder; }
	/** Réessaie 0,15 s un fichier tenu par un autre programme ; faux quand une attente se verrait (en plein combat). */
	bool bPatient = true;

	virtual bool Exists(const std::string& Name) const override;
	virtual bool Read(const std::string& Name, std::string& Out) const override;
	virtual bool Write(const std::string& Name, const std::string& Bytes) override { return Put(Name, Bytes, true); }
	virtual bool WriteNote(const std::string& Name, const std::string& Bytes) override { return Put(Name, Bytes, false); }
	virtual bool Remove(const std::string& Name) override;
	virtual bool Rename(const std::string& From, const std::string& To) override;
	virtual bool Copy(const std::string& From, const std::string& To) override;
	virtual int64 NowUnix() const override;
	virtual int32 ProcessId() const override;
	virtual bool IsProcessAlive(int32 Pid) const override;
	virtual void RandomBytes(uint8* Out, int32 Count) override;

private:
	FString Folder;

	FString PathOf(const std::string& Name) const;
	/** bPush : attend que le disque l'ait vraiment écrit (quelques ms). */
	bool Put(const std::string& Name, const std::string& Bytes, bool bPush);
};
