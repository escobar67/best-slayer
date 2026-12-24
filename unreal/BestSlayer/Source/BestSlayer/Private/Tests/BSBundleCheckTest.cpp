// Contrôle du jeu empaqueté au lancement (Data/BSBundleCheck). Cloud : unreal/tools/cloud-tests/run.sh livrable.

#include "BSTestMacros.h"
#include "Data/BSBundleCheck.h"

namespace BSBundleCheckTestKit
{
	FBSBundleItem File(const TCHAR* Path, int64 Bytes, int64 Found, bool bVital)
	{
		FBSBundleItem I;
		I.Path = Path;
		I.Bytes = Bytes;
		I.FoundBytes = Found;
		I.bFound = Found >= 0;
		I.bVital = bVital;
		return I;
	}
}

BS_TEST(FBSBundleWholeTest, "BestSlayer.Livrable.Bundle.Whole")
{
	using namespace BSBundleCheckTestKit;
	FBSBundleItem Map;
	Map.Path = TEXT("/Game/BestSlayer/Maps/L_Fonderie");
	Map.bVital = true;
	Map.bFound = true;
	const FBSBundleReport R = FBSBundleReport::Judge({File(TEXT("assets/data/hud.json"), 12, 12, true), Map}, true);
	BS_TRUE("tout est là : le jeu s'ouvre sans rien dire", R.Verdict == EBSBundleVerdict::Whole && R.PlayerText(FString()).IsEmpty());
	BS_EQ("deux pièces relues", R.Checked, 2);
	BS_PASS;
}

BS_TEST(FBSBundleBrokenTest, "BestSlayer.Livrable.Bundle.Broken")
{
	using namespace BSBundleCheckTestKit;
	const FBSBundleReport Empty = FBSBundleReport::Judge({}, false);
	BS_TRUE("sans dossier embarqué, le jeu ne s'ouvre pas muet", Empty.Verdict == EBSBundleVerdict::Broken);
	BS_TRUE("le joueur sait quoi faire", Empty.PlayerText(FString()).Contains(TEXT("Décompresse")));

	const FBSBundleReport R = FBSBundleReport::Judge({
		File(TEXT("assets/ui/v3/slot.png"), 40, -1, false),
		File(TEXT("assets/data/bosses.json"), 900, 412, true)}, true);
	BS_TRUE("un fichier vital tronqué vaut un fichier absent", R.Verdict == EBSBundleVerdict::Broken);
	BS_EQ("un seul vital", R.VitalMissing, 1);
	BS_TRUE("les vitaux d'abord, l'abîmé est dit", R.Missing.Num() == 2 && R.Missing[0] == TEXT("assets/data/bosses.json (abîmé)"));
	BS_PASS;
}

BS_TEST(FBSBundlePoorerTest, "BestSlayer.Livrable.Bundle.Poorer")
{
	using namespace BSBundleCheckTestKit;
	TArray<FBSBundleItem> Items;
	for (int32 I = 0; I < 30; ++I) { Items.Add(File(*(FString(TEXT("assets/ui/image_")) + FString::FromInt(I)), 10, -1, false)); }
	const FBSBundleReport R = FBSBundleReport::Judge(Items, true);
	const FString Text = R.PlayerText(TEXT("C:/x/embarque.json"));
	BS_TRUE("sans images, la partie reste possible", R.Verdict == EBSBundleVerdict::Poorer && Text.Contains(TEXT("Tu peux jouer")));
	BS_TRUE("la liste reste lisible", Text.Contains(TEXT("et 18 autres")) && Text.Contains(TEXT("C:/x/embarque.json")));
	BS_PASS;
}
