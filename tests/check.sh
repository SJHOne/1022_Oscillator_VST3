#!/bin/sh
# Runs every check at once, from the project folder, after a build. Needs Git Bash, and pluginval in tools/pluginval. Results go to build/checks.
L=build/checks; rm -f $L/*.txt; mkdir -p $L; W=$(pwd -W); V="$W/build/full"; I="$V/Osc1022_artefacts/Release/VST3/1022 Oscillator.vst3"; F="$V/Osc1022FX_artefacts/Release/VST3/1022 Oscillator FX.vst3"
T() { echo "build/full/$1_artefacts/Release/$1.exe"; }
r() { n=$1; shift; "$@" > $L/$n.txt 2>&1; echo "$n: exit $?"; }
r dsp build/full/Release/dsp_tests.exe & r host_instrument $(T host_test) "$I" instrument & r host_effect $(T host_test) "$F" effect &
r midi_instrument $(T midi_test) "$I" instrument & r midi_effect $(T midi_test) "$F" effect &
r pluginval_instrument tools/pluginval/pluginval.exe --strictness-level 10 --validate "$I" & r pluginval_effect tools/pluginval/pluginval.exe --strictness-level 10 --validate "$F" &
r window $(T ui_snapshot) $L/ui1.png & r window_small $(T ui_snapshot) $L/ui_small.png 0.67 & r window_large $(T ui_snapshot) $L/ui_large.png 2 & r window_on $(T ui_snapshot) $L/ui_on.png 1.5 on & wait
grep -h FAIL $L/*.txt; tail -qn 1 $L/pluginval_*.txt
