echo "1. Set up mixer and provide the settings here (for format see \"Mixer Configuration\")"
amixer -c0 cset name='Sto1 ADC MIXL ADC1 Switch' 1
amixer -c0 cset name='Sto1 ADC MIXL ADC2 Switch' 1
amixer -c0 cset name='Sto1 ADC MIXR ADC1 Switch' 1
amixer -c0 cset name='ADC Capture Volume' 100% 100%

echo "2. Record the sound."
arecord -f dat -V stereo -v -d 10 /tmp/test.wav

echo "3. Play the recorded file"
aplay /tmp/test.wav