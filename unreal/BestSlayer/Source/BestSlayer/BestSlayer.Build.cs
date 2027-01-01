using UnrealBuildTool;

public class BestSlayer : ModuleRules
{
	public BestSlayer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"Json", "JsonUtilities",
			// Presse-papiers : copier la graine d'une partie
			"ApplicationCore",
			// HUD de combat et écran des cartes (UI/, dessinés en C++ dans NativePaint)
			"UMG", "Slate", "SlateCore",
			// Emblèmes réduits au chargement (FImage::ResizeTo)
			"ImageCore",
			// Liste des assets importés, pour le préchargement d'une partie (Loading/)
			"AssetRegistry"
		});

		// Réseau (Net/) : prise UDP et adresses
		PublicDependencyModuleNames.AddRange(new string[] { "Sockets", "Networking" });

		// Écran de chargement animé pendant l'ouverture d'une carte (UI/Menus/BSMenuTransit)
		PrivateDependencyModuleNames.Add("MoviePlayer");

		// Carte graphique du joueur : a-t-elle des rayons matériels ? (Core/BSSettingsSubsystem)
		PrivateDependencyModuleNames.Add("RHI");

		// Presse-papiers : adresse du salon à copier ou à coller (UI/Menus/BSMenuSubsystem, BSMenuWidget)
		PrivateDependencyModuleNames.Add("ApplicationCore");

		// Arène (La Fonderie) : maillages procéduraux, navigation, IA de la scène de validation
		PublicDependencyModuleNames.AddRange(new string[] { "ProceduralMeshComponent", "NavigationSystem", "AIModule" });

		// Décor des arènes en maillages Nanite, fabriqués dans l'éditeur (Arena/BSDecorNanite)
		PrivateDependencyModuleNames.AddRange(new string[] { "MeshDescription", "StaticMeshDescription" });

		// Son : compresseur et limiteur de sortie (Audio/BSAudioSubsystem, submix maître)
		PrivateDependencyModuleNames.AddRange(new string[] { "AudioMixer", "SignalProcessing" });
	}
}
