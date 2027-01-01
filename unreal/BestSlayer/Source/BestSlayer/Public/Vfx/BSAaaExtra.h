#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSAaaFlip.h"
#include "Vfx/BSVfxConfig.h"

/** Montée de niveau (vfx_aaa.json > level_up). */
struct BESTSLAYER_API FBSAaaLevelUpLook
{
	FLinearColor Color = FLinearColor(0.171f, 0.831f, 1.f);
	float Seconds = 0.6f;
	float HeightCm = 600.f;
	float RadiusCm = 80.f;
	/** Portée des langues d'air au ras du sol. */
	float WaveCm = 300.f;
	float Energy = 1.5f;
	float LightEnergy = 2.6f;
	float LightRangeCm = 500.f;
	int32 Jets = 9;
	int32 Gusts = 14;
	int32 Embers = 16;

	bool Load(const FBSFlatJson& Aaa, TArray<FString>& OutErrors);
	/** Le même pour plusieurs niveaux d'un coup (plus ample, pas plus blanc) ou pour un allié (plus bas, plus doux). */
	FBSAaaLevelUpLook For(int32 Levels, bool bAlly) const;
};

/**
 * Recettes des effets restants, sans moteur : Mère-Crachat, chaîne du Contremaître, choc contre le décor, ennemi sonné,
 * objets. Mêmes règles que BSVfxRecipes : ce qui frappe est montré à sa taille exacte, aucun anneau au sol.
 */
namespace BSAaaRecipes
{
	/** Dégradé d'acide tiré de la couleur du boss. */
	BESTSLAYER_API FBSVfxRamp AcidRamp(const FBSVfxConfig& Cfg);

	// --- Mère-Crachat ---
	/** Crachat en vol : goutte lourde, traîne courte et chapelet de gouttes qui décroche. */
	BESTSLAYER_API void AcidFlight(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, bool bDrip = true);
	/** Impact d'un crachat : couronne de liquide jusqu'au bord exact, lambeaux qui retombent, gouttes et vapeur. bFirst : le premier de la salve éclaire. */
	BESTSLAYER_API void AcidSplash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, bool bFirst);
	/** Flaque : bulles et vapeur ; Age01 → 1, elle sèche. À appeler à chaque image. */
	BESTSLAYER_API void AcidPuddle(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Age01, float Dt, float& Debt, int32& Serial);
	/** Gorgée : filets d'air et de bile aspirés vers la gueule, et bord cassé à RadiusCm, la portée exacte (couche Glow). K : force 0 à 1. */
	BESTSLAYER_API void GulpFlow(FBSVfxMesh& Glow, const FBSVfxConfig& Cfg, const FBSAaaView& View, const FVector& Mouth, const FVector& Feet, float RadiusCm, float TimeS, float K);
	/** Point faible : cœur de la gueule ouverte (couche Glow). */
	BESTSLAYER_API void GulpMaw(FBSVfxMesh& Glow, const FBSVfxConfig& Cfg, const FBSAaaView& View, const FVector& Mouth, float TimeS, float K, bool bCalm = false);
	BESTSLAYER_API void GulpSpit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Mouth, const FVector& Dir);
	/** Retombée du bond : terre, poussière humide et bile ; ne blesse pas, donc pas de couleur de danger au bord. */
	BESTSLAYER_API void HopLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float BodyCm);
	BESTSLAYER_API void EggBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet);

	// --- Contremaître ---
	/** Chaîne de From à To (couche Solid) : maillons alternés, ventre SagCm au milieu. */
	BESTSLAYER_API void Chain(FBSVfxMesh& Solid, const FVector& From, const FVector& To, float SagCm, float LinkCm);
	/** Arête chaude le long de la chaîne lancée : elle se lit de loin sur un sol gris. Heat 0..1. */
	BESTSLAYER_API void ChainHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const FVector& From, const FVector& To, float SagCm, float TimeS, float Heat, float EnergyRef, bool bCalm = false);
	/** Tête de la chaîne : fer chauffé à blanc sur ses arêtes, halo rouge. Dir nul : masse à pointes, sinon crochet. */
	/** La même arête le long d'une chaîne déjà posée (celle du modèle). */
	BESTSLAYER_API void PathHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const TArray<FVector>& Path, float TimeS, float Heat, float EnergyRef, bool bCalm = false);
	/** Arête chaude d'un crochet : une ligne brisée, la plus vive à son premier point (la pointe). */
	BESTSLAYER_API void EdgeHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const TArray<FVector>& Edge, float WideCm, float Heat, float EnergyRef);
	BESTSLAYER_API void HeadHeat(FBSVfxMesh& Glow, const FBSAaaView& View, const FVector& At, const FVector& Dir, float SizeCm, float SpinDeg, float Heat, float EnergyRef);
	/** Couleur des coups d'objet : acier gris, à peine vert, loin des quatre héros et de la foudre. */
	inline FLinearColor ItemSteel() { return FLinearColor(0.55f, 0.62f, 0.60f); }
	/** Crochet à trois dents au bout de la chaîne, tourné vers Dir. */
	BESTSLAYER_API void Hook(FBSVfxMesh& Solid, const FVector& At, const FVector& Dir, float SizeCm);
	/** Masse du moulinet au bout de la chaîne. */
	BESTSLAYER_API void Weight(FBSVfxMesh& Solid, const FVector& At, float SizeCm, float SpinDeg);

	// --- Grand Recycleur ---
	/** Ferraille détruite : tôles, boulons, étincelles et poussière à la place du modèle, qui disparaît au même instant. */
	BESTSLAYER_API void ScrapBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float SizeCm);
	/** Aimant : lignes de force courbes, de chaque cube vers le noyau : copeaux d'acier opaques (Solid), dont la tranche rougeoie en arrivant (Glow). */
	BESTSLAYER_API void MagnetLines(FBSVfxMesh& Glow, FBSVfxMesh& Solid, const FBSAaaView& View, const FVector& Core, const FVector& Cube, float TimeS, float EnergyRef);
	/** Fonte : le noyau crache des braises et de la fumée. À appeler toutes les EveryS. */
	BESTSLAYER_API void MeltHeat(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Core, const FVector& Facing, float BodyCm);
	/** Évacuation après la Fonte : jets de vapeur sur les côtés, braises au cœur ouvert (fenêtre de punition). */
	BESTSLAYER_API void VentSteam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Core, const FVector& Facing, float BodyCm);
	/** Cœur à nu : lueur qui bat, dressée face à la caméra (couche Glow). K : force 0 à 1. */
	BESTSLAYER_API void OpenCore(FBSVfxMesh& Glow, const FBSVfxConfig& Cfg, const FBSAaaView& View, const FVector& Core, float ClockS, float K, bool bCalm = false);

	// --- Lame du héros ---
	/** Coup d'épée : lame de lumière à tête nette et queue déchirée, au rayon exact qui touche. Side +1 / -1 : sens du coup ; Weight : ampleur (largeur et durée). */
	BESTSLAYER_API void SwordArc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir, float ReachCm, float HalfDeg, float Side, float TiltDeg, bool bFinisher, const FLinearColor& Color, float Weight = 1.f, float CarryCm = 0.f, float CarryS = 0.2f);

	// --- Ennemis ---
	/** Ce dont un corps est fait : sa réponse au coup change de forme, pas seulement de couleur. */
	enum class EMatter : uint8 { Flesh, Metal, Stone };
	/** Lumière d'un corps qui se défait : celle de sa matière, à peine teintée par le héros qui l'a tué. */
	BESTSLAYER_API FLinearColor DeathTone(EMatter Matter, const FLinearColor& Hero, const FBSVfxRemains* Of = nullptr);
	/** Matière d\'un ennemi ou d\'un boss, d\'après son identifiant. */
	BESTSLAYER_API EMatter MatterOf(const FString& Id);
	/** Limaille d'un coup ou d'une mort sur du métal : blanc chaud, teinté par le héros. Jamais l'orange, réservé au feu. */
	BESTSLAYER_API FLinearColor Filings(const FLinearColor& Hero);
	/** Poids du coup : longueur de l'entaille, quantité de matière. */
	enum class EWeight : uint8 { Light, Heavy, Crit, Finisher };
	/**
	 * Coup porté : entaille à la taille du coup, puis gerbe de limaille (métal), giclée sombre (chair) ou blocs et poussière (pierre).
	 * La fin de combo a sa propre forme : un grand croissant qui traverse la cible, et sa matière projetée derrière elle.
	 * Role (FBSVfxHitRoles) : Echo ne laisse qu'un trait bref, Mute que les morceaux du corps.
	 */
	BESTSLAYER_API void Struck(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, EMatter Matter, EWeight Weight, const FVector& At, const FVector& Along, const FLinearColor& Color, int32 Serial, bool bCrit = false, const FBSVfxRemains* Of = nullptr, EBSVfxHitRole Role = EBSVfxHitRole::Full);
	/** Corps en volume d'un coup élémentaire (la planche animée n'en est que la lueur) : feu en langues, foudre en traits brisés, Faille en cristaux. */
	BESTSLAYER_API void ElementHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Element, const FVector& At, const FVector& Along, const FLinearColor& Color, int32 Serial);
	/** Mort : le corps se défait selon sa matière, son énergie remonte. SizeM : hauteur du corps. Wide : ampleur propre à une Élite. */
	BESTSLAYER_API void Death(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, EMatter Matter, const FVector& At, float SizeM, const FLinearColor& Color, int32 Serial, const FVector& Push = FVector::ZeroVector, float Wide = 1.f, const FBSVfxRemains* Of = nullptr);
	/** Choc d'un ennemi projeté contre le décor (feedback.json > wall_slam). Normal sort du mur ; SpeedMS = vitesse du recul. */
	BESTSLAYER_API void WallSlam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Slam, const FVector& Point, const FVector& Normal, float FloorZ, float SpeedMS);
	/** Étoiles d'un ennemi sonné, en couronne penchée au-dessus de lui (couche Glow). */
	BESTSLAYER_API void StunStars(FBSVfxMesh& Glow, const FBSVfxSheet& Slam, const FBSAaaView& View, const FVector& Above, float TimeS, float EnergyRef, float Energy);
	/** Coup paré par le bouclier du Tank : étincelles franches et éclat froid, sans la gerbe d'un coup qui porte. */
	BESTSLAYER_API void ShieldBlock(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& ToHero);

	// --- Héros ---
	/** Clé de feedback.json et couleur propre à chaque héros. */
	BESTSLAYER_API FString HeroColorKey(const FString& HeroId);
	/** Type de dégâts propre à un héros (feedback.json > impact.hero_own_type), vide s'il n'en a pas. */
	BESTSLAYER_API FString OwnType(const FBSFlatJson& Feedback, const FString& HeroId);
	BESTSLAYER_API FLinearColor HeroColor(const FBSFlatJson& Feedback, const FString& HeroId, const FLinearColor& Fallback);
	/** Esquive au dernier moment : deux gerbes dorées en travers de la course, jamais un cercle au sol. */
	BESTSLAYER_API void ReadDodge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Along);

	/**
	 * Frappe au rebond : le métal chauffe au bout de la lame. Heat (0 à 1) = chaleur de l'arme ; bTemper = la Trempe, qui
	 * vide tout d'un coup. Étincelles à la couleur du héros, blanches au cœur : ni l'or des esquives, ni l'orange du feu.
	 */
	BESTSLAYER_API void Rebound(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Along, const FLinearColor& Color, float Heat, bool bTemper);
	/** Arme à chaleur pleine, une bouffée à la fois (toutes les HotWeaponEveryS) : le métal sème ses gouttes, la Trempe est prête. */
	constexpr float HotWeaponEveryS = 0.07f;
	BESTSLAYER_API void HotWeapon(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Travel, const FLinearColor& Color, int32 Serial);
	/** Chaleur perdue : un filet de vapeur grise et trois éclats ternes qui tombent. Aucune lumière : l'arme s'éteint. */
	BESTSLAYER_API void CoolWeapon(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At);
	/** Attaque de dash essoufflée : traînée de poussière grise derrière le héros, sans étincelle ni lumière. */
	BESTSLAYER_API void TiredRush(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Waist, const FVector& Along);
	/** L'attaque de dash est de nouveau entière : un seul trait de lumière remonte l'arme, à la couleur du héros. */
	BESTSLAYER_API void RushReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Along, const FLinearColor& Color);

	// --- Objets ---
	/** Objet ramassé : colonne à la couleur de la rareté, braises et lumière (loot_items.json > pickup_fx). */
	BESTSLAYER_API void ItemPickup(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color, float PillarM, float Seconds, int32 Embers, float LightEnergy, float LightRangeCm, float WidthCm);
	/** Niveau gagné : colonne cyan derrière et autour du héros, langues d'air au ras du sol (`hero_progress.gd > add_xp`). Camera : aucun jet entre elle et lui. */
	BESTSLAYER_API void LevelUp(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FBSAaaLevelUpLook& Look, const FVector& Camera);
}
