/* pitch of all voices (PAR_PITCH_ALL): every oscillator of every engine by the same ratio, the ring modulator not */
#if __has_include("Soundengine/DSPAudio/VoiceSlot.h")
#include "Soundengine/DSPAudio/VoiceSlot.h"
#include "Soundengine/DSPAudio/Oscillator.h"
#include "Soundengine/DSPAudio/FX/Ringmod.h"
#include "Soundengine/DSPAudio/mixer.h"
#include "Soundengine/MIDI/MidiVoiceControl.h"
#include "Soundengine/globals.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef OSC_PITCH_ALL_OFF
static int16_t o1[OUTPUT_DMA_SIZE*2], o2[OUTPUT_DMA_SIZE*2];
static int oscs(VoiceSlot* s, double* f)
{
	switch(s->engine)
	{
	case ENGINE_DRUM:	f[0] = s->u.drum.osc.phaseInc; f[1] = s->u.drum.modOsc.phaseInc; return 2;
	case ENGINE_SNARE:	f[0] = s->u.snare.osc.phaseInc; f[1] = s->u.snare.noiseOsc.phaseInc; return 2;
	case ENGINE_CYMBAL:	f[0] = s->u.cymbal.osc.phaseInc; f[1] = s->u.cymbal.modOsc.phaseInc; f[2] = s->u.cymbal.modOsc2.phaseInc; return 3;
	case ENGINE_HIHAT:	f[0] = s->u.hat.osc.phaseInc; f[1] = s->u.hat.modOsc.phaseInc; f[2] = s->u.hat.modOsc2.phaseInc; return 3;
	default:			f[0] = s->u.modal.res.f0; return 1;
	}
}
static void hit(int semitones, double f[NUM_VOICE_SLOTS][3], int n[NUM_VOICE_SLOTS])
{
	osc_setPitchAll((uint8_t)(OSC_PITCH_ALL_OFF + semitones));
	for(uint8_t t = 0; t < 7; t++) voiceControl_noteOn(t, 60, 100);
	mixer_calcNextSampleBlock(o1, o2);
	for(int s = 0; s < NUM_VOICE_SLOTS; s++) n[s] = oscs(&voiceSlots[s], f[s]);
	for(int b = 0; b < 3000; b++) mixer_calcNextSampleBlock(o1, o2);
}
int pitchTest(const char* wavOut)
{
	int fails = 0, n[NUM_VOICE_SLOTS];
	for(int e = 0; e < NUM_ENGINES; e++)
	{
		for(uint8_t s = 0; s < NUM_VOICE_SLOTS; s++) slot_setEngine(s, (uint8_t)e);
		double f0[NUM_VOICE_SLOTS][3], f[NUM_VOICE_SLOTS][3]; double worst = 0;
		hit(0, f0, n);
		for(int p = -24; p <= 24; p++)
		{
			hit(p, f, n);
			for(int s = 0; s < NUM_VOICE_SLOTS; s++) for(int i = 0; i < n[s]; i++)
			{
				double want = f0[s][i] * pow(2, p/12.);
				const double top = (e == ENGINE_MODAL ? 20000. : 20000./REAL_FS*4294967296.);
				if(want > top) want = top;	//cap
				if(want < 1000) continue;	//rounding of the phase increment
				const double d = fabs(f[s][i]/want - 1); if(d > worst) { worst = d; }
			}
		}
		printf("  engine %d: largest pitch error %.5f\n", e, worst); fails += worst > 0.002;
		hit(0, f, n); for(int s = 0; s < NUM_VOICE_SLOTS; s++) for(int i = 0; i < n[s]; i++) fails += f[s][i] != f0[s][i];
	}
	Ringmod rm; memset(&rm, 0, sizeof(rm)); Ringmod_init(&rm); Ringmod_setFreq(&rm, .5f); const uint32_t inc = rm.osc.phaseInc;
	osc_setPitchAll(OSC_PITCH_ALL_OFF + 12); Ringmod_setFreq(&rm, .5f); fails += rm.osc.phaseInc != inc;
	if(wavOut)
	{
		FILE* w = fopen(wavOut, "wb");
		for(uint8_t s = 0; s < NUM_VOICE_SLOTS; s++) slot_setEngine(s, ENGINE_DRUM);
		voiceSlots[0].u.drum.fmModAmount = .4f; voiceSlots[0].u.drum.egPitchModAmount = 0;
		for(int p = 0; p < 3; p++)
		{
			osc_setPitchAll((uint8_t)(OSC_PITCH_ALL_OFF + (p == 1 ? -12 : p == 2 ? 7 : 0))); voiceControl_noteOn(0, 72, 127);
			for(int b = 0; b < 2000; b++) { mixer_calcNextSampleBlock(o1, o2); fwrite(o1, sizeof(o1), 1, w); fwrite(o2, sizeof(o2), 1, w); }
		}
		fclose(w);
	}
	osc_setPitchAll(OSC_PITCH_ALL_OFF);
	printf(fails ? "PITCH TEST FAILED\n" : "pitch test passed\n"); return fails;
}
#endif
#endif
