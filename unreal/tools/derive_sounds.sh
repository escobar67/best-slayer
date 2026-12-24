#!/usr/bin/env bash
# Sons propres à la version Unreal (contrôle AAA, 2026-12-23 : S26 refus, E27 Soigneur et Volant), dérivés de la banque
# Godot (assets/audio/sfx, jamais modifiée) ou synthétisés. Sortie : unreal/BestSlayer/Audio/sfx/ue_*.wav (48 kHz, mono).
# Les événements qui les jouent sont dans unreal/BestSlayer/Data/audio_cues.json > audio_overlay ; import_audio.py les importe.
# Relancer : bash unreal/tools/derive_sounds.sh (écrase les fichiers ; bruits à graine fixe ; le rendu peut varier un peu
# selon la version de ffmpeg : écouter avant de remplacer).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="$here/../../assets/audio/sfx"
out="$here/../BestSlayer/Audio/sfx"
cc0="$here/../BestSlayer/Audio/sources/cc0"   # prises CC0 propres à Unreal (voir son README.md)
mkdir -p "$out"
ff() { ffmpeg -nostdin -hide_banner -loglevel error -y "$@"; }
# pitch <rapport> : hauteur ET durée changées (comme le pitch de Godot)
pitch() { echo "aresample=48000,asetrate=48000*$1,aresample=48000"; }
# Début net : le silence de tête des prises est retiré (attaque des télégraphes < 30 ms)
trim="silenceremove=start_periods=1:start_threshold=-45dB,afade=t=in:d=0.003"   # fondu de 3 ms : jamais de clic à l'attaque
# peak <fichier> <dB> : ramène la crête à <dB> (deux passes, sans limiteur qui renormalise)
peak() {
	local m; m=$(ffmpeg -nostdin -i "$1" -af volumedetect -f null - 2>&1 | sed -n 's/.*max_volume: \([-0-9.]*\) dB/\1/p')
	ff -i "$1" -af "volume=$(python3 -c "print(round($2-($m),2))")dB" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
}
# lufs <fichier> <LUFS> : sonie intégrée ramenée à <LUFS>, crêtes tenues à -1 dBFS (limiteur sans renormalisation)
lufs() {
	local l pass
	for pass in 1 2; do   # 2 passes : le limiteur bride les sons à transitoires, la 2e rattrape la cible
		l=$(ffmpeg -nostdin -i "$1" -af "apad=pad_dur=0.5,ebur128" -f null - 2>&1 | grep -E '^\s+I:' | tail -1 | awk '{print $2}')
		ff -i "$1" -af "volume=$(python3 -c "print(round($2-($l),2))")dB,highpass=f=20,alimiter=limit=0.76:level=0:latency=1:attack=3:release=60" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
	done
}
# Fin à zéro garantie : court fondu final sur les 12 dernières ms
tail0() {
	local d; d=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$1")
	ff -i "$1" -af "afade=t=out:st=$(python3 -c "print(max(0,$d-0.012))"):d=0.012" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
}

# --- Refus (interface) : deux notes boisées descendantes, sèches, 0,3 s ; distinct de la validation (hero_lock) -------
# Enveloppes à rampe (4 ms à l'attaque, 10 ms de sortie pour la 1re note) : aucun clic ; chaque note part en phase nulle
ff -f lavfi -i "aevalsrc='min(t/0.004\,1)*exp(-t*26)*clip((0.09-t)/0.01\,0\,1)*(sin(2*PI*370*t)+0.32*sin(2*PI*1110*t)) + gte(t\,0.1)*min((t-0.1)/0.004\,1)*exp(-(t-0.1)*15)*(sin(2*PI*247*(t-0.1))+0.32*sin(2*PI*741*(t-0.1)))':s=48000:d=0.34" \
	-af "lowpass=f=2600,aecho=0.6:0.25:23:0.12" -ac 1 -c:a pcm_s16le "$out/ue_ui_refuse_1.wav"
peak "$out/ue_ui_refuse_1.wav" -3

# --- Cartes (S14) : trois gestes, trois sons ; choisir garde card_pick_1.wav -------------------------------------------
# Enveloppes par aeval (à l'échantillon) : volume=eval=frame ne les suivrait que toutes les 21 ms
# Survol (2 variantes) : effleurement de carte, 50 ms, sans note
for v in 1 2; do
	ff -f lavfi -i "anoisesrc=d=0.09:c=white:r=48000:a=0.7:seed=$((40+v))" -f lavfi -i "aevalsrc='exp(-t*140)*sin(2*PI*$((1500+220*v))*t)':s=48000:d=0.09" -filter_complex \
		"[0:a]bandpass=f=$((3000+500*v)):w=1.2,aeval='val(0)*(min(t/0.004\,1)*exp(-t*60))'[n];[1:a]volume=0.22[c];[n][c]amix=inputs=2:normalize=0" -ac 1 -c:a pcm_s16le "$out/ue_card_hover_$v.wav"
	peak "$out/ue_card_hover_$v.wav" -6
	tail0 "$out/ue_card_hover_$v.wav"
done
# Ouverture : trois cartes qui claquent l'une après l'autre sur un souffle qui monte, puis deux lames d'acier (quinte)
snap() { echo "gte(t\,$1)*exp(-(t-$1)*70)"; }
ff -f lavfi -i "anoisesrc=d=0.75:c=pink:r=48000:a=0.8:seed=51" -f lavfi -i "anoisesrc=d=0.75:c=white:r=48000:a=0.8:seed=52" \
	-f lavfi -i "aevalsrc='gte(t\,0.21)*min((t-0.21)/0.006\,1)*exp(-(t-0.21)*8)*(sin(2*PI*587*(t-0.21))+0.4*sin(2*PI*1618*(t-0.21))+0.18*sin(2*PI*3170*(t-0.21))) + gte(t\,0.29)*min((t-0.29)/0.006\,1)*exp(-(t-0.29)*7)*(sin(2*PI*880*(t-0.29))+0.35*sin(2*PI*2427*(t-0.29)))':s=48000:d=0.75" -filter_complex \
	"[0:a]bandpass=f=900:w=1.4,aeval='val(0)*(0.9*min(t/0.2\,1)*exp(-max(t-0.2\,0)*16))'[w];[1:a]bandpass=f=2600:w=1.6,aeval='val(0)*($(snap 0)+$(snap 0.075)+1.2*$(snap 0.15))'[s];[2:a]volume=0.2[m];[w][s][m]amix=inputs=3:normalize=0,aecho=0.7:0.3:31:0.15" \
	-ac 1 -c:a pcm_s16le "$out/ue_offer_open_1.wav"
peak "$out/ue_offer_open_1.wav" -3
tail0 "$out/ue_offer_open_1.wav"

# --- Vie basse (S16) : un battement « poum-poum » sourd ; harmoniques vers 110-220 Hz pour les petites enceintes --------
ff -f lavfi -i "aevalsrc='min(t/0.006\,1)*exp(-t*17)*(sin(2*PI*(62*t-34*t*t))+0.45*sin(2*PI*(124*t-60*t*t))+0.2*sin(2*PI*210*t)*exp(-t*30)) + gte(t\,0.24)*min((t-0.24)/0.006\,1)*0.72*exp(-(t-0.24)*19)*(sin(2*PI*(54*(t-0.24)-30*(t-0.24)*(t-0.24)))+0.45*sin(2*PI*108*(t-0.24))+0.16*sin(2*PI*190*(t-0.24))*exp(-(t-0.24)*30))':s=48000:d=0.62" \
	-af "lowpass=f=420" -ac 1 -c:a pcm_s16le "$out/ue_low_health_1.wav"
peak "$out/ue_low_health_1.wav" -3
tail0 "$out/ue_low_health_1.wav"

# --- Soigneur : organique et mouillé, jamais cristallin (pas de parenté avec les récompenses), ni Tireur ni boss -------
# Matières : voix de gorge humide de synthèse (son riche en harmoniques passé dans des formants, trémolo « mouillé »),
# battement sourd et souffle rose filtré (anoisesrc, graine fixe) ; voix, coups et mort partent de prises d'ennemis
# très transformées. Aucune claque dans l'annonce : elle ne se confond pas avec les coups reçus.
# saw <f0> <f1> <durée> : phase d'un glissando linéaire f0 → f1, somme de 8 harmoniques en 1/k
saw() { python3 -c "
f0,f1,T=$1,$2,$3
ph='2*PI*(%g*t+%g*t*t)'%(f0,(f1-f0)/(2*T))
print('+'.join('sin(%d*%s)/%d'%(k,ph,k) for k in range(1,9)))"; }
beat="0.9*exp(-t*22)*sin(2*PI*(58*t-30*t*t)) + gte(t\,0.2)*0.75*exp(-(t-0.2)*22)*sin(2*PI*(52*(t-0.2)-26*(t-0.2)*(t-0.2)))"
# Annonce (2 variantes, P2) : gorge qui monte (« mmm-ooh », 150 → 240 Hz) sur une inspiration : le soin se prépare
for v in 1 2; do
	f0=$((140+15*v)); f1=$((225+20*v))
	ff -f lavfi -i "aevalsrc='min(t/0.015\,1)*clip((0.7-t)/0.12\,0\,1)*(0.55+0.45*t/0.7)*(1+0.3*sin(2*PI*17*t))*($(saw $f0 $f1 0.7))':s=48000:d=0.7" \
		-f lavfi -i "anoisesrc=d=0.7:c=pink:r=48000:a=0.6:seed=$((10+v))" -filter_complex \
		"[0:a]asplit=2[s1][s2];[s1]bandpass=f=520:w=0.6[f1];[s2]bandpass=f=1050:w=0.5,volume=0.7[f2];[f1][f2]amix=inputs=2:normalize=0[g];[1:a]bandpass=f=1600:w=1.1,afade=t=in:d=0.4:curve=exp,afade=t=out:st=0.55:d=0.15,volume=1.4[n];[g][n]amix=inputs=2:normalize=0,highpass=f=90" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_telegraph_$v.wav"
	lufs "$out/ue_soigneur_telegraph_$v.wav" -17
done
# Soin (2 variantes) : expiration chantée qui retombe (« aah », 270 → 190 Hz) sur un double battement de cœur ;
# l'essentiel de l'énergie entre 300 Hz et 3 kHz, lisible même sur de petits haut-parleurs
for v in 1 2; do
	f0=$((250+25*v)); f1=$((180+15*v))
	ff -f lavfi -i "aevalsrc='min(t/0.02\,1)*clip((0.7-t)/0.25\,0\,1)*(1+0.35*sin(2*PI*(14+3*$v)*t))*($(saw $f0 $f1 0.7)) + 1.6*($beat)':s=48000:d=0.7" \
		-f lavfi -i "anoisesrc=d=0.7:c=pink:r=48000:a=0.7:seed=$((20+v))" -filter_complex \
		"[0:a]asplit=2[s1][s2];[s1]lowpass=f=240[low];[s2]highpass=f=250,asplit=2[h1][h2];[h1]bandpass=f=750:w=0.6[fa];[h2]bandpass=f=1250:w=0.5,volume=0.8[fb];[low][fa][fb]amix=inputs=3:normalize=0[g];[1:a]bandpass=f=$((1300+250*v)):w=0.9,afade=t=in:d=0.1,afade=t=out:st=0.25:d=0.4,volume=2.5[n];[g][n]amix=inputs=2:normalize=0,aecho=0.6:0.35:45:0.25,highpass=f=30" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_soin_$v.wav"
	lufs "$out/ue_soigneur_soin_$v.wav" -17
done
# Voix : petite créature douce et mouillée (prises CC0 « cute », jamais employées par la banque Godot), un peu grave et
# vibrée ; rien d'utile sous 250 Hz
i=0; for f in cute_01 cute_02 cute_06; do i=$((i+1))
	ff -i "$cc0/oga_creature1_$f.ogg" -af "aresample=48000,$trim,$(pitch 0.9),vibrato=f=7:d=0.25,highpass=f=250,lowpass=f=5000,aecho=0.5:0.3:22:0.15" -ac 1 "$out/ue_soigneur_voc_$i.wav"
	lufs "$out/ue_soigneur_voc_$i.wav" -16
done
# Touché : plainte brève (CC0 « hurt », 0,25 s) sur une claque de gelée (CC0 « slime ») ; masse : la gelée seule, sourde
i=0; for f in 01 02 03; do i=$((i+1)); sl=$(echo "02 05 07" | cut -d' ' -f$i)
	ff -i "$cc0/oga_creature1_hurt_$f.ogg" -i "$cc0/oga_slime_slime_$sl.ogg" -filter_complex \
		"[0:a]aresample=48000,$trim,atrim=0:0.28,afade=t=out:st=0.18:d=0.1,highpass=f=220,volume=0.8[a];[1:a]aresample=48000,$trim,atrim=0:0.3,afade=t=out:st=0.2:d=0.1[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_hit_$i.wav"
	lufs "$out/ue_soigneur_hit_$i.wav" -15
	ff -i "$cc0/oga_slime_slime_$sl.ogg" -f lavfi -i "aevalsrc='min(t/0.003\,1)*exp(-t*16)*sin(2*PI*($((62+6*i))*t-40*t*t))':s=48000:d=0.35" -filter_complex \
		"[0:a]aresample=48000,$trim,$(pitch 0.8),atrim=0:0.35,lowpass=f=2200,highpass=f=90,acompressor=threshold=-20dB:ratio=5:attack=1:release=60:makeup=4,afade=t=out:st=0.22:d=0.13[a];[1:a]volume=0.9[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_body_$i.wav"
	lufs "$out/ue_soigneur_body_$i.wav" -16
done
# Mort : râle de créature (CC0 « die ») qui retombe dans une gelée qui s'affaisse
i=0; for f in die_01 die_03; do i=$((i+1))
	ff -i "$cc0/oga_creature2_$f.ogg" -i "$cc0/oga_slime_slime_07.ogg" -filter_complex \
		"[0:a]aresample=48000,$trim,$(pitch 0.88),highpass=f=160,lowpass=f=4500[a];[1:a]aresample=48000,$(pitch 0.7),lowpass=f=1800,afade=t=in:d=0.05,volume=0.6,adelay=$((260+60*i))|$((260+60*i))[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_death_$i.wav"
	lufs "$out/ue_soigneur_death_$i.wav" -17
done

# --- Mère-Crachat (S30, S31) ---------------------------------------------------------------------------------------------
# Verrou du laser : la prise du jeu (-24 LUFS, grave) noyée sous la charge ; on y ajoute un déclic métallique et un tintement
# aigu (2,5-5 kHz, au-dessus de la charge) : « la cible est figée » s'entend pendant la charge
ff -i "$src/bos_mere_crachat_lock_1.wav" -f lavfi -i "aevalsrc='min(t/0.002\,1)*exp(-t*9)*(sin(2*PI*2960*t)+0.6*sin(2*PI*4440*t)+0.3*sin(2*PI*5920*t))*(1+0.2*sin(2*PI*23*t))':s=48000:d=0.45" \
	-f lavfi -i "anoisesrc=d=0.03:c=white:r=48000:a=0.9:seed=61" -filter_complex \
	"[0:a]aresample=48000,highpass=f=120,afade=t=in:d=0.003[a];[1:a]highpass=f=2000,volume=0.8[p];[2:a]bandpass=f=3800:w=1,afade=t=in:d=0.002,afade=t=out:d=0.03[c];[a][p][c]amix=inputs=3:duration=longest:normalize=0" \
	-ac 1 -c:a pcm_s16le "$out/ue_mc_lock_1.wav"
lufs "$out/ue_mc_lock_1.wav" -14
# Obus suivants de la salve : attaque seule de chaque prise d'impact (transitoire à 0 ms, 90 ms à décroissance exp.),
# pour que la salve s'entende comme des impacts distincts et non comme un seul coup
for i in 1 2 3; do
	ff -i "$src/boss_impact_mere_crachat_$i.ogg" -af "aresample=48000,silenceremove=start_periods=1:start_threshold=-30dB,afade=t=in:d=0.002,atrim=0:0.09,highpass=f=280,equalizer=f=2500:t=q:w=1:g=4,afade=t=out:st=0.012:d=0.078:curve=exp" -ac 1 -c:a pcm_s16le "$out/ue_mc_mortar_quiet_$i.wav"
	lufs "$out/ue_mc_mortar_quiet_$i.wav" -15
done

# --- Renvoi d'orbe (S28) : chaque orbe joue son son ; 3 prises légèrement différentes pour qu'une rafale de renvois
# ne fasse pas un filtre en peigne
i=0; for r in 0.94 1.0 1.07; do i=$((i+1))
	ff -i "$src/reflect_1.wav" -af "aresample=48000,$(pitch $r),equalizer=f=$((2200+600*i)):t=q:w=1.2:g=3" -ac 1 -c:a pcm_s16le "$out/ue_reflect_$i.wav"
	lufs "$out/ue_reflect_$i.wav" -16
done

# --- Volant : léger, aigu, rapide ; oiseau-machine et insecte (prises CC0) ---------------------------------------------
# Annonce du piqué (2 variantes) : cri d'oiseau-machine (CC0 « Angry Robot Bird », deux cris pris dans la phrase)
# sur un souffle d'air qui fend : une créature qui plonge, aigu et perçant (P1)
for v in 1 2; do
	st=$(echo "0.31 1.70" | cut -d' ' -f$v)
	ff -ss $st -t 0.34 -i "$cc0/oga_angry_robot_bird.ogg" -f lavfi -i "anoisesrc=d=0.34:c=pink:r=48000:a=0.8:seed=$((50+v))" -filter_complex \
		"[0:a]aresample=48000,$(pitch 1.12),highpass=f=500,afade=t=in:d=0.004,afade=t=out:st=0.24:d=0.1[a];[1:a]bandpass=f=1800:w=1.4,afade=t=in:d=0.02,afade=t=out:st=0.12:d=0.2,volume=1.6[n];[a][n]amix=inputs=2:duration=first:normalize=0,aecho=0.5:0.3:31:0.12" \
		-ac 1 -c:a pcm_s16le "$out/ue_volant_telegraph_$v.wav"
	lufs "$out/ue_volant_telegraph_$v.wav" -16
done
# Voix : stridulation d'insecte volant (CC0 « bug »), légère
i=0; for f in creature1_bug_01 creature1_bug_02 creature2_bug_07; do i=$((i+1))
	ff -i "$cc0/oga_$f.ogg" -af "aresample=48000,$trim,highpass=f=350,lowpass=f=6000" -ac 1 "$out/ue_volant_voc_$i.wav"
	lufs "$out/ue_volant_voc_$i.wav" -19
done
# Touché : cliquetis de carapace (CC0 « bug », 0,2 s) ; masse : le même, plus sourd
i=0; for f in bug_05 bug_08 bug_10; do i=$((i+1))
	ff -i "$cc0/oga_creature2_$f.ogg" -af "aresample=48000,$trim,atrim=0:0.2,highpass=f=300,lowpass=f=6000,afade=t=out:st=0.12:d=0.08" -ac 1 -c:a pcm_s16le "$out/ue_volant_hit_$i.wav"
	lufs "$out/ue_volant_hit_$i.wav" -18
	ff -i "$cc0/oga_creature2_$f.ogg" -f lavfi -i "aevalsrc='min(t/0.003\,1)*exp(-t*22)*sin(2*PI*($((100+10*i))*t-60*t*t))':s=48000:d=0.22" -filter_complex \
		"[0:a]aresample=48000,$trim,$(pitch 0.7),atrim=0:0.22,lowpass=f=2500,highpass=f=120,afade=t=out:st=0.14:d=0.08[a];[1:a]volume=0.8[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_volant_body_$i.wav"
	lufs "$out/ue_volant_body_$i.wav" -18
done
# Mort : stridulation qui s'étrangle et retombe (grave, ralentie)
i=0; for f in bug_12 bug_13; do i=$((i+1))
	ff -i "$cc0/oga_creature2_$f.ogg" -af "aresample=48000,$trim,$(pitch 0.78),highpass=f=200,aecho=0.6:0.4:60:0.3,afade=t=out:st=0.3:d=0.25" -ac 1 -c:a pcm_s16le "$out/ue_volant_death_$i.wav"
	lufs "$out/ue_volant_death_$i.wav" -19
done
# Piqué (2 variantes) : battement d'ailes qui fend l'air (bruit rose, bande qui monte 600 → 2 500 Hz, battements à 14 Hz) ;
# remplace le dash du héros (volant_pique d'audio.json) ; impact : choc de carapace sur un coup sourd
for v in 1 2; do
	ff -f lavfi -i "anoisesrc=d=0.5:c=pink:r=48000:a=0.9:seed=$((70+v))" -af "bandpass=f=$((900+200*v)):w=1.3,tremolo=f=$((13+2*v)):d=0.55,afade=t=in:d=0.25:curve=exp,afade=t=out:st=0.38:d=0.12,flanger=delay=1:depth=2:speed=0.6" -ac 1 -c:a pcm_s16le "$out/ue_volant_pique_$v.wav"
	lufs "$out/ue_volant_pique_$v.wav" -17
done
ff -i "$cc0/oga_creature2_bug_10.ogg" -f lavfi -i "aevalsrc='min(t/0.002\,1)*exp(-t*14)*sin(2*PI*(78*t-50*t*t))':s=48000:d=0.4" -filter_complex \
	"[0:a]aresample=48000,$trim,$(pitch 0.6),atrim=0:0.25,lowpass=f=3500,afade=t=out:st=0.15:d=0.1[a];[a][1:a]amix=inputs=2:duration=longest:normalize=0" \
	-ac 1 -c:a pcm_s16le "$out/ue_volant_impact_1.wav"
lufs "$out/ue_volant_impact_1.wav" -15

# --- Frappe au rebond : une barre d'acier qu'on forge (partiels d'une barre libre : 1, 2.76, 5.40, 8.93) ----------------
# Trois crans, trois hauteurs qui montent (ré, sol, la) : l'oreille compte la chaleur ; au plein, le métal chante et grésille
barre() { echo "(sin(2*PI*$1*t)*exp(-t*$2)+0.55*sin(2*PI*$1*2.756*t)*exp(-t*$2*1.7)+0.3*sin(2*PI*$1*5.404*t)*exp(-t*$2*3)+0.12*sin(2*PI*$1*8.933*t)*exp(-t*$2*5))"; }
i=0; for f in 587 784 880; do i=$((i+1))
	d=$(echo "0.24 0.30 0.52" | cut -d' ' -f$i); fall=$(echo "24 18 9" | cut -d' ' -f$i); siz=$(echo "0.05 0.12 0.34" | cut -d' ' -f$i)
	ff -f lavfi -i "aevalsrc='min(t/0.0015\,1)*$(barre $f $fall)':s=48000:d=$d" -f lavfi -i "anoisesrc=d=$d:c=white:r=48000:a=0.8:seed=$((80+i))" -filter_complex \
		"[0:a]volume=0.5[m];[1:a]asplit=2[n1][n2];[n1]bandpass=f=3400:w=1.4,aeval='val(0)*min(t/0.001\,1)*exp(-t*140)',volume=0.9[c];[n2]highpass=f=5200,lowpass=f=11000,aeval='val(0)*min(t/0.03\,1)*exp(-t*11)',volume=$siz[s];[m][c][s]amix=inputs=3:duration=first:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_rebond_$i.wav"
	lufs "$out/ue_rebond_$i.wav" $((-20+i))
done
# Trempe : le marteau tombe (barre grave et coup sourd), puis l'acier rouge plonge dans l'eau : un souffle de vapeur qui retombe
ff -f lavfi -i "aevalsrc='min(t/0.0015\,1)*($(barre 220 6)+1.3*sin(2*PI*(92*t-70*t*t))*exp(-t*16))':s=48000:d=0.95" -f lavfi -i "anoisesrc=d=0.95:c=pink:r=48000:a=0.9:seed=91" -filter_complex \
	"[0:a]volume=0.55[m];[1:a]asplit=2[n1][n2];[n1]bandpass=f=2600:w=1.2,aeval='val(0)*min(t/0.001\,1)*exp(-t*70)',volume=1.8[c];[n2]highpass=f=1800,lowpass=f=9000,tremolo=f=31:d=0.35,aeval='val(0)*clip((t-0.05)/0.06\,0\,1)*exp(-t*4.6)',volume=1.5[v];[m][c][v]amix=inputs=3:duration=first:normalize=0" \
	-ac 1 -c:a pcm_s16le "$out/ue_trempe_1.wav"
lufs "$out/ue_trempe_1.wav" -14
# Chaleur perdue : l'acier froid, étouffé, qui descend d'une tierce ; bref et bas, jamais un reproche
ff -f lavfi -i "aevalsrc='min(t/0.002\,1)*(sin(2*PI*(330*t-190*t*t))*exp(-t*26)+0.35*sin(2*PI*(910*t-420*t*t))*exp(-t*48))':s=48000:d=0.26" -f lavfi -i "anoisesrc=d=0.26:c=pink:r=48000:a=0.8:seed=97" -filter_complex \
	"[0:a]volume=0.5[m];[1:a]bandpass=f=1300:w=1.5,aeval='val(0)*min(t/0.02\,1)*exp(-t*19)',volume=0.7[v];[m][v]amix=inputs=2:duration=first:normalize=0,lowpass=f=3200" \
	-ac 1 -c:a pcm_s16le "$out/ue_chaleur_perdue_1.wav"
lufs "$out/ue_chaleur_perdue_1.wav" -23

for f in "$out"/ue_*.wav; do tail0 "$f"; done
ls "$out" | wc -l
