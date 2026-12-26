#include "Data/BSBundleCheck.h"
#include "Core/BSLangue.h"

FBSBundleReport FBSBundleReport::Judge(const TArray<FBSBundleItem>& Items, bool bManifestRead)
{
	FBSBundleReport Out;
	if (!bManifestRead || Items.Num() == 0)
	{
		Out.Verdict = EBSBundleVerdict::Broken;
		Out.VitalMissing = 1;
		Out.Missing.Add(FString(TEXT("Content/Embarque")));
		return Out;
	}
	TArray<FString> Comfort;
	for (const FBSBundleItem& Item : Items)
	{
		++Out.Checked;
		const bool bWhole = Item.bFound && (Item.Bytes < 0 || Item.FoundBytes == Item.Bytes);
		if (bWhole) { continue; }
		const FString Line = Item.Path + (Item.bFound ? FString(TEXT(" ")) + BS_TR("(abîmé)") : FString());
		if (Item.bVital) { ++Out.VitalMissing; Out.Missing.Add(Line); }
		else { Comfort.Add(Line); }
	}
	for (const FString& Line : Comfort) { Out.Missing.Add(Line); }
	Out.Verdict = Out.VitalMissing > 0 ? EBSBundleVerdict::Broken : Out.Missing.Num() > 0 ? EBSBundleVerdict::Poorer : EBSBundleVerdict::Whole;
	return Out;
}

FString FBSBundleReport::PlayerText(const FString& ReportFile, int32 MaxLines) const
{
	if (Verdict == EBSBundleVerdict::Whole) { return FString(); }
	FString Text = Verdict == EBSBundleVerdict::Broken
		? BS_TR("Best Slayer ne peut pas commencer : des fichiers du jeu manquent.\n\nDécompresse de nouveau l'archive entière dans un dossier vide, puis relance. Si ton antivirus a mis un fichier de côté, rends-le au jeu.")
		: BS_TR("Il manque des sons ou des images à Best Slayer.\n\nTu peux jouer, mais tu n'entendras ou ne verras pas tout. Pour réparer : décompresse de nouveau l'archive entière.");
	Text += FString(TEXT("\n\n")) + BS_TR("Manquant :");
	const int32 Shown = FMath::Min(MaxLines, Missing.Num());
	for (int32 I = 0; I < Shown; ++I) { Text += FString(TEXT("\n- ")) + Missing[I]; }
	if (Missing.Num() > Shown) { Text += FString(TEXT("\n")) + BS_COUNT(Missing.Num() - Shown, "… et %d autre", "… et %d autres"); }
	if (!ReportFile.IsEmpty()) { Text += FString(TEXT("\n\n")) + BS_SAY("Liste complète : %s", ReportFile); }
	return Text;
}
