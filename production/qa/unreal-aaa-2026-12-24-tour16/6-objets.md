# Comparaison finale F — Objets, cartes, or, XP, forge et progression

## Verdict

Règles et valeurs **fidèles** : les 90 objets, 6 transformations, 4 Éveils et les Uniques sont branchés, avec les données de Godot.
**3 écarts** : P0 = 0, P1 = 0, P2 = 2 (H63, V85), P3 = 1 (U79).
Comparaison par lecture des deux codes, plus les tests cloud (items 24/24, progression 31/31, hub_forge 19/19). Rien n'a été lancé dans Unreal.

## Écarts

- [P2][certain] **H63 — Brèche : relancer pendant la garde ne compte pas comme une compétence lancée** — les objets « à chaque compétence » (Catalyseur, Résonance, Lames en éventail, Égide, Sursaut) partent deux fois dans Godot (garde, puis lancer des remparts), une seule fois dans Unreal. Ces cartes valent donc moitié moins pour une Brèche qui relance.
  Godot : `src/gameplay/player/hero_skill.gd:42-45` (`skill_used` émis aussi sur la relance), `roster_kit.gd:152-153, 258` ; le lancer automatique en fin de garde (`:326`) n'émet rien.
  Unreal : `Private/Items/BSItemFeed.cpp` (compétence détectée par la hausse de la recharge), `Private/Items/BSHeroItemsComponent.cpp:356` (relance notée pour Demain-9 seul), `:364-380` (`HandleBrecheEvent` ignore `SkillThrow`), `Private/Hero/Breche/BSBrecheKit.cpp:1073-1077` (relance sans nouvelle recharge).
  Correction attendue : appeler `NoteSkillRecast` sur la relance **manuelle**. `SkillThrow` part aussi du lancer automatique (`BSBrecheKit.cpp:517`) : il faut distinguer les deux.
  Critère de réussite : avec Résonance, garde + relance = deux ondes ; garde qui expire seule = une onde.

- [P2][certain] **V85 — Montée de niveau sans effet autour du héros** — dans Godot, une onde cyan de 3 m s'ouvre au sol et une colonne de lumière cyan (6 m, 0,6 s) monte du héros. Dans Unreal, on entend le son et la jauge s'anime, rien ne se passe sur le héros.
  Godot : `src/gameplay/player/hero_progress.gd:80-88` (`Fx.ground_hit`, `Fx.pillar`).
  Unreal : `Private/Progression/BSProgressionSubsystem.cpp:204-209` (son seul ; `OnLeveledUp` n'a aucun abonné hors tests).
  Correction attendue : jouer l'onde et la colonne cyan aux pieds du héros à chaque niveau, sauf pendant une reprise (`bQuiet`).
  Critère de réussite : un niveau gagné en combat montre l'onde et la colonne sur le héros, en même temps que le son.

- [P3][certain] **U79 — Réserve d'offres : la récompense de boss ne passe pas toujours en premier** — avec un niveau puis une récompense de boss en réserve, la touche ouvre d'abord le niveau. Dans Godot, la récompense de boss passe devant.
  Godot : `src/ui/levelup_model.gd:56-66`.
  Unreal : `Private/Progression/BSProgressionSubsystem.cpp:809-813, 847-861` (envoi dans l'ordre d'arrivée), `Private/UI/BSOfferScreenWidget.cpp:23-33` (la première reçue s'ouvre aussitôt).
  Correction attendue : à la libération de la réserve, envoyer les offres de boss avant les niveaux.
  Critère de réussite : niveau puis boss en réserve, la touche ouvre la récompense de boss, ensuite le niveau.

## Couverture des fichiers

Chemins Godot sous `src/gameplay/`, Unreal sous `Private/`, sauf mention.

| Fichier Godot | Où en Unreal | État |
|---|---|---|
| items/loot_offer.gd | Progression/BSLootOffer | fidèle (poids, Chance, affinité, carte de kit, pitié, exclusions, repli, familles sans doublon) |
| items/offer_ledger.gd | Progression/BSOfferLedger | fidèle |
| items/reroll_state.gd | Progression/BSRunProgression | fidèle |
| items/item_behaviors.gd | Items/BSItemEffects, BSItemFeed, BSHeroItemsComponent | écart H63 |
| items/enchantments.gd | Items/BSEnchantments | fidèle |
| items/item_budget.gd | Items/BSItemBudget | non vérifié ligne à ligne (tests verts) |
| items/transformations.gd | Items/BSTransformations | fidèle |
| items/unique_generator.gd | Items/BSUniqueGenerator | fidèle |
| economy/drop_tables.gd | Progression/BSDropTables | fidèle |
| economy/loot_pickup.gd | Progression/BSGroundPickup, BSPickupMath | fidèle |
| economy/wallet.gd | Progression/BSWallet | fidèle |
| progression/item_database.gd | Progression/BSItemCatalog, Items/BSItemsData | fidèle |
| progression/xp_distributor.gd, xp_gem.gd, xp_math.gd | Progression/BSXpCurve, BSPickupMath, Match/BSMatchLoot | fidèle |
| stats/* | Progression/BSStatTools, Items/BSItemStatMap, Match/BSMatchPlay | fidèle |
| player/hero_items.gd | Items/BSHeroInventory, BSHeroItemsComponent | fidèle |
| player/hero_progress.gd | Progression/BSProgressionSubsystem | écart V85 |
| player/hero_skill.gd (signal vers les objets) | Items/BSItemFeed | écart H63 |
| player/hero_power.gd | Match/BSMatchPlay | fidèle |
| match/match_server.gd (offres, relances, forge, économie) | Progression/BSProgressionSubsystem, BSRunProgression | fidèle |
| match/run_forge.gd | Items/BSWeaponForge, Hub/BSForgeSession, BSForgeSubsystem | fidèle (coûts, rangs, mutations) |
| event_director / event_rules (marchand, coffre, convoi, autel) | Match/BSMatchEvents, BSMatchDirector | fidèle hors points déjà ouverts (voir plus bas) |
| wave_manager (XP, boss, fin de vague) | Match/BSMatchDirector, BSMatchRun | fidèle hors points déjà ouverts |
| ui/levelup_ui.gd, levelup_model.gd | UI/BSOfferScreenWidget, BSOfferModels | écart U79 |
| ui/wallet_model.gd, wallet_bar.gd | UI/Hud/BSRunHudFill, BSRunHudBoard | règles fidèles, présentation propre à Unreal |
| Méta-progression, Maîtrise | — | non porté voulu (HF-13) |

Points de règle contrôlés et fidèles : tirages et raretés, cumul et plafonds, carte au maximum remplacée, relances, or et ressources par joueur avec diviseur coop, surplus converti en XP, dotation de départ (40 or, 1 ferrite), aimant et regroupement du butin, partage d'XP à 15 m, courbe d'XP, prime de vague, prix et remise de l'étal, soins, remise à zéro en rejouant.
Godot n'a **ni bannissement de carte ni revente** : rien à porter.

## Les 90 objets

« Où » = fichier Unreal qui applique la statistique ou l'effet. Les données sont le même fichier dans les deux arbres.

| Objet | Rareté | Héros | Famille | Effet | Cumul | Où en Unreal | État |
|---|---|---|---|---|---|---|---|
| Puissance brute (`lame_aiguisee`) | Commun | tous | puissance | damage_mult +0.1 | sans plafond | damage_mult → BSBrecheKit, BSDemain9KitComponent, BSMatchPlay, BSSevereKit | fidèle |
| Bottes Légères (`bottes_legeres`) | Commun | tous | — | move_speed_mult +0.1 | sans plafond | move_speed_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Réserve vitale (`coeur_robuste`) | Commun | tous | vitalite | max_health_add +20 | sans plafond | max_health_add → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Aimant Rouillé (`aimant_rouille`) | Commun | tous | — | pickup_radius_add +2 | sans plafond | pickup_radius_add → BSRunProgression | fidèle |
| Dague Phase (`dague_phase`) | Commun | tous | recharge | effet dash_echo | max 3 | dash_echo → BSItemEffects | fidèle |
| Gant de Surcharge (`gant_surcharge`) | Rare | tous | cadence | effet overcharge_chain | max 2 | overcharge_chain → BSItemEffects | fidèle |
| Vampirisme Rouillé (`vampirisme_rouille`) | Rare | tous | vitalite | effet vampire_kill | max 2 | vampire_kill → BSItemEffects | fidèle |
| Réflexes Vifs (`reflexes_vifs`) | Rare | tous | recharge | dash_cooldown_mult -0.2 | max 3 | dash_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Frénésie (`frenesie`) | Rare | tous | cadence | attack_speed_mult +0.25 | sans plafond | attack_speed_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Catalyseur (`lame_affutee`) | Rare | tous | canalisation | skill_damage_mult +0.3, skill_cooldown_mult -0.1 | sans plafond | skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; skill_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Œil du Chasseur (`oeil_chasseur`) | Super rare | tous | puissance | crit_chance +0.2, crit_damage +0.5 | sans plafond | crit_chance → BSDemain9Kit, BSDemain9KitComponent, BSMatchPlay; crit_damage → BSDemain9KitComponent, BSMatchPlay | fidèle |
| Boomerang Jumeau (`boomerang_jumeau`) | Super rare | fantassin | — | effet twin_boomerang | max 3 | twin_boomerang → BSFantassinKit | fidèle |
| Lame de renfort (`blade_count_epique`) | Épique | fantassin | blade_count | blade_count_add +1 | max 4 | blade_count_add → BSMatchPlay | fidèle |
| Finisher Explosif (`finisher_explosif`) | Épique | tous | puissance | effet finisher_blast | max 2 | finisher_blast → BSItemEffects | fidèle |
| Cœur de Réacteur Maudit (`coeur_reacteur_maudit`) | Épique | tous | puissance | damage_mult_x +1.5, max_health_add -30 | max 1 | damage_mult_x → BSBrecheKit, BSDemain9KitComponent, BSMatchPlay, BSSevereKit; max_health_add → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Cape du Dernier Souffle (`cape_dernier_souffle`) | Légendaire | tous | — | effet last_breath | max 1 | last_breath → BSItemEffects | fidèle |
| Cadence de combat (`cadence_commun`) | Commun | tous | cadence | attack_speed_mult +0.15 | sans plafond | attack_speed_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Canalisation (`canalisation_commun`) | Commun | tous | canalisation | skill_damage_mult +0.3 | sans plafond | skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Plaques de blindage (`armure_commun`) | Commun | tous | armure | armor +15 | sans plafond | armor → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Recharge tactique (`recharge_commun`) | Commun | tous | recharge | skill_cooldown_mult -0.15 | sans plafond | skill_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Puissance brute (`puissance_rare`) | Rare | tous | puissance | damage_mult +0.2 | sans plafond | damage_mult → BSBrecheKit, BSDemain9KitComponent, BSMatchPlay, BSSevereKit | fidèle |
| Réserve vitale (`vitalite_rare`) | Rare | tous | vitalite | max_health_add +40 | sans plafond | max_health_add → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Canalisation (`canalisation_rare`) | Rare | tous | canalisation | skill_damage_mult +0.5 | sans plafond | skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Plaques de blindage (`armure_rare`) | Rare | tous | armure | armor +27 | sans plafond | armor → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Recharge tactique (`recharge_rare`) | Rare | tous | recharge | skill_cooldown_mult -0.22, dash_cooldown_mult -0.02 | sans plafond | skill_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; dash_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Élan du bourreau (`puissance_super_rare`) | Super rare | tous | puissance | damage_mult +0.2, effet dash_strike | sans plafond | damage_mult → BSBrecheKit, BSDemain9KitComponent, BSMatchPlay, BSSevereKit; dash_strike → BSItemEffects | fidèle |
| Sève de combat (`vitalite_super_rare`) | Super rare | tous | vitalite | max_health_add +30, effet hit_mend | sans plafond | max_health_add → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; hit_mend → BSItemEffects | fidèle |
| Lames en éventail (`cadence_super_rare`) | Super rare | tous | cadence | attack_speed_mult +0.22, effet skill_fan | sans plafond | attack_speed_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; skill_fan → BSItemEffects | **H63** avec la Brèche, sinon fidèle |
| Contre-courant (`canalisation_super_rare`) | Super rare | tous | canalisation | skill_damage_mult +0.4, effet hurt_recharge | sans plafond | skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; hurt_recharge → BSItemEffects | fidèle |
| Égide (`armure_super_rare`) | Super rare | tous | armure | armor +22, effet skill_ward | sans plafond | armor → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; skill_ward → BSItemEffects | **H63** avec la Brèche, sinon fidèle |
| Sursaut (`recharge_super_rare`) | Super rare | tous | recharge | skill_cooldown_mult -0.18, dash_cooldown_mult -0.02, effet skill_dash_reset | sans plafond | skill_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; dash_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; skill_dash_reset → BSItemEffects | **H63** avec la Brèche, sinon fidèle |
| Éclats du bourreau (`puissance_epique`) | Épique | tous | puissance | damage_mult +0.2, effet kill_shards | sans plafond | damage_mult → BSBrecheKit, BSDemain9KitComponent, BSMatchPlay, BSSevereKit; kill_shards → BSItemEffects | fidèle |
| Sang de la meute (`vitalite_epique`) | Épique | tous | vitalite | max_health_add +50, effet kill_pulse | sans plafond | max_health_add → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; kill_pulse → BSItemEffects | fidèle |
| Danse des lames (`cadence_epique`) | Épique | tous | cadence | attack_speed_mult +0.35, effet whirl_cleave | sans plafond | attack_speed_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; whirl_cleave → BSItemEffects | fidèle |
| Résonance (`canalisation_epique`) | Épique | tous | canalisation | skill_damage_mult +0.7, effet skill_nova | sans plafond | skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; skill_nova → BSItemEffects | **H63** avec la Brèche, sinon fidèle |
| Plaques réactives (`armure_epique`) | Épique | tous | armure | armor +34, effet guard_shock | sans plafond | armor → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; guard_shock → BSItemEffects | fidèle |
| Arrivée fracassante (`recharge_epique`) | Épique | tous | recharge | skill_cooldown_mult -0.24, dash_cooldown_mult -0.05, effet dash_landing | sans plafond | skill_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; dash_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; dash_landing → BSItemEffects | fidèle |
| Lame du Carnage (`puissance_legendaire`) | Légendaire | tous | puissance | damage_mult +0.35, effet kill_burst | max 1 | damage_mult → BSBrecheKit, BSDemain9KitComponent, BSMatchPlay, BSSevereKit; kill_burst → BSItemEffects | fidèle |
| Cœur de titan (`vitalite_legendaire`) | Légendaire | tous | vitalite | max_health_add +80, effet blood_nova | max 1 | max_health_add → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; blood_nova → BSItemEffects | fidèle |
| Lame-tempête (`cadence_legendaire`) | Légendaire | tous | cadence | attack_speed_mult +0.6, effet blade_wave | max 1 | attack_speed_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; blade_wave → BSItemEffects | fidèle |
| Catalyseur (`canalisation_legendaire`) | Légendaire | tous | canalisation | skill_damage_mult +1.2, effet skill_empower | max 1 | skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; skill_empower → BSItemEffects | **H63** avec la Brèche, sinon fidèle |
| Carapace d’épines (`armure_legendaire`) | Légendaire | tous | armure | armor +60, effet thorns | max 1 | armor → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; thorns → BSItemEffects | fidèle |
| Pas de foudre (`recharge_legendaire`) | Légendaire | tous | recharge | skill_cooldown_mult -0.45, dash_cooldown_mult -0.1, effet dash_through | max 1 | skill_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; dash_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; dash_through → BSItemEffects | fidèle |
| Bélier résonant (`ram_wave_mult_rare`) | Rare | breche | ram_wave_mult | ram_wave_mult +0.09, ram_damage_mult +0.2 | max 2 | ram_wave_mult → BSBrecheKit; ram_damage_mult → BSBrecheKit | fidèle |
| Bélier résonant (`ram_wave_mult_epique`) | Épique | breche | ram_wave_mult | ram_wave_mult +0.27, ram_damage_mult +0.4 | max 2 | ram_wave_mult → BSBrecheKit; ram_damage_mult → BSBrecheKit | fidèle |
| Éclat d’obsidienne (`crescent_count_epique`) | Épique | severe | crescent_count | crescent_count_add +1 | sans plafond | crescent_count_add → BSSevereKit | fidèle |
| Tempête élargie (`tempete_elargie`) | Épique | fantassin | — | effet storm_blades | max 1 | storm_blades → BSFantassinKit | fidèle |
| Flammèches (`ember_count_add_rare`) | Rare | severe | ember_count_add | ember_count_add +1 | sans plafond | ember_count_add → BSSevereKit | fidèle |
| Flammèches (`ember_count_add_epique`) | Épique | severe | ember_count_add | ember_count_add +2 | sans plafond | ember_count_add → BSSevereKit | fidèle |
| Gerbe de tessons (`shard_count_add_rare`) | Rare | severe | shard_count_add | shard_count_add +2 | sans plafond | shard_count_add → BSSevereKit | fidèle |
| Gerbe de tessons (`shard_count_add_epique`) | Épique | severe | shard_count_add | shard_count_add +5 | sans plafond | shard_count_add → BSSevereKit | fidèle |
| Double couronne (`couronne_echo_mult_legendaire`) | Légendaire | severe | couronne_echo_mult | couronne_echo_mult +1 | max 1 | couronne_echo_mult → BSSevereKit | fidèle |
| Acier vivant (`armor_power_mult_epique`) | Épique | breche | armor_power_mult | armor_power_mult +0.7 | max 1 | armor_power_mult → BSBrecheKit | fidèle |
| Blindage réactif (`guard_armor_add_rare`) | Rare | breche | guard_armor_add | guard_armor_add +1 | max 1 | guard_armor_add → BSBrecheKit | fidèle |
| Blindage réactif (`guard_armor_add_epique`) | Épique | breche | guard_armor_add | guard_armor_add +2 | max 1 | guard_armor_add → BSBrecheKit | fidèle |
| Emprise profonde (`rust_marks_add_super_rare`) | Super rare | fantassin | rust_marks_add | rust_marks_add +1 | max 2 | rust_marks_add → BSMatchPlay | fidèle |
| Rallonge d’énergie (`sword_reach_mult_rare`) | Rare | fantassin | sword_reach_mult | sword_reach_mult +0.15 | max 2 | sword_reach_mult → BSMatchPlay | fidèle |
| Rallonge d’énergie (`sword_reach_mult_epique`) | Épique | fantassin | sword_reach_mult | sword_reach_mult +0.35 | max 1 | sword_reach_mult → BSMatchPlay | fidèle |
| Mesure d’avance (`kick_cooldown_cut_rare`) | Rare | demain_9 | kick_cooldown_cut | kick_cooldown_cut +0.2 | max 2 | kick_cooldown_cut → BSDemain9Kit | fidèle |
| Mesure d’avance (`kick_cooldown_cut_epique`) | Épique | demain_9 | kick_cooldown_cut | kick_cooldown_cut +0.45 | max 1 | kick_cooldown_cut → BSDemain9Kit | fidèle |
| Tranche dévorante (`recall_rust_marks_rare`) | Rare | fantassin | recall_rust_marks | recall_rust_marks +2 | max 1 | recall_rust_marks → BSMatchPlay | fidèle |
| Tranche dévorante (`recall_rust_marks_epique`) | Épique | fantassin | recall_rust_marks | recall_rust_marks +2, recall_cut_mult +1 | max 1 | recall_rust_marks → BSMatchPlay; recall_cut_mult → BSMatchPlay | fidèle |
| Tempête d'Emprise (`storm_rust_legendaire`) | Légendaire | fantassin | storm_rust | effet storm_rust | max 1 | storm_rust → BSFantassinKit | fidèle |
| Parade parfaite (`perfect_guard_rare`) | Rare | breche | perfect_guard_time | perfect_guard_time +0.17 | max 1 | perfect_guard_time → BSBrecheKit | fidèle |
| Parade parfaite (`perfect_guard_epique`) | Épique | breche | perfect_guard_time | perfect_guard_time +0.27, rempart_guard_mult +0.3 | max 1 | perfect_guard_time → BSBrecheKit; rempart_guard_mult → BSBrecheKit | fidèle |
| Citadelle chargée (`citadel_charged_legendaire`) | Légendaire | breche | citadel_stock_mult | citadel_stock_mult +3 | max 1 | citadel_stock_mult → BSBrecheKit | fidèle |
| Soufflet ardent (`braise_pulses_add_rare`) | Rare | severe | braise_pulses_add | braise_pulses_add +1 | max 1 | braise_pulses_add → BSSevereKit | fidèle |
| Soufflet ardent (`braise_pulses_add_epique`) | Épique | severe | braise_pulses_add | braise_pulses_add +2 | max 1 | braise_pulses_add → BSSevereKit | fidèle |
| Braise contenue (`seal_contained_rare`) | Rare | severe | seal_contained_mult | seal_contained_mult +1 | max 1 | seal_contained_mult → BSSevereKit | fidèle |
| Braise contenue (`seal_contained_epique`) | Épique | severe | seal_contained_mult | seal_contained_mult +1.5 | max 1 | seal_contained_mult → BSSevereKit | fidèle |
| Chute ardente (`air_detonate_rare`) | Rare | severe | air_detonate | air_detonate +1 | max 1 | air_detonate → BSSevereKit | fidèle |
| Premier pas (`outbound_mark_rare`) | Rare | demain_9 | outbound_mark | outbound_mark +1 | max 1 | outbound_mark → BSDemain9Kit | fidèle |
| Premier pas (`outbound_mark_epique`) | Épique | demain_9 | outbound_mark | outbound_mark +2 | max 1 | outbound_mark → BSDemain9Kit | fidèle |
| Boucle temporelle (`return_skill_refund_super_rare`) | Super rare | demain_9 | return_skill_refund | return_skill_refund +0.35 | max 1 | return_skill_refund → BSDemain9Kit | fidèle |
| Boucle temporelle (`return_skill_refund_legendaire`) | Légendaire | demain_9 | return_skill_refund | return_skill_refund +0.5 | max 1 | return_skill_refund → BSDemain9Kit | fidèle |
| Temps rendu (`return_reserve_rare`) | Rare | demain_9 | return_reserve | return_reserve +1 | max 1 | return_reserve → BSDemain9Kit | fidèle |
| Temps rendu (`return_reserve_epique`) | Épique | demain_9 | return_reserve | return_reserve +2 | max 1 | return_reserve → BSDemain9Kit | fidèle |
| Trois temps (`echo_marks_legendaire`) | Légendaire | demain_9 | echo_marks | effet echo_marks | max 1 | echo_marks → BSDemain9Kit | fidèle |
| Pointe plongeante (`pointe_plongeante`) | Commun | fantassin | pointe_plongeante | plunge_damage_mult +0.2 | max 3 | plunge_damage_mult → BSMatchPlay | fidèle |
| Tranchant de retour (`tranchant_de_retour`) | Super rare | fantassin | tranchant_de_retour | blade_return_mult +0.2, recall_cut_mult +0.33 | max 2 | blade_return_mult → BSMatchPlay; recall_cut_mult → BSMatchPlay | fidèle |
| Bélier de siège (`belier_de_siege`) | Commun | breche | belier_de_siege | ram_damage_mult +0.2 | max 3 | ram_damage_mult → BSBrecheKit | fidèle |
| Ligne de remparts (`ligne_de_remparts`) | Super rare | breche | ligne_de_remparts | rempart_range_mult +0.2, ram_wave_mult +0.09 | max 2 | rempart_range_mult → BSBrecheKit; ram_wave_mult → BSBrecheKit | fidèle |
| Éruption ardente (`eruption_ardente`) | Commun | severe | eruption_ardente | eruption_damage_mult +0.2 | max 3 | eruption_damage_mult → BSSevereKit | fidèle |
| Fournaise royale (`fournaise_royale`) | Super rare | severe | fournaise_royale | couronne_echo_mult +0.2, braise_detonation_mult +0.15 | max 1 | couronne_echo_mult → BSSevereKit; braise_detonation_mult → BSSevereKit | fidèle |
| Contrebas (`contrebas`) | Commun | demain_9 | contrebas | pique_damage_mult +0.2 | max 3 | pique_damage_mult → BSDemain9Kit | fidèle |
| Repli anticipé (`repli_anticipe`) | Super rare | demain_9 | repli_anticipe | anchor_time_mult +0.14, runner_dash_refund +0.18 | max 2 | anchor_time_mult → BSDemain9Kit; runner_dash_refund → BSDemain9Kit | fidèle |
| Ressac d’acier (`storm_undertow`) | Légendaire | fantassin | — | effet storm_undertow | max 1 | storm_undertow → BSFantassinKit | fidèle |
| Citadelle inversée (`citadel_gravity`) | Légendaire | breche | — | effet citadel_gravity | max 1 | citadel_gravity → BSBrecheKit | fidèle |
| Couronne des bûchers (`crown_pyres`) | Légendaire | severe | — | effet crown_pyres | max 1 | crown_pyres → BSSevereKit | fidèle |
| Point zéro (`zero_point`) | Légendaire | demain_9 | — | effet zero_point | max 1 | zero_point → BSDemain9Kit | fidèle |

## Transformations et Éveils (3 exemplaires, une fois par partie)

| Nom | Effet | Où en Unreal | État |
|---|---|---|---|
| Bourreau (famille puissance) | — + effet finisher_blast | finisher_blast → BSItemEffects | fidèle |
| Orage (famille cadence) | attack_speed_mult +0.1 + effet overcharge_chain | attack_speed_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; overcharge_chain → BSItemEffects | fidèle |
| Colosse (famille vitalite) | max_health_add +30 + effet vampire_kill | max_health_add → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; vampire_kill → BSItemEffects | fidèle |
| Bastion (famille armure) | armor +10 + effet bulwark_pulse | armor → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; bulwark_pulse → BSItemEffects | fidèle |
| Arcaniste (famille canalisation) | skill_damage_mult +0.45, skill_cooldown_mult -0.15  | skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; skill_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Horloger (famille recharge) | dash_cooldown_mult -0.2 + effet dash_echo | dash_cooldown_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit; dash_echo → BSItemEffects | fidèle |
| Lame de l'Aube (Éveil fantassin) | sword_reach_mult +0.15, skill_damage_mult +0.15  | sword_reach_mult → BSMatchPlay; skill_damage_mult → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Reine des Braises (Éveil severe) | ember_count_add +1, braise_detonation_mult +0.15  | ember_count_add → BSSevereKit; braise_detonation_mult → BSSevereKit | fidèle |
| Citadelle vivante (Éveil breche) | armor_power_mult +0.2, armor +20  | armor_power_mult → BSBrecheKit; armor → BSBrecheKit, BSDemain9Kit, BSMatchPlay, BSSevereKit | fidèle |
| Spectre de Demain (Éveil demain_9) | kick_cooldown_cut +0.2, crit_chance +0.1  | kick_cooldown_cut → BSDemain9Kit; crit_chance → BSDemain9Kit, BSDemain9KitComponent, BSMatchPlay | fidèle |

## Effets de compétence des Uniques

| Effet | Réglages | Où en Unreal | État |
|---|---|---|---|
| `unique_recall_blades` (fantassin) | {"count": 4, "spread_rad": 0.6} | BSFantassinKit | fidèle |
| `unique_guard_burst` (breche) | {"damage": 24, "radius": 3.2} | BSBrecheKit | fidèle |
| `unique_seal_burst` (severe) | {} | BSSevereKit | fidèle |
| `unique_anchor_burst` (demain_9) | {"damage": 30, "radius": 2.8} | BSDemain9Kit | fidèle |

## Clés JSON lues par Godot et ignorées par Unreal

| Clé | Effet pour le joueur |
|---|---|
| `loot_items.json` : `pickup_fx.*.text_*` | aucun : le texte dans le monde est coupé dans Godot (`text_in_world` = false) |
| `currencies.json` : `hud_always` | Godot : or, ferrite et os toujours visibles dans la barre de la forge ; HUD de partie Unreal : or seul (`BSRunHudWidget.cpp:327`), sur une ligne que le HUD de Godot n'a pas. Non compté |
| `currencies.json` : `feedback.rare_pulse_scale`, `rare_pulse_time` | Godot fait pulser les ressources rares (×1,5) dans la barre de la forge ; Unreal fait pulser toute ressource gagnée (+30 %, 0,35 s) sur le HUD (`BSRunHudBoard.cpp:251-252`). Présentation différente, non comptée |
| `currencies.json` : `feedback.overflow_message_time` | aucun aujourd'hui : 2 s écrites en dur, même valeur |

`progression.json`, forge et `stats.json` : aucune clé ignorée.

## Vus, déjà signalés ailleurs, non comptés

H62 et bloc B (étiquettes de Brèche dans BSItemFeed) ; E82 (arrondi de l'XP des Élites) ; bloc E, E1 (XP du deuxième boss) et E4 (marchand, or perdu sur un objet au maximum) ; bloc A, A2 (chiffres des objets du Fantassin).

## Non vérifié

- Rien n'a été lancé dans Unreal : l'aspect des effets, l'écran de forge et la lisibilité des cartes restent à voir en jeu.
- `BSItemBudget.cpp`, `BSGameRng.cpp`, `BSForgeSheetModel.cpp` et `BSForgeScreen.cpp` n'ont pas été lus ligne à ligne ; les deux premiers ne sont couverts que par les tests.
- Différence voulue dans le code Unreal, non comptée : hors attaque, l'éventail et l'onde de lame partent devant le héros.
