#pragma once

#include "CoreMinimal.h"

#include <cmath>

/**
 * Petits calculs communs de Progression/ : ceux qui doivent donner EXACTEMENT le résultat du jeu Godot (double).
 */
namespace BSProgressionNum
{
	/**
	 * Valeur décimale d'un réglage lu par FBSFlatJson. Le lecteur garde un float (0,6f = 0,60000002384…), Godot un
	 * double (0,6) : sans cette correction, ceil(0,6 × 5) donnerait 4 au lieu de 3. Précis à 6 décimales.
	 * Exemple : Exact(0.042f) == 0.042.
	 */
	inline double Exact(float V)
	{
		const double D = static_cast<double>(V);
		return std::fabs(D) < 1.0e9 ? std::round(D * 1.0e6) / 1.0e6 : D;
	}

	/** Arrondi de Godot (`round`, `roundi`) : la moitié s'éloigne de zéro. FMath::RoundToInt fait autrement sur −2,5. */
	inline int32 Round(double V) { return static_cast<int32>(std::round(V)); }
	inline int32 Floor(double V) { return static_cast<int32>(std::floor(V)); }
	inline int32 Ceil(double V) { return static_cast<int32>(std::ceil(V)); }

	/** Ordre des textes de Godot, caractère par caractère. FString::operator< d'Unreal ignore la casse : autre ordre. */
	inline bool Less(const FString& A, const FString& B)
	{
		const int32 N = FMath::Min(A.Len(), B.Len());
		const TCHAR* Pa = *A;
		const TCHAR* Pb = *B;
		for (int32 i = 0; i < N; ++i)
		{
			if (Pa[i] != Pb[i])
			{
				return Pa[i] < Pb[i];
			}
		}
		return A.Len() < B.Len();
	}
}
