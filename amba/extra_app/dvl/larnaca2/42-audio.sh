echo "1. Set up mixer and provide the settings here (for format see \"Mixer Configuration\")"
amixer -c0 cset name="RECMIXL BST3 Switch" 1 
amixer -c0 cset name="RECMIXR BST3 Switch" 1 
amixer -c0 cset name="Sto1 ADC MIXL ADC1 Switch" 1 
amixer -c0 cset name="Sto1 ADC MIXL ADC2 Switch" 1 
amixer -c0 cset name="Sto1 ADC MIXR ADC1 Switch" 0
amixer -c0 cset name="Sto1 ADC MIXR ADC2 Switch" 0 
amixer -c0 cset name="IF1 ADC Swap Mux" "L/R" 
amixer -c0 cset name="ADC Capture Switch" 1 
amixer -c0 cset name='ADC Capture Volume' 100% 100%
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

echo "2. audio loopback command:"
arecord  -f dat -r 16000 -V stereo -c1 -v | aplay &