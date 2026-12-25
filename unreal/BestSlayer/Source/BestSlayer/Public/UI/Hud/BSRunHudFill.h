#pragma once

#include "CoreMinimal.h"
#include "Items/BSTransformations.h"
#include "Items/BSWeaponForge.h"
#include "Progression/BSRunProgression.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Hud/BSRunHudSheet.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Hud/BSRunOfferBoard.h"
#include "UI/Menus/BSMenuPause.h"

/** Passage de la progression d'une partie (FBSRunProgression) aux vues du HUD, des cartes et de la fiche. Sans moteur. */
namespace BSRunHudFill
{
	/** « #ffc93c » → couleur ; illisible : ivoire. */
	BESTSLAYER_API FBSMenuColor Hex(const FString& Text);
	BESTSLAYER_API FBSRunHudItem Item(const FBSItemDef& Def, int32 Count, const FBSFlatJson& CardArt);
	/** Objets regroupés par exemplaires : du plus rare au plus courant, puis les plus nombreux, puis par nom. */
	BESTSLAYER_API TArray<FBSRunHudItem> Items(const TArray<FBSItemDef>& Picked, const FBSFlatJson& CardArt);
	/** Ce que la forge a changé dans la vue : objets brûlés, dettes signées et restantes. */
	BESTSLAYER_API void MarkForge(FBSRunHudView& View, const FBSForgeSnapshot& Forge);
	/** Cartes prises, par exemplaires, pour la pause et l'écran de fin ; SignOf : change dès que la liste change. */
	BESTSLAYER_API TArray<FBSMenuPicked> Cards(const TArray<FBSItemDef>& Picked, const FBSFlatJson& CardArt);
	BESTSLAYER_API uint32 SignOf(const TArray<FBSItemDef>& Picked);
	/** Même chose dans le menu pause : cartes brûlées. */
	BESTSLAYER_API void MarkPause(FBSMenuRun& Out, const FBSForgeSnapshot& Forge);
	/** Always : ressources montrées même à zéro ; bAll : toutes (fiche). */
	BESTSLAYER_API TArray<FBSRunHudResource> Resources(const FBSWallet& Wallet, const FBSWalletConfig& Config, const TArray<FString>& Always, bool bAll);
	/** Transformations réellement posées sur le héros (source « transfo:<id> » dans ses stats). */
	BESTSLAYER_API TArray<FBSRunHudMutator> Gained(const FBSHeroStats& Stats, const FBSFlatJson& StatsJson, const FBSTransformations& Forms);
	/** Mutations, braises et dettes, à la suite des transformations. */
	BESTSLAYER_API void AddForge(TArray<FBSRunHudMutator>& Out, const TArray<FBSForgeNote>& Notes);
	BESTSLAYER_API TArray<FBSRunHudMutator> Active(const FBSMutatorSet& Mutators, const FBSFlatJson& CardArt);
	/** Vrai quand la liste des mutateurs n'est plus celle de Seen, qui prend alors la nouvelle. */
	BESTSLAYER_API bool RulesMoved(const FBSMutatorSet& Mutators, TArray<FString>& Seen);
	/** Pause : les trois stats mises en avant, écrites comme dans la fiche, puis transformations et mutateurs. */
	BESTSLAYER_API void Pause(FBSMenuRun& Out, const TArray<FBSRunHudStatRow>& Rows, const TArray<FBSRunHudMutator>& Forms, const TArray<FBSRunHudMutator>& Mutators);
	/** Aide des touches : gestes et touches du tutoriel (tutorial.json > keys) ; KeysOf donne les touches réglées d'une liste d'actions. */
	BESTSLAYER_API TArray<FBSRunHudKeyRow> KeyRows(const FBSFlatJson& Tutorial, const FBSMenuTexts& Texts, const TFunction<TArray<FString>(const TArray<FString>&)>& KeysOf);
	/** Noms des sources de bonus d'un joueur. */
	BESTSLAYER_API TArray<FBSRunHudSource> Sources(const TArray<FBSItemDef>& Picked, const FBSMutatorSet& Mutators, const FBSTransformations& Forms);
	/** Ce que la partie ajoute à une carte. Stats nul : pas de valeurs avant et après. */
	BESTSLAYER_API FBSRunOfferExtra Extra(const FBSPlayerProgress& Player, const FBSItemDef& Def, const FBSFlatJson& CardArt, const FBSRunHudStatBook& Book,
		const FBSFlatJson& StatsJson, const FBSTransformations& Forms, const FBSHeroStats* Stats);
}
