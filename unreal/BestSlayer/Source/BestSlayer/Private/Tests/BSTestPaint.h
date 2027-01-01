#pragma once

// Mesures des tests qui dessinent sans écran sur le PC : polices et images du jeu, lues dans leurs fichiers. Le cloud a les mêmes
// chiffres dans ses fixtures ; BS_COMME_PC=1 bash run.sh … lui fait prendre ce chemin-ci, pour voir ici ce que le PC verra.

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"

#ifdef BS_CLOUD_TESTS
#include <cstdio>
#include <cstdlib>
#include <string>
#else
#include "Data/BSGamePaths.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#endif

namespace BSTestPaint
{
	/** Fichier entier, vide s'il manque. */
	inline TArray<uint8> FontBytes(const TCHAR* Name)
	{
		TArray<uint8> Out;
#ifdef BS_CLOUD_TESTS
		const char* Repo = std::getenv("BS_REPO");
		if (FILE* F = std::fopen((std::string(Repo ? Repo : ".") + "/unreal/BestSlayer/Fonts/" + Name + ".ttf").c_str(), "rb"))
		{
			for (int C = std::fgetc(F); C != EOF; C = std::fgetc(F)) { Out.Add(static_cast<uint8>(C)); }
			std::fclose(F);
		}
#else
		const FString Path = BSGamePaths::Project(TEXT("Fonts")) / FString(Name) + TEXT(".ttf");
		if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Out, *Path)) { Out.Reset(); }
#endif
		return Out;
	}

	inline constexpr int32 LastLetter = 0x26FF;

	/** Chasse de chaque lettre (millièmes de cadratin), lue dans la police du jeu : tables cmap 4 et hmtx. */
	inline TArray<int32> ReadAdvances(const TArray<uint8>& B)
	{
		TArray<int32> Out;
		const auto Two = [&B](int32 At) { return At >= 0 && At + 1 < B.Num() ? (static_cast<int32>(B[At]) << 8) | static_cast<int32>(B[At + 1]) : 0; };
		const auto Four = [&Two](int32 At) { return static_cast<int32>((static_cast<uint32>(Two(At)) << 16) | static_cast<uint32>(Two(At + 2))); };
		const auto Table = [&](char C0, char C1, char C2, char C3)
		{
			for (int32 I = 0; I < Two(4); ++I)
			{
				const int32 At = 12 + 16 * I;
				if (Two(At) == ((C0 << 8) | C1) && Two(At + 2) == ((C2 << 8) | C3)) { return Four(At + 8); }
			}
			return 0;
		};
		const int32 Em = Two(Table('h', 'e', 'a', 'd') + 18), Wide = Two(Table('h', 'h', 'e', 'a') + 34), Hmtx = Table('h', 'm', 't', 'x'), Cmap = Table('c', 'm', 'a', 'p');
		if (Em <= 0 || Wide <= 0 || Hmtx == 0 || Cmap == 0) { return Out; }
		for (int32 I = 0; I <= LastLetter; ++I) { Out.Add(600); }
		for (int32 I = 0; I < Two(Cmap + 2); ++I)
		{
			const int32 Sub = Cmap + Four(Cmap + 8 + 8 * I);
			if (Two(Sub) != 4) { continue; }
			const int32 N = Two(Sub + 6) / 2;
			for (int32 S = 0; S < N; ++S)
			{
				const int32 End = Two(Sub + 14 + 2 * S), Start = Two(Sub + 16 + 2 * N + 2 * S), Delta = Two(Sub + 16 + 4 * N + 2 * S);
				const int32 Slot = Sub + 16 + 6 * N + 2 * S, Range = Two(Slot);
				for (int32 Ch = Start; Ch <= FMath::Min(End, LastLetter); ++Ch)
				{
					int32 Glyph = Range == 0 ? (Ch + Delta) & 0xFFFF : Two(Slot + Range + 2 * (Ch - Start));
					if (Range != 0 && Glyph != 0) { Glyph = (Glyph + Delta) & 0xFFFF; }
					if (Glyph != 0) { Out[Ch] = Two(Hmtx + 4 * FMath::Min(Glyph, Wide - 1)) * 1000 / Em; }
				}
			}
		}
		return Out;
	}

	/** Largeur d'un texte dans la police du jeu, comme au cloud (BSMenuFixture::Advances) ; 600 pour une lettre absente. */
	inline float TextWidth(const FString& Text, const FBSMenuTextStyle& Style)
	{
		static TArray<int32> Fonts[4];
		const int32 Font = FMath::Clamp(static_cast<int32>(Style.Font), 0, 3);
		if (Fonts[Font].Num() == 0)
		{
			const TCHAR* const Names[] = {TEXT("Cormorant-SemiBold"), TEXT("SourceSans3-Body"), TEXT("SourceSans3-SemiBold"), TEXT("SourceSans3-Bold")};
			Fonts[Font] = ReadAdvances(FontBytes(Names[Font]));
			if (Fonts[Font].Num() == 0) { Fonts[Font].Add(450); } // police illisible : largeurs fausses, et les tests le diront
		}
		float Sum = 0.f;
		const auto Letter = [&](int32 Ch)
		{
			Sum += (Fonts[Font].IsValidIndex(Ch) ? static_cast<float>(Fonts[Font][Ch]) : 600.f) + Style.Tracking;
		};
#ifdef BS_CLOUD_TESTS
		for (const char* P = *Text; *P != 0;)
		{
			int32 Ch = static_cast<unsigned char>(*P++);
			const int32 Extra = Ch >= 0xF0 ? 3 : (Ch >= 0xE0 ? 2 : (Ch >= 0xC0 ? 1 : 0));
			Ch = Extra == 3 ? (Ch & 7) : (Extra == 2 ? (Ch & 15) : (Extra == 1 ? (Ch & 31) : Ch));
			for (int32 I = 0; I < Extra && *P != 0; ++I) { Ch = (Ch << 6) | (static_cast<unsigned char>(*P++) & 63); }
			Letter(Ch);
		}
#else
		for (int32 I = 0; I < Text.Len(); ++I) { Letter(static_cast<int32>(Text[I])); }
#endif
		return Sum * Style.Px / 1000.f;
	}

#ifndef BS_CLOUD_TESTS
	/** Largeur et hauteur d'une image PNG ou JPEG d'assets/ui ; zéro si elle manque. Gardées : les écrans les redemandent. */
	inline FBSMenuPoint ImageSize(const FString& Path)
	{
		static TMap<FString, FBSMenuPoint> Known;
		if (const FBSMenuPoint* Seen = Known.Find(Path)) { return *Seen; }
		FBSMenuPoint Out;
		TArray<uint8> B;
		const FString File = BSGamePaths::Asset(FString(TEXT("ui")) / Path);
		if (!Path.IsEmpty() && FPaths::FileExists(File) && FFileHelper::LoadFileToArray(B, *File) && B.Num() > 24)
		{
			const auto Two = [&B](int32 At) { return static_cast<float>((static_cast<int32>(B[At]) << 8) | static_cast<int32>(B[At + 1])); };
			if (B[0] == 0x89 && B[1] == 0x50)
			{
				Out = FBSMenuPoint{Two(18), Two(22)};
			}
			for (int32 I = 2; B[0] == 0xFF && B[1] == 0xD8 && I + 9 < B.Num();)
			{
				const uint8 Mark = B[I + 1];
				if (Mark >= 0xC0 && Mark <= 0xCF && Mark != 0xC4 && Mark != 0xC8 && Mark != 0xCC)
				{
					Out = FBSMenuPoint{Two(I + 7), Two(I + 5)};
					break;
				}
				I += 2 + static_cast<int32>(Two(I + 2));
			}
		}
		Known.Add(Path, Out);
		return Out;
	}
#endif
}
