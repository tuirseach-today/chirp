/* slide of a step: every oscillator of every engine glides from the last note to the new one in the time given */
#if __has_include("Soundengine/DSPAudio/VoiceSlot.h")
#include "Soundengine/DSPAudio/VoiceSlot.h"
#include "Soundengine/DSPAudio/Oscillator.h"
#include "Soundengine/DSPAudio/mixer.h"
#include "Soundengine/MIDI/MidiVoiceControl.h"
#include "Soundengine/Sequencer/sequencer.h"
#include "Soundengine/globals.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef ARP_SLIDE_SHIFT
static int16_t o1[OUTPUT_DMA_SIZE*2], o2[OUTPUT_DMA_SIZE*2];
#define BLOCKS 1200
static int oscs(VoiceSlot* s, double* f)
{
	switch(s->engine)
	{
	case ENGINE_DRUM:	f[0] = s->u.drum.osc.phaseInc; f[1] = s->u.drum.modOsc.phaseInc; return 2;
	case ENGINE_SNARE:	f[0] = s->u.snare.osc.phaseInc; return 1;
	case ENGINE_CYMBAL:	f[0] = s->u.cymbal.osc.phaseInc; f[1] = s->u.cymbal.modOsc.phaseInc; f[2] = s->u.cymbal.modOsc2.phaseInc; return 3;
	case ENGINE_HIHAT:	f[0] = s->u.hat.osc.phaseInc; f[1] = s->u.hat.modOsc.phaseInc; f[2] = s->u.hat.modOsc2.phaseInc; return 3;
	default:			f[0] = s->u.modal.res.f0; return 1;
	}
}
static void run(int blocks, double (*f)[NUM_VOICE_SLOTS][3], int* n)
{
	for(int b = 0; b < blocks; b++) { mixer_calcNextSampleBlock(o1, o2); if(f) for(int s = 0; s < NUM_VOICE_SLOTS; s++) n[s] = oscs(&voiceSlots[s], f[b][s]); }
}
static void hits(uint8_t note, float slide)
{
	for(uint8_t t = 0; t < 6; t++) { if(slide > 0) slot_setNextSlide(slide); voiceControl_noteOn(t, note, 100); }
}
int slideTest(void)
{
	static double plain[BLOCKS][NUM_VOICE_SLOTS][3], slid[BLOCKS][NUM_VOICE_SLOTS][3]; int n[NUM_VOICE_SLOTS], fails = 0;
	static const int from[] = {60,72,24,67}, to[] = {67,60,60,66};
	for(int e = 0; e < NUM_ENGINES; e++)
	{
		for(uint8_t s = 0; s < NUM_VOICE_SLOTS; s++) slot_setEngine(s, (uint8_t)e);
		double worst = 0, end = 0;
		for(int c = 0; c < 4; c++)
		{
			const float time = .05f*(c+1); const int len = (int)(time*REAL_FS/OUTPUT_DMA_SIZE);
			hits(from[c], 0); run(4000, NULL, n); hits(to[c], 0); run(BLOCKS, plain, n);
			hits(from[c], 0); run(4000, NULL, n); hits(to[c], time); run(BLOCKS, slid, n);
			for(int b = 0; b < BLOCKS; b++) for(int s = 0; s < NUM_VOICE_SLOTS; s++) for(int i = 0; i < n[s]; i++)
			{
				if(plain[b][s][i] < 100000 && e != ENGINE_MODAL) continue;	//rounding of the phase increment
				const double semis = b < len ? (from[c]-to[c])*(1 - (double)b/len) : 0;
				const double got = 12*log2(slid[b][s][i]/plain[b][s][i]);
				const double d = fabs(got - semis); if(b < len) { if(d > worst) worst = d; } else if(d > end) end = d;
			}
		}
		printf("  engine %d: largest error on the way %.4f semitones, at the end %.5f\n", e, worst, end); fails += worst > .05 || end > .001;
	}
	//drum engine: a slide that is interrupted goes on from where it is, the same note again keeps it, no slide = no glide
	slot_setEngine(0, ENGINE_DRUM); OscInfo* o = &voiceSlots[0].u.drum.osc;
	voiceControl_noteOn(0, 60, 100); run(3000, NULL, n);
	slot_setNextSlide(.1f); voiceControl_noteOn(0, 72, 100); run(68, NULL, n); const float half = o->slide; const uint32_t left = o->slideLeft;
	slot_setNextSlide(.1f); voiceControl_noteOn(0, 72, 100); fails += o->slide != half || o->slideLeft != left; printf("  same note again: %s\n", o->slideLeft == left ? "goes on" : "RESTARTED");
	slot_setNextSlide(.1f); voiceControl_noteOn(0, 48, 100); const double want = half*4; fails += fabs(o->slide/want - 1) > .001; printf("  interrupted: starts at %.3f, is %.3f\n", want, o->slide);
	voiceControl_noteOn(0, 50, 100); fails += o->slideLeft != 0; printf("  without slide: %u blocks left\n", (unsigned)o->slideLeft);
	slot_setNextSlide(.1f); voiceControl_noteOn(1, 50, 100); voiceControl_noteOn(0, 70, 100); fails += o->slideLeft != 0;
	printf(fails ? "SLIDE TEST FAILED\n" : "slide test passed\n"); return fails;
}
#endif
#endif
