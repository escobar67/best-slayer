#pragma once

#include "CoreMinimal.h"
#include <map>
#include <string>
#include <vector>

/**
 * Tout ce que la sauvegarde demande à la machine : fichiers d'un dossier, heure, processus, hasard. Les règles
 * (FBSProfileStore, FBSSettingsStore) ne connaissent que cette interface : les tests y injectent les pannes.
 * Les noms de fichiers sont relatifs au dossier du joueur.
 */
class IBSSaveDisk
{
public:
	virtual ~IBSSaveDisk() = default;

	virtual bool Exists(const std::string& Name) const = 0;
	virtual bool Read(const std::string& Name, std::string& Out) const = 0;
	/** Écrit tout le fichier et le pousse sur le disque ; faux si une seule étape échoue. */
	virtual bool Write(const std::string& Name, const std::string& Bytes) = 0;
	/** Petit repère sans gravité (verrou, partie en cours) : pas poussé sur le disque, donc sans à-coup en plein combat. */
	virtual bool WriteNote(const std::string& Name, const std::string& Bytes) { return Write(Name, Bytes); }
	virtual bool Remove(const std::string& Name) = 0;
	/** To ne doit pas exister. */
	virtual bool Rename(const std::string& From, const std::string& To) = 0;
	virtual bool Copy(const std::string& From, const std::string& To) = 0;

	/** Heure UTC, secondes depuis 1970. */
	virtual int64 NowUnix() const = 0;
	/** Numéro de ce processus, et vrai si un autre tourne encore. */
	virtual int32 ProcessId() const = 0;
	virtual bool IsProcessAlive(int32 Pid) const = 0;
	/** Octets au hasard (identifiant de profil). */
	virtual void RandomBytes(uint8* Out, int32 Count) = 0;
};

namespace BSSaveFile
{
	/** « 2026-12-22T09:30:05 » (UTC), comme Time.get_datetime_string_from_system(true). */
	BESTSLAYER_API std::string IsoTime(int64 Unix);
	/** Remplace Name par Bytes sans jamais laisser un fichier à moitié écrit : « .tmp », puis renommage. */
	BESTSLAYER_API bool WriteAtomic(IBSSaveDisk& Disk, const std::string& Name, const std::string& Bytes);
	/**
	 * Coupure entre la suppression de l'ancien fichier et le renommage : seul « .tmp » reste, complet. Vrai s'il a repris la
	 * place de Name. bSealed : le fichier porte une somme de contrôle, vérifiée d'abord.
	 */
	BESTSLAYER_API bool RecoverTemp(IBSSaveDisk& Disk, const std::string& Name, bool bSealed);
}

/** Disque en mémoire, pour les tests : pannes, heure et processus réglables. */
class BESTSLAYER_API FBSMemoryDisk : public IBSSaveDisk
{
public:
	std::map<std::string, std::string> Files;
	int64 Now = 1766396400;
	int32 Pid = 100;
	std::vector<int32> AlivePids;
	/** Noms dont l'écriture, la suppression ou le renommage (vers ce nom) échoue. */
	std::vector<std::string> FailWrite;
	/** Fichiers présents mais tenus par un autre programme. */
	std::vector<std::string> FailRead;
	/** Un fichier tenu ne se supprime pas et ne se déplace pas. */
	std::vector<std::string> FailRemove;
	std::vector<std::string> FailRename;
	/** Écriture tronquée à tant d'octets, qui se dit réussie (disque plein, coupure) ; −1 : aucune. */
	int32 TruncateAt = -1;
	int32 Writes = 0;
	/** Le jeu plante après tant d'opérations, la dernière écriture coupée au milieu ; 0 : planté, −1 : jamais. */
	int32 CrashIn = -1;

	virtual bool Exists(const std::string& Name) const override { return Files.count(Name) > 0; }
	virtual bool Read(const std::string& Name, std::string& Out) const override;
	virtual bool Write(const std::string& Name, const std::string& Bytes) override;
	virtual bool Remove(const std::string& Name) override;
	virtual bool Rename(const std::string& From, const std::string& To) override;
	virtual bool Copy(const std::string& From, const std::string& To) override;
	virtual int64 NowUnix() const override { return Now; }
	virtual int32 ProcessId() const override { return Pid; }
	virtual bool IsProcessAlive(int32 InPid) const override;
	virtual void RandomBytes(uint8* Out, int32 Count) override;

private:
	bool Crashed();
	uint32 Seed = 1;
};
