#pragma once

#include "CoreMinimal.h"

/**
 * Octets du protocole réseau de Best Slayer (portage de src/net) : lecture et écriture petit-boutistes, bornées.
 * Le protocole garde les mètres et le repère de Godot (Y vers le haut) : un paquet produit ici est identique, octet pour
 * octet, à celui du jeu Godot (test BestSlayer.Net.GodotGolden). Le passage au repère d'Unreal (centimètres, Z vers le
 * haut) ne se fait qu'à la frontière du moteur (BSNetSpace.h).
 */
namespace BSNetWire
{
	constexpr double TwoPi = 6.283185307179586;
	constexpr double OnePi = 3.141592653589793;

	/** Arrondi de Godot (`roundi`) : à l'entier le plus proche, la moitié s'éloigne de zéro. */
	BESTSLAYER_API int32 RoundAway(double V);
	/** Reste toujours positif (`fposmod`). */
	BESTSLAYER_API double PosMod(double V, double M);
	/** Angle ramené dans [−π, π[ (`wrapf`). */
	BESTSLAYER_API double WrapPi(double Yaw);
	/** Vrai si V n'est ni infini ni NaN. */
	BESTSLAYER_API bool Finite(double V);
	/** Vrai si les trois composantes sont finies. */
	BESTSLAYER_API bool FiniteVec(const FVector& V);
	/** V de [Lo, Hi] sur 16 bits (borné hors plage ; non fini : Lo). */
	BESTSLAYER_API int32 Q16(double V, double Lo, double Hi);
	BESTSLAYER_API double DQ16(int32 Q, double Lo, double Hi);
	/** Part de 0 à 1 sur 8 bits. */
	BESTSLAYER_API int32 Q8(double Ratio);
	/** Interpolation d'angle par le plus court chemin (`lerp_angle`). */
	BESTSLAYER_API double LerpAngle(double A, double B, double W);
}

/** Écrit des octets petit-boutistes dans un tableau. */
class BESTSLAYER_API FBSNetWriter
{
public:
	TArray<uint8> Bytes;

	void U8(int32 V) { Bytes.Add(static_cast<uint8>(V & 0xFF)); }
	void U16(int32 V);
	void U32(uint32 V);
	void I32(int32 V) { U32(static_cast<uint32>(V)); }
	/** Réel sur 32 bits ; une valeur non finie est écrite 0. */
	void F32(double V);
	void Bool(bool V) { U8(V ? 1 : 0); }
	/** Position ou vecteur : trois réels 32 bits. */
	void Vec(const FVector& V);
	/** Position quantifiée : trois u16 dans [Lo, Hi]. */
	void VecQ(const FVector& V, const FVector& Lo, const FVector& Hi);
	/** Texte : longueur u8 puis un u16 par caractère (coupé à 255). */
	void Text(const FString& V);
	/** Bloc d'octets : longueur u16 puis les octets. */
	void Blob(const TArray<uint8>& V);
	/** Octets bruts, sans longueur. */
	void Raw(const TArray<uint8>& V);
};

/**
 * Lit des octets venus du réseau. Aucune lecture ne dépasse : après la première lecture hors bornes, bBad reste vrai et
 * tout vaut zéro. Un message n'est appliqué que si Done() est vrai à la fin.
 */
class BESTSLAYER_API FBSNetReader
{
public:
	explicit FBSNetReader(const TArray<uint8>& InBytes) : Source(InBytes) {}

	int32 U8();
	int32 U16();
	uint32 U32();
	int32 I32() { return static_cast<int32>(U32()); }
	/** Réel 32 bits ; une valeur non finie rend le message invalide. */
	float F32();
	/** Booléen strict : toute autre valeur que 0 ou 1 rend le message invalide. */
	bool Bool();
	FVector Vec();
	FVector VecQ(const FVector& Lo, const FVector& Hi);
	/** Texte d'au plus MaxLen caractères (au-delà : message invalide). */
	FString Text(int32 MaxLen);
	/** Bloc d'au plus MaxLen octets (au-delà : message invalide). */
	TArray<uint8> Blob(int32 MaxLen);

	int32 Left() const { return Source.Num() - At; }
	/** Déclare le message invalide (valeur hors bornes vue par l'appelant). */
	void Fail() { bBad = true; }
	bool Ok() const { return !bBad; }
	/** Tout lu, sans faute ni octet en trop. */
	bool Done() const { return !bBad && At == Source.Num(); }

private:
	bool Need(int32 Count);

	const TArray<uint8>& Source;
	int32 At = 0;
	bool bBad = false;
};
