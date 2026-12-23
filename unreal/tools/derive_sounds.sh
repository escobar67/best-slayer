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
mkdir -p "$out"
ff() { ffmpeg -nostdin -hide_banner -loglevel error -y "$@"; }
# pitch <rapport> : hauteur ET durée changées (comme le pitch de Godot)
pitch() { echo "aresample=48000,asetrate=48000*$1,aresample=48000"; }
# Début net : le silence de tête des prises est retiré (attaque des télégraphes < 30 ms)
trim="silenceremove=start_periods=1:start_threshold=-45dB"
# peak <fichier> <dB> : ramène la crête à <dB> (deux passes, sans limiteur qui renormalise)
peak() {
	local m; m=$(ffmpeg -nostdin -i "$1" -af volumedetect -f null - 2>&1 | sed -n 's/.*max_volume: \([-0-9.]*\) dB/\1/p')
	ff -i "$1" -af "volume=$(python3 -c "print(round($2-($m),2))")dB" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
}
# lufs <fichier> <LUFS> : sonie intégrée ramenée à <LUFS>, crêtes tenues à -1 dBFS (limiteur sans renormalisation)
lufs() {
	local l; l=$(ffmpeg -nostdin -i "$1" -af "apad=pad_dur=0.5,ebur128" -f null - 2>&1 | grep -E '^\s+I:' | tail -1 | awk '{print $2}')
	ff -i "$1" -af "volume=$(python3 -c "print(round($2-($l),2))")dB,highpass=f=20,alimiter=limit=0.76:level=0:latency=1:attack=3:release=60" -c:a pcm_s16le "$1.tmp.wav" && mv "$1.tmp.wav" "$1"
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
# Voix : Tireur transposé (0,84 ± 6 %, hors de la plage du Tireur 0,91-1,09), modulé, formant de gorge vers 1,1 kHz
# (S34 : passe-haut d'ordre 4 à 280 Hz, le corps de la voix est dans le médium, lisible sur de petits haut-parleurs)
for i in 1 2 3; do
	ff -i "$src/enemy_tireur_voc_$i.ogg" -af "$trim,$(pitch 0.84),vibrato=f=9:d=0.45,highpass=f=280,highpass=f=280,equalizer=f=1100:t=q:w=1:g=7,lowpass=f=3400,aecho=0.5:0.3:18:0.2" -ac 1 "$out/ue_soigneur_voc_$i.wav"
	lufs "$out/ue_soigneur_voc_$i.wav" -16
done
# Touché : claque grave (Tank 0,8) + écrasement mouillé (bruit filtré 40 ms) ; masse : coup sourd du Tank adouci
for i in 1 2 3; do
	ff -i "$src/enemy_tank_hit_$i.ogg" -f lavfi -i "anoisesrc=d=0.06:c=pink:r=48000:a=0.5:seed=$((30+i))" -filter_complex \
		"[0:a]$trim,$(pitch 0.8),lowpass=f=3800[a];[1:a]bandpass=f=750:w=1.5,afade=t=out:d=0.05[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 "$out/ue_soigneur_hit_$i.wav"
	lufs "$out/ue_soigneur_hit_$i.wav" -15
	ff -i "$src/enemy_tank_body_$i.ogg" -af "$trim,$(pitch 0.92),lowpass=f=1800" -ac 1 "$out/ue_soigneur_body_$i.wav"
	lufs "$out/ue_soigneur_body_$i.wav" -16
done
# Mort : râle grave qui retombe dans un souffle qui se vide (bruit rose descendant)
for i in 1 2; do
	ff -i "$src/enemy_tireur_death_$i.ogg" -f lavfi -i "anoisesrc=d=0.9:c=pink:r=48000:a=0.5:seed=$((40+i))" -filter_complex \
		"[0:a]$trim,$(pitch 0.86),highpass=f=170,equalizer=f=1000:t=q:w=1:g=6,lowpass=f=3200[a];[1:a]bandpass=f=1100:w=1.2,afade=t=in:d=0.15,afade=t=out:st=0.35:d=0.5,adelay=200|200[b];[a][b]amix=inputs=2:duration=longest:normalize=0" \
		-ac 1 -c:a pcm_s16le "$out/ue_soigneur_death_$i.wav"
	lufs "$out/ue_soigneur_death_$i.wav" -17
done

# --- Mère-Crachat (S30, S31) ---------------------------------------------------------------------------------------------
# Verrou du laser : la prise du jeu (-24 LUFS, grave) noyée sous la charge ; on y ajoute un déclic métallique et un tintement
# aigu (2,5-5 kHz, au-dessus de la charge) : « la cible est figée » s'entend pendant la charge
ff -i "$src/bos_mere_crachat_lock_1.wav" -f lavfi -i "aevalsrc='min(t/0.002\,1)*exp(-t*9)*(sin(2*PI*2960*t)+0.6*sin(2*PI*4440*t)+0.3*sin(2*PI*5920*t))*(1+0.2*sin(2*PI*23*t))':s=48000:d=0.45" \
	-f lavfi -i "anoisesrc=d=0.03:c=white:r=48000:a=0.9:seed=61" -filter_complex \
	"[0:a]aresample=48000,highpass=f=120[a];[1:a]highpass=f=2000,volume=0.8[p];[2:a]bandpass=f=3800:w=1,afade=t=out:d=0.03[c];[a][p][c]amix=inputs=3:duration=longest:normalize=0" \
	-ac 1 -c:a pcm_s16le "$out/ue_mc_lock_1.wav"
lufs "$out/ue_mc_lock_1.wav" -14
# Obus suivants de la salve : attaque seule de chaque prise d'impact (transitoire à 0 ms, 90 ms à décroissance exp.),
# pour que la salve s'entende comme des impacts distincts et non comme un seul coup
for i in 1 2 3; do
	ff -i "$src/boss_impact_mere_crachat_$i.ogg" -af "aresample=48000,silenceremove=start_periods=1:start_threshold=-30dB,atrim=0:0.09,highpass=f=280,equalizer=f=2500:t=q:w=1:g=4,afade=t=out:st=0.012:d=0.078:curve=exp" -ac 1 -c:a pcm_s16le "$out/ue_mc_mortar_quiet_$i.wav"
	lufs "$out/ue_mc_mortar_quiet_$i.wav" -15
done

# --- Renvoi d'orbe (S28) : chaque orbe joue son son ; 3 prises légèrement différentes pour qu'une rafale de renvois
# ne fasse pas un filtre en peigne
i=0; for r in 0.94 1.0 1.07; do i=$((i+1))
	ff -i "$src/reflect_1.wav" -af "aresample=48000,$(pitch $r),equalizer=f=$((2200+600*i)):t=q:w=1.2:g=3" -ac 1 -c:a pcm_s16le "$out/ue_reflect_$i.wav"
	lufs "$out/ue_reflect_$i.wav" -16
done

# --- Volant : léger, aigu, rapide ; cri d'oiseau-machine ---------------------------------------------------------------
# Annonce du piqué (2 variantes) : cri de rapace synthétique (glissando, attaque 3 ms, rauque) sur un souffle d'air
# qui fend (bruit rose filtré) et un claquement métallique bref : une créature qui plonge, pas un son d'interface
for v in 1 2; do
	f1=$((2700+300*v)); g=$((2500+250*v))
	ff -f lavfi -i "aevalsrc='min(t/0.003\,1)*exp(-t*7)*clip((0.3-t)/0.02\,0\,1)*(sin(2*PI*($f1*t-$g*t*t))+0.35*sin(2*PI*2*($f1*t-$g*t*t))+0.2*sin(2*PI*3.01*($f1*t-$g*t*t)))*(1+0.45*sin(2*PI*41*t))':s=48000:d=0.3" \
		-f lavfi -i "anoisesrc=d=0.3:c=pink:r=48000:a=0.8:seed=$((50+v))" -i "$src/enemy_faucheur_hit_2.ogg" -filter_complex \
		"[0:a]highpass=f=600[a];[1:a]bandpass=f=1800:w=1.4,afade=t=in:d=0.02,afade=t=out:st=0.12:d=0.16,volume=3.2[n];[2:a]$trim,$(pitch 1.6),highpass=f=1500,volume=0.5[b];[a][n][b]amix=inputs=3:duration=first:normalize=0,asoftclip=type=atan:param=1.6,aecho=0.5:0.3:31:0.15" \
		-ac 1 -c:a pcm_s16le "$out/ue_volant_telegraph_$v.wav"
	lufs "$out/ue_volant_telegraph_$v.wav" -16
done
for i in 1 2 3; do
	ff -i "$src/enemy_faucheur_voc_$i.ogg" -af "$(pitch 1.38),highpass=f=350" -ac 1 "$out/ue_volant_voc_$i.wav"
	lufs "$out/ue_volant_voc_$i.wav" -19
	ff -i "$src/enemy_faucheur_hit_$i.ogg" -af "$(pitch 1.25),highpass=f=250" -ac 1 "$out/ue_volant_hit_$i.wav"
	lufs "$out/ue_volant_hit_$i.wav" -21
	ff -i "$src/enemy_faucheur_body_$i.ogg" -af "$(pitch 1.2),highpass=f=150" -ac 1 "$out/ue_volant_body_$i.wav"
	lufs "$out/ue_volant_body_$i.wav" -18
done
for i in 1 2; do
	ff -i "$src/enemy_faucheur_death_$i.ogg" -af "$(pitch 1.3),highpass=f=200" -ac 1 "$out/ue_volant_death_$i.wav"
	lufs "$out/ue_volant_death_$i.wav" -19
done
for f in "$out"/ue_*.wav; do tail0 "$f"; done
ls "$out" | wc -l
