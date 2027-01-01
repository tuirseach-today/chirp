/* random hits: a new sound per hit, the kit untouched and back exactly afterwards */
#if __has_include("Preset/Randomizer.h")
#include "Preset/Randomizer.h"
#include "Preset/KitEngines.h"
#include "SampleRom/sampleFlash.h"
#include "Soundengine/DSPAudio/mixer.h"
#include "Soundengine/MIDI/MidiParser.h"
#include "Soundengine/MIDI/MidiVoiceControl.h"
#include "Soundengine/MIDI/ParameterArray.h"
#include "Soundengine/globals.h"
#include "menu/menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int fails;
static void check(int ok, const char* what) { printf("  %s: %s\n", ok ? "ok" : "FAILED", what); fails += !ok; }
static int nan_; static float peak;
static void blocks(int n) { int16_t x[OUTPUT_DMA_SIZE*2], y[OUTPUT_DMA_SIZE*2]; for(int b = 0; b < n; b++) { mixer_calcNextSampleBlock(x, y); for(int i = 0; i < OUTPUT_DMA_SIZE*2; i++) { const float a = fabsf((float)x[i]); if(a > peak) peak = a; } } for(int s = 0; s < NUM_VOICE_SLOTS; s++) nan_ += !isfinite(voiceSlots[s].u.c.osc.freq); }
//every sound parameter as the engine has it
static void state(float* v) { for(int p = 0; p < END_OF_SOUND_PARAMETERS; p++) { const Parameter* q = &parameterArray[p]; v[p] = !q->ptr ? 0 : q->type == TYPE_UINT8 ? *(uint8_t*)q->ptr : q->type == TYPE_UINT32 ? (float)*(uint32_t*)q->ptr : *(float*)q->ptr; }
	for(int s = 0; s < NUM_VOICE_SLOTS; s++) { v[END_OF_SOUND_PARAMETERS+3*s] = voiceSlots[s].u.c.osc.midiFreq; v[END_OF_SOUND_PARAMETERS+3*s+1] = voiceSlots[s].u.c.osc.waveform; v[END_OF_SOUND_PARAMETERS+3*s+2] = (float)voiceSlots[s].u.c.oscVolEg.attack; } v[END_OF_SOUND_PARAMETERS+18] = voiceSlots[5].decay[0]; v[END_OF_SOUND_PARAMETERS+19] = voiceSlots[5].decay[1]; }
#define NS (END_OF_SOUND_PARAMETERS+20)
static void hit(int t) { randomHits_beforeHit((uint8_t)t); voiceControl_noteOn((uint8_t)t, 60, 110); }
int randomHitsTest(void (*sendKit)(void))
{
	static uint8_t kit[END_OF_SOUND_PARAMETERS], orig[0xff], eng[KIT_ENGINES_SIZE]; static float a[NS], b[NS];
	int lost = 0, touched = 0, fixedMoved = 0, where = -1; double dev[3] = { 0 }; long n[3] = { 0 }; float worst = 0; int newWave[3] = { 0 };
	srand(7);
	for(int k = 0; k < 400; k++)
	{
		kitEngines_setStock(kitEngines); for(int s = 0; s < 6; s++) if(k%2) kitEngines[s] = (uint8_t)(rand()%NUM_ENGINES); kitEngines_apply();
		randomizer_kit(0x3f); sendKit();
		//velocity and LFO modulate something in half of the kits
		if(k%4 == 3) kitEngines_setOpenHat((const uint8_t[]){ 8, 66, 60, 20 }); else kitEngines_setOpenHat(NULL);
		for(int t = 0; t < 7; t++) hit(t); blocks(40); for(int t = 0; t < 7; t++) { hit(t); }
		memcpy(kit, activeParameters, sizeof(kit)); memcpy(orig, midiParser_originalCcValues, sizeof(orig)); memcpy(eng, kitEngines, sizeof(eng));
		state(a); const int amount = (int[]){ 10, 50, 100 }[k%3]; randomHits_set(0x3f, (uint8_t)amount);
		for(int r = 0; r < 25; r++)
		{
			for(int t = 0; t < 7; t++)
			{
				hit(t); const int s = t < 6 ? t : 5; state(b);
				if(b[PAR_VOL1+s] != a[PAR_VOL1+s]) fixedMoved++;
				if(!voiceSlots[s].u.c.osc.altWave) { dev[k%3] += fabsf((float)((int)voiceSlots[s].u.c.osc.midiFreq - (int)a[END_OF_SOUND_PARAMETERS+3*s])/256); n[k%3]++; newWave[k%3] += b[END_OF_SOUND_PARAMETERS+3*s+1] != a[END_OF_SOUND_PARAMETERS+3*s+1]; }
			}
			peak = 0; blocks(6); if(peak > worst) worst = peak;
		}
		touched += memcmp(kit, activeParameters, sizeof(kit)) || memcmp(orig, midiParser_originalCcValues, sizeof(orig)) || memcmp(eng, kitEngines, sizeof(eng));
		//off: nothing changes until the next hit, then all is as before
		randomHits_set(0, 50); for(int t = 0; t < 7; t++) hit(t); state(b);
sendKit(); state(a);	//the kit sent again must change nothing
		for(int p = 0; p < NS; p++) if(a[p] != b[p] && !(isnan(a[p]) && isnan(b[p]))) { lost++; where = p; if(getenv("LOST") && lost < 30) printf("   kit %d par %d: %f, was %f\n", k, p, a[p], b[p]); }
	}
	check(!touched, "the kit, its stored values and engines are never touched"); check(!fixedMoved, "the volumes stay");
	printf("  parameters that did not come back: %d (last: %d)\n", lost, where); check(!lost, "off: every setting is exactly the kit's again with the next hit");
	printf("  pitch moves by %.1f / %.1f / %.1f semitones on average, another waveform in %.0f%% / %.0f%% / %.0f%% of the hits at amount 10 / 50 / 100\n", dev[0]/n[0], dev[1]/n[1], dev[2]/n[2], 100.*newWave[0]/n[0], 100.*newWave[1]/n[1], 100.*newWave[2]/n[2]);
	check(dev[0]/n[0] < dev[1]/n[1] && dev[1]/n[1] < dev[2]/n[2], "more with the amount"); check(!nan_, "the sound engine stays stable (70000 random hits)");
	//only chosen parts
	randomHits_set(0, 50); for(int t = 0; t < 7; t++) hit(t); state(a); randomHits_set(0x01, 100); for(int r = 0; r < 50; r++) for(int t = 0; t < 7; t++) hit(t); state(b);
	int moved = 0; for(int s = 1; s < 6; s++) for(int i = 0; i < 3; i++) moved += a[END_OF_SOUND_PARAMETERS+3*s+i] != b[END_OF_SOUND_PARAMETERS+3*s+i]; check(!moved && memcmp(a, b, sizeof(a)), "only the chosen part");
	randomHits_set(0x02, 100); hit(0); state(b); check(a[END_OF_SOUND_PARAMETERS] == b[END_OF_SOUND_PARAMETERS] && a[END_OF_SOUND_PARAMETERS+1] == b[END_OF_SOUND_PARAMETERS+1], "a part that is taken out gets its sound back"); randomHits_set(0, 50); for(int t = 0; t < 7; t++) hit(t);
	//a knob turned meanwhile
	randomHits_set(0x3f, 100); hit(0); activeParameters[PAR_COARSE1] = 77; sendKit(); hit(0); randomHits_set(0, 50); hit(0); check(voiceSlots[0].u.c.osc.midiFreq>>8 == 77, "a knob turned meanwhile keeps its new value");
	printf(fails ? "RANDOM HITS TEST FAILED\n" : "random hits test passed\n"); return fails;
}
#endif
