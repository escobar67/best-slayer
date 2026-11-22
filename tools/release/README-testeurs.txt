BEST SLAYER — ALPHA TESTEURS
Version : {VERSION}
==========================================

Merci de tester Best Slayer ! Ce jeu est en alpha : attendez-vous à des bugs.

1. LANCER LE JEU
   - Décompressez le zip dans un dossier (clic droit > « Extraire tout »).
   - Double-cliquez sur BestSlayer.exe. Le jeu démarre en plein écran.
   - F11 ou Alt+Entrée : basculer plein écran / fenêtre.

2. AVERTISSEMENT WINDOWS (SmartScreen)
   Le jeu n'est pas encore signé : Windows peut afficher « Windows a protégé votre ordinateur ».
   - Cliquez sur « Informations complémentaires »,
   - puis sur « Exécuter quand même ».
   Cela n'arrive qu'au premier lancement.

3. JOUER EN COOP EN LIGNE (2 à 4 joueurs)
   Tout le monde doit avoir EXACTEMENT la même version : {VERSION}
   (en bas à gauche de l'écran titre). Sinon le jeu refuse la connexion.

   L'HÔTE (une seule personne) :
   1. Accueil > « Héberger une coop (en ligne) ».
   2. Fenêtre « Pare-feu Windows » au premier essai : cochez « Réseaux privés »
      ET « Réseaux publics », puis « Autoriser l'accès ».
   3. Le salon affiche « À donner à tes amis : ... » : envoyez une de ces adresses
      (port UDP {PORT}).
   4. Choisissez votre héros, le mode et la difficulté. Quand tout le monde est
      « prêt », cliquez sur « Lancer la partie ».

   LES AMIS :
   1. Accueil > « Rejoindre une coop... ».
   2. Tapez l'adresse reçue (ex. 192.168.1.20 ou 100.101.102.103), puis « Se connecter ».
      Si Windows affiche la fenêtre du pare-feu : même réponse que l'hôte.
   3. Choisissez votre héros, puis « Je suis prêt ».

   ÇA NE SE CONNECTE PAS ?
   1. Même maison : prenez l'adresse qui commence par 192.168. ou 10.
   2. Par Internet : l'hôte doit lire « Port ouvert sur ta box (UPnP) » dans le salon.
      Sinon, activez l'UPnP dans les réglages de sa box (ou ouvrez le port UDP {PORT}
      vers son PC), puis relancez le salon.
   3. Toujours rien, ou message « CGNAT » / « derrière une autre box » : Tailscale (gratuit).
      a. Tous les joueurs : https://tailscale.com/download > Windows, installez, connectez-vous
         (compte Google, Microsoft...).
      b. L'hôte partage son PC avec ses amis depuis https://login.tailscale.com/admin/machines
         (menu « ... » de son PC > « Share... »), et chacun accepte le lien d'invitation.
      c. L'hôte donne son adresse en 100.x (affichée dans Tailscale, et dans le salon
         avec la mention « réseau privé »). Les amis la tapent dans « Rejoindre ».
   4. Pare-feu refusé par erreur : Windows > « Autoriser une application via le Pare-feu
      Windows » > Best Slayer : cochez Privé et Public.
   5. Message « Refusé : ... différente » : quelqu'un n'a pas la même version.
      Retéléchargez le zip.

4. PENDANT LA PARTIE
   - Échap ouvre le menu : Reprendre, Retour à l'accueil, Options, Quitter le jeu.
   - Les touches se règlent dans Options.
   - En coop, F3 affiche le ping et la qualité de la connexion.
   - En coop, chaque héros est cerné de la couleur de son joueur : J1 blanc, J2 vert menthe,
     J3 gris-bleu, J4 corail. Le même code couleur est utilisé pour les noms et les portraits.
   - Invité dont le jeu a planté ou s'est figé : relancez-le et rejoignez la MÊME adresse dans
     la minute. Vous reprenez votre place, avec votre héros et vos objets. Si le message
     « Ta place t'attend encore » s'affiche, attendez quelques secondes et réessayez.
     Quitter par le menu ou par la croix de la fenêtre, c'est quitter la partie.
   - En coop, la pause entre deux vagues dure au moins 12 s. Tant qu'un joueur a sa forge (F),
     l'étal du marchand ou une offre (C) ouverte, la vague suivante l'attend, 45 s au plus ; le haut de l'écran
     dit « on attend J2 ». Le jeu ne se met jamais en pause à plusieurs.
   - Fin de partie à plusieurs : « Rejouer ensemble » vous ramène tous au salon, sans
     reconnecter. Changez de héros si vous voulez, mettez-vous « prêt », et l'hôte relance.
     « Quitter vers le hub » quitte le salon (si c'est l'hôte, le salon se ferme pour tous).
   - Build de test : si un fichier musique-test.mp3 est à côté de BestSlayer.exe, il remplace
     la musique du jeu. Gardez-le avec l'exe ; ne le partagez pas en dehors des testeurs.

5. SIGNALER UN BUG
   - Bouton « Signaler un bug » sur l'écran titre ou dans le menu Échap : il ouvre le formulaire
     dans votre navigateur, avec la version du jeu déjà remplie.
   - Si le bouton n'apparaît pas, envoyez le bug directement à Juan David.
   - Dites ce que vous faisiez, ce qui s'est passé, et joignez une capture si possible
     (touche Impr. écran ou Windows+Maj+S).
   - En coop : dites si vous étiez hôte ou invité, et le ping lu avec F3. Joignez le dernier
     fichier net_... du dossier %APPDATA%\Godot\app_userdata\BestSlayer\logs
     (à coller dans la barre d'adresse de l'Explorateur).
   - Indiquez toujours le numéro de version (en bas à gauche de l'écran titre) : {VERSION}

Bonne chasse !
