#pragma once

#include "CoreMinimal.h"
#include <functional>
#include <string>

/** Version et empreinte des données du jeu (game_data.gd, ADR-0009) : une partie suspendue ne se reprend qu'avec les mêmes. */
struct FBSContentStamp
{
	int64 DataVersion = 0;
	/** SHA-256, 64 chiffres ; vide si le manifeste est illisible. */
	std::string Hash;
};

namespace BSContentHash
{
	/** Manifeste des données, dans assets/data. */
	constexpr const char* ManifestName = "data_manifest.json";
	/**
	 * Même empreinte que Godot : domaines du manifeste triés, nom puis texte (fins de ligne ramenées à « \n »), fichiers sans
	 * schema_version entier ignorés. ReadFile rend faux si le fichier manque.
	 */
	BESTSLAYER_API FBSContentStamp Compute(const std::function<bool(const std::string& /*Nom*/, std::string& /*Texte*/)>& ReadFile);
}
