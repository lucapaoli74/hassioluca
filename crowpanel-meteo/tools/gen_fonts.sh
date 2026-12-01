#!/bin/sh
# Rigenera i font LVGL (Montserrat + icone Font Awesome 6) in src/fonts.
# Requisiti: npm i lv_font_conv@1.5.2 @expo-google-fonts/montserrat @fortawesome/fontawesome-free@6.5.2
# Uso: sh tools/gen_fonts.sh <cartella con node_modules>
set -e
N=${1:-.}/node_modules
M=$N/@expo-google-fonts/montserrat
FA=$N/@fortawesome/fontawesome-free/webfonts/fa-solid-900.ttf
C=$N/.bin/lv_font_conv
OUT=$(dirname "$0")/../src/fonts
LAT="0x20-0x7E,0xA0-0xFF,0x2013,0x2014,0x2022,0x2026,0x2212,0x2192"
SYM=$(cat "$(dirname "$0")/icon_codepoints.txt")
gen() { name=$1; size=$2; ttf=$3; rng=$4; shift 4; $C --no-compress --bpp 4 --size $size --format lvgl --lv-include lvgl.h --font $ttf -r $rng "$@" -o $OUT/$name.c; }
gen f_med14 14 $M/500Medium/Montserrat_500Medium.ttf $LAT --font $FA -r $SYM
gen f_semi18 18 $M/600SemiBold/Montserrat_600SemiBold.ttf $LAT --font $FA -r $SYM
gen f_bold24 24 $M/700Bold/Montserrat_700Bold.ttf $LAT --font $FA -r $SYM
gen f_bold32 32 $M/700Bold/Montserrat_700Bold.ttf $LAT --font $FA -r 0xF060,0xF013,0xF1EB
gen f_icon20 20 $FA $SYM
$C --no-compress --bpp 4 --size 100 --format lvgl --lv-include lvgl.h --font $M/700Bold/Montserrat_700Bold.ttf --symbols "0123456789,-−°C" -o $OUT/f_temp100.c
