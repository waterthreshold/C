#!/bin/sh
amixer -c0 cset name="DAC1 MIXL DAC1 Switch" 1 
amixer -c0 cset name="DAC1 MIXR DAC1 Switch" 1 
amixer -c0 cset name="Stereo DAC MIXL DAC L1 Switch" 1 
amixer -c0 cset name="Stereo DAC MIXL DAC R1 Switch" 0 
amixer -c0 cset name="Stereo DAC MIXR DAC R1 Switch" 1 
amixer -c0 cset name="Stereo DAC MIXR DAC L1 Switch" 0 
amixer -c0 cset name="OUT MIXL DACL Switch" 1 
amixer -c0 cset name="OUT MIXR DACR Switch" 1 
amixer -c0 cset name="LOUTVOL L Switch" 1 
amixer -c0 cset name="LOUTVOL R Switch" 1 
amixer -c0 cset name="LOUT MIX OUTMIX Switch" 1 
amixer -c0 cset name="OUT Playback Switch" 1

###  
amixer -c0 cset name="Master Playback Volume" 99
amixer -c0 cset name="DAC LINEOUT Left Volume" 3 
amixer -c0 cset name="DAC LINEOUT Right Volume" 3
aplay /etc/speech_8K.wav