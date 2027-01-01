/* user samples: import, playback, start, length, retrigger */
#if __has_include("SampleRom/sampleFlash.h")
#include "SampleRom/sampleFlash.h"
#include "Soundengine/DSPAudio/Oscillator.h"
#include "Soundengine/DSPAudio/VoiceSlot.h"
#include "Soundengine/MIDI/MidiParser.h"
#include "Soundengine/globals.h"
#include "Soundengine/DSPAudio/mixer.h"
#include "Parameters.h"
#include "Soundengine/MIDI/MidiNoteNumbers.h"
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
extern char samples_root[]; extern int samples_erased, samples_words, samples_bad, samples_failAt; const char* samples_shown(void); void samples_init(const char*);
static int fails;
static void check(int ok, const char* what) { printf("  %s: %s\n", ok ? "ok" : "FAILED", what); fails += !ok; }
static void wav(const char* name, int ch, int bits, int rate, int frames, int phase)
{
	char p[600]; snprintf(p, 600, "%s/SAMPLES/%s", samples_root, name); FILE* f = fopen(p, "wb");
	const uint32_t n = (uint32_t)(frames*ch*bits/8);
	uint8_t h[56] = "RIFF....WAVELIST\5\0\0\0abcde\0" "fmt \20\0\0\0\1\0";	//odd chunk before fmt
	memcpy(h+36, "\1\0", 2); h[38] = (uint8_t)ch;
	uint32_t* r = (uint32_t*)(h+40); memcpy(r, &rate, 4); uint32_t br = (uint32_t)(rate*ch*bits/8); memcpy(h+44, &br, 4); h[48] = (uint8_t)(ch*bits/8); h[50] = (uint8_t)bits;
	uint32_t total = 52 + n; memcpy(h+4, &total, 4);
	fwrite(h, 1, 12, f); fwrite("LIST\5\0\0\0abcde\0", 1, 14, f); fwrite("fmt \20\0\0\0", 1, 8, f);
	fwrite(h+36, 1, 16, f); fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f);
	for(int i = 0; i < frames; i++) for(int c = 0; c < ch; c++) { int32_t v = (int)(12000*sin((i+phase)*0.05)) + c*200; if(bits == 24) v *= 256; fwrite(&v, (size_t)bits/8, 1, f); }
	fclose(f);
}
static const char* cmd(const char* fmt) { static char b[900]; snprintf(b, 900, fmt, samples_root, samples_root, samples_root); system(b); return b; }
static SampleFlashResult run(void) { samples_erased = samples_words = 0; SampleFlashResult r = sampleFlash_importAtBoot(); sampleFlash_init(); return r; }
static OscInfo o;
static void trig(uint8_t wave, int note) { o.waveform = wave; o.midiFreq = 60<<8 | 64; o.modNodeValue = 1; o.pitchMod = 1; osc_setBaseNote(&o, (uint8_t)note); osc_setFreq(&o); }
static int play(int16_t* out, int blocks, float pwm) { for(int b = 0; b < blocks; b++) { osc_setFreq(&o); calcNextOscSampleBlock(&o, out + b*OUTPUT_DMA_SIZE, OUTPUT_DMA_SIZE, 1.f, pwm); } int last = 0; for(int i = 0; i < blocks*OUTPUT_DMA_SIZE; i++) if(out[i]) last = i+1; return last; }
static float voiceOut(int slot)
{
	int16_t x[OUTPUT_DMA_SIZE*2], y[OUTPUT_DMA_SIZE*2]; (void)slot; mixer_calcNextSampleBlock(x, y);
	float sum = 0; for(int i = 0; i < OUTPUT_DMA_SIZE*2; i++) sum += abs(x[i]) + abs(y[i]); return sum/OUTPUT_DMA_SIZE;
}
int samplesTest(void)
{
	samples_init("/tmp/oe2card"); cmd("rm -rf %s; mkdir -p %s");
	check(run() == SF_NO_FOLDER && !samples_erased && !sampleFlash_getCount(), "no folder: flash untouched");
	cmd("mkdir -p %s/SAMPLES");
	check(run() == SF_NO_FOLDER && !samples_erased, "empty folder: flash untouched");
	wav("10B.WAV", 1, 16, 44100, 5000, 0); wav("2A.WAV", 2, 16, 22050, 3001, 7); wav("3BAD.WAV", 1, 24, 44100, 100, 0); wav("._2A.WAV", 1, 16, 44100, 100, 0);
	cmd("echo hi > %s/SAMPLES/LIST.TXT; head -c 30 /dev/zero > %s/SAMPLES/4Z.WAV; : > %s/SAMPLES/5E.WAV");
	check(run() == SF_OK_IMPORTED && sampleFlash_getCount() == 2 && samples_erased == 1, "2 of 5 files imported, 3 damaged or 24 bit skipped");
	char n[9]; sampleFlash_name(0, n); check(!strcmp(n, "2A"), "order by number: 2 before 10");
	const SampleFlashEntry* e = sampleFlash_entry(0); const int16_t* d = (const int16_t*)(uintptr_t)e->offset; int ok = e->frames == 3001 && e->rate == 22050;
	for(int i = 0; i < 3001; i++) { const int v = (int)(12000*sin((i+7)*0.05)); ok &= d[i] == (2*v+200)/2; }
	check(ok, "stereo mixed to mono, odd number of frames");
	check(run() == SF_OK_UNCHANGED && !samples_erased && !samples_words, "next start: nothing written");
	cmd("touch -d '2020-01-01' %s/SAMPLES/10B.WAV"); check(run() == SF_OK_IMPORTED, "a replaced file of the same size is noticed");
	wav("11C.WAV", 1, 16, 44100, 200000, 0); wav("12D.WAV", 1, 16, 44100, 100000, 0); wav("13E.WAV", 1, 16, 44100, 1000, 0);
	check(run() == SF_OK_IMPORTED && sampleFlash_getCount() == 4 && samples_erased == 2, "one that doesn't fit is skipped, a smaller one after it still loads");
	samples_failAt = 5000; cmd("rm %s/SAMPLES/13E.WAV"); check(run() == SF_ERR_FLASH && sampleFlash_getCount() == 0, "write error or power cut: no samples, not broken ones");
	samples_failAt = -1; check(run() == SF_OK_IMPORTED && sampleFlash_getCount() == 3, "and imported again at the next start");
	FLASH->OPTCR &= ~FLASH_OPTCR_nDBANK; wav("1X.WAV", 1, 16, 44100, 900, 0); check(run() == SF_ERR_FLASH && !samples_erased, "other flash layout: nothing erased"); FLASH->OPTCR |= FLASH_OPTCR_nDBANK;
	cmd("rm %s/SAMPLES/*"); for(int i = 40; i > 0; i--) { char f[16]; snprintf(f, 16, "%d.WAV", i); wav(f, 1, 16, 44100, 100, i); }
	check(run() == SF_OK_IMPORTED && sampleFlash_getCount() == 31, "40 files: the first 31"); sampleFlash_name(30, n); check(!strcmp(n, "31"), "in order of their names, whatever the order on the card");
	cmd("rm %s/SAMPLES/*"); wav("1.WAV", 1, 16, 44100, 6000, 0); wav("2.WAV", 1, 16, 22050, 6000, 20); check(run() == SF_OK_IMPORTED, "two samples for the playback");
	check(samples_bad == 0, "never another sector or address, no text too long for the display");

	static int16_t a[100000], b[100000]; const int B = OUTPUT_DMA_SIZE; d = (const int16_t*)(uintptr_t)sampleFlash_entry(0)->offset;
	memset(&o, 0, sizeof(o)); trig(6, 60); int len = play(a, 600, 0); int worst = 0; for(int i = 0; i < 5900; i++) { int m = 1<<30; for(int k = -12; k < 13; k++) if(i+k >= 0) { const int x = abs(a[i] - (i+k < 6000 ? d[i+k] : 0)); if(x < m) m = x; } if(m > worst) worst = m; }
	printf("  length %d of 6000 frames, largest difference %d\n", len, worst); check(abs(len-6000) < 15 && worst < 400, "plays once at its original pitch, then silence");
	trig(6, 72); len = play(a, 600, 0); check(abs(len-3000) < 15, "an octave up: half as long");
	trig(7, 60); len = play(a, 1200, 0); check(abs(len-12000) < 40, "22 kHz file: right pitch too");
	trig(6, 60); len = play(a, 600, 0.5f); check(abs(len-4500) < 15 && abs(a[0]) < 800, "start 50%: from a quarter, faded in");
	o.smpLen = 64; trig(6, 60); len = play(a, 600, 0); check(abs(len-1524) < 15, "length 64: a quarter"); int jump = 0; for(int i = 1; i < 1600; i++) if(abs(a[i]-a[i-1]) > jump) jump = abs(a[i]-a[i-1]); check(jump < 900, "without a click at the end"); o.smpLen = 0;
	jump = 0; for(int r = 0; r < 200; r++) { trig(6, 60); o.smpLevel = 1; play(b, 3 + r%90, 0); const int16_t last = b[(3+r%90)*B-1]; trig(6, 60); o.smpLevel = 1; play(a, 8, 0); if(abs(a[0]-last) > jump) jump = abs(a[0]-last); }
	check(jump < 1500, "a retrigger fades the old hit out"); printf("  largest step at a retrigger %d\n", jump);
	play(a, 1500, 0); o.smpLevel = 0; trig(6, 60); play(a, 3, 0); play(a, 3, 0); trig(6, 60); play(b, 1, 0); check(b[0] == d[0], "a hit that had faded away leaves nothing");
	trig(0, 60); play(a, 10, 0); o.waveform = 6; len = play(a, 10, 0); check(len == 0, "sample chosen while a sine sounds: silent until the next hit");
	trig(30, 60); len = play(a, 10, 0); check(len == 0, "empty slot: silent");
	srand(3); for(int i = 0; i < 300000; i++) { if(rand()%30 == 0) { o.smpLen = (uint8_t)(rand()%128); o.smpLevel = (rand()%100)/100.f; trig((uint8_t)(rand()%40), rand()%128); } if(rand()%50 == 0) o.waveform = (uint8_t)(rand()%128); o.fmMod = (rand()%100)/100.f; o.pitchMod = 1+rand()%16;
		int16_t m[64]; for(int k = 0; k < 64; k++) m[k] = (int16_t)rand(); osc_setFreq(&o); if(rand()&1) calcNextOscSampleFmBlock(&o, m, a, (uint8_t)B, 1.f, (rand()%128)/127.f); else calcNextOscSampleBlock(&o, a, (uint8_t)B, 1.f, (rand()%128)/127.f); }
	check(1, "300000 random blocks without a bad read");
	//reverse
	memset(&o, 0, sizeof(o)); trig(6, 60); o.smpBack = 1; len = play(a, 600, 0); worst = 0;
	for(int i = 0; i < 5900; i++) { int m = 1<<30; for(int k = -12; k < 13; k++) { const int x = abs(a[i] - (i+k >= 0 && i+k < 6000 ? d[5999-i-k] : 0)); if(x < m) m = x; } if(m > worst) worst = m; }
	printf("  reverse: length %d, largest difference %d\n", len, worst); check(abs(len-6000) < 15 && worst < 400, "reverse: the whole sample from its end to its start"); check(!o.smpHold && o.smpDone, "then silent, the envelope goes on");
	for(int h = 0; h < 4; h++) { const float gap = (float[]){1000, 2500, 5999, 9000}[h]; const int want = gap < 6000 ? (int)gap : 6000; trig(6, 60); o.smpBack = 1; o.smpGap = gap/REAL_FS; len = play(a, 600, 0); int p = 0; worst = 0; for(int i = 100; i < want-100; i++) { int m = 1<<30; for(int k = -12; k < 13; k++) { const int x = abs(a[i] - d[want-1-i-k]); if(x < m) m = x; } if(m > worst) worst = m; } (void)p; printf("  next hit after %d frames: length %d, largest difference %d\n", (int)gap, len, worst); check(abs(len-want) < 20 && worst < 400, "its start is reached with the next hit"); }
	trig(6, 72); o.smpBack = 1; o.smpGap = 1000/REAL_FS; len = play(a, 600, 0); check(abs(len-1000) < 20, "an octave up too"); o.pitchMod = 4; trig(6, 60); o.pitchMod = 4; osc_setFreq(&o); play(a, 1, 0); check(abs((int)o.smpEnd-1000) < 20, "a pitch envelope doesn't move the point"); o.pitchMod = 1;
	o.smpGap = 0; o.smpBack = 0; trig(6, 60); play(a, 50, 0); uint32_t at = o.phase; o.smpFlip = 1; play(b, 20, 0); jump = abs(b[0]-a[50*B-1]); for(int i = 1; i < 20*B; i++) if(abs(b[i]-b[i-1]) > jump) jump = abs(b[i]-b[i-1]); check(jump < 900 && abs((int)(at-o.phase)-20*B) < 20, "flipped in the middle: turns round without a click");
	o.smpFlip = 0; at = o.phase; play(b, 10, 0); check(o.phase > at, "and back"); o.smpFlip = 1; play(a, 600, 0); o.smpFlip = 0; len = play(a, 20, 0); check(len == 0, "ran out backwards: letting go doesn't start it again");
	trig(6, 60); play(a, 600, 0); o.smpFlip = 1; len = play(a, 20, 0); check(len == 0, "ran out forwards: flipping doesn't start it again"); o.smpFlip = 0;
	for(int i = 0; i < 300000; i++) { if(rand()%30 == 0) { o.smpLen = (uint8_t)(rand()%128); o.smpBack = rand()&1; o.smpGap = rand()%3 ? (rand()%1000)/(rand()%2 ? 100000.f : 1000.f) : 0; trig((uint8_t)(rand()%12), rand()%128); } if(rand()%50 == 0) o.waveform = (uint8_t)(rand()%128); if(rand()%20 == 0) o.smpFlip = rand()&1; o.fmMod = (rand()%100)/100.f; o.pitchMod = rand()%20 ? 1+rand()%16 : 0;
		int16_t m[64]; for(int k = 0; k < 64; k++) m[k] = (int16_t)rand(); osc_setFreq(&o); if(rand()&1) calcNextOscSampleFmBlock(&o, m, a, (uint8_t)B, 1.f, (rand()%128)/127.f); else calcNextOscSampleBlock(&o, a, (uint8_t)B, 1.f, (rand()%128)/127.f); if(o.waveform >= 6 && o.smpWave && o.smpWave < 8 && o.smpWave >= 6 && !o.smpDone && (o.smpEnd > 6000 || o.smpStart > o.smpEnd || o.phase > o.smpEnd)) { samples_bad++; } }
	check(samples_bad == 0, "300000 random blocks in both directions");
	//whole voices: the swell has to come through the volume envelope
	for(int s = 0; s < NUM_VOICE_SLOTS; s++)
	{
		VoiceSlot* v = &voiceSlots[s]; if(v->engine >= ENGINE_MODAL) continue;
		float early[2], late[2], after = 0;
		for(int back = 0; back < 2; back++)
		{
			v->u.c.osc.waveform = 6; v->u.c.osc.midiFreq = 60<<8 | 64; v->u.c.osc.smpLen = 0; slopeEg2_setDecay(&v->u.c.oscVolEg, 40, 0); slopeEg2_setAttack(&v->u.c.oscVolEg, 0, 0);
			for(int i = 0; i < 3000; i++) voiceOut(s);
			slot_setNextHit((uint8_t)s, (uint8_t)back, 0.1f); slot_trigger((uint8_t)s, 127, 60);
			const int blocks = (int)(0.1f*REAL_FS/OUTPUT_DMA_SIZE); early[back] = late[back] = 0;
			for(int i = 0; i < blocks; i++) { const float e = voiceOut(s); if(i < blocks/4) early[back] += e; if(i >= blocks*3/4 && i < blocks-4) late[back] += e; }
			if(back) { voiceOut(s); voiceOut(s); voiceOut(s); voiceOut(s); voiceOut(s); voiceOut(s); voiceOut(s); voiceOut(s); for(int i = 0; i < 50; i++) after += voiceOut(s); }
		}
		printf("  slot %d: loudness at the start and before the next hit: forwards %.0f %.0f, backwards %.0f %.0f, then %.0f\n", s+1, early[0], late[0], early[1], late[1], after);
		check(early[1] > 0 && late[1] > 0.5f*early[1] && late[1] > 2*late[0], "stays loud to the end of the reversed hit");
	}
	slot_setFlipped(0x3f); slot_trigger(6, 100, 60); check(voiceSlots[5].u.c.osc.smpFlip && slot_isFlipped(6) && !voiceSlots[5].u.c.osc.smpBack, "held: new hits too"); slot_setFlipped(0); check(!voiceSlots[5].u.c.osc.smpFlip, "and released");
	//the open hi-hat with a sample of its own (sample 2 has another rate, its frames start at phase 20)
	{
		VoiceSlot* v = &voiceSlots[5]; OscInfo* h = &v->u.c.osc; static float own[2][200], same[200], first[200];
		const uint8_t none[4] = { 0 }, hat[4] = { 7, 72, 64, 64 };
		#define HIT(track, out) { for(int i = 0; i < 3000; i++) voiceOut(5); slot_trigger(track, 127, 60); for(int i = 0; i < 200; i++) out[i] = voiceOut(5); }
		h->waveform = 6; h->midiFreq = 60<<8 | 64; v->decay[0] = v->decay[1] = slopeEg2_calcDecay(90); slot_setOpenHat(none);
		#define OFF(a, b) ({ float d = 0, t = 0; for(int i = 0; i < 200; i++) { d += fabsf((a)[i]-(b)[i]); t += (a)[i]; } printf("  difference %.2f%%\n", 100*d/t); d/t; })
		HIT(5, first); HIT(5, same); const float self = OFF(first, same)*1.5f + .001f;		//two hits of the same are never exactly the same
		HIT(6, same); check(OFF(first, same) < self, "open hat without values of its own: the same as the closed one");
		slot_setOpenHat(hat); HIT(6, own[0]); check(h->smpWave == 7 && h->smpStart == osc_sampleFrames(6000, 64/127.f) && OFF(own[0], same) > .3f, "its own sample and start");
		check(fabsf(h->freq/MidiNoteFrequencies[72] - 1) < .001f, "and tuning"); HIT(5, same); check(h->smpWave == 6, "the closed one plays its sample");
		slot_trigger(6, 127, 60); voiceOut(5); const uint8_t up[4] = { 7, 48, 64, 64 }; slot_setOpenHat(up); check(fabsf(h->freq/MidiNoteFrequencies[48] - 1) < .001f, "its tuning can be turned while it sounds");
		slot_trigger(5, 127, 60); voiceOut(5); slot_setOpenHat(hat); check(fabsf(h->freq/MidiNoteFrequencies[60] - 1) < .001f, "not that of a closed one");
		slot_lockOpenHat(PAR_COARSE6, 50); slot_lockOpenHat(PAR_PWM_6, 0); slot_lockOpenHat(PAR_FILTER_FREQ_6, 3); slot_trigger(6, 127, 60); voiceOut(5); check(fabsf(h->freq/MidiNoteFrequencies[50] - 1) < .001f && h->smpStart == 0 && h->smpWave == 7, "a step changes its tuning and start");
		slot_trigger(6, 127, 60); voiceOut(5); check(fabsf(h->freq/MidiNoteFrequencies[72] - 1) < .001f && h->smpStart, "only for that step"); slot_lockOpenHat(PAR_WAVE1_HH, 6); slot_trigger(5, 127, 60); slot_trigger(6, 127, 60); voiceOut(5); check(h->smpWave == 7, "never for another hit");
		//the same run with and without, each in a process of its own from the same state: identical to the bit
		static float closed[2][2][200];
		for(int synth = 0; synth < 2; synth++)
		{
			for(int r = 0; r < 2; r++)
			{
				int fd[2]; if(pipe(fd)) return 1; fflush(stdout);
				if(fork() == 0) { h->waveform = synth ? 3 : 6; h->midiFreq = 60<<8 | 64; slot_setOpenHat(r ? hat : none); HIT(5, closed[r][0]); HIT(6, own[r]); HIT(5, closed[r][1]); write(fd[1], closed[r], sizeof(closed[r])); write(fd[1], own[r], sizeof(own[r])); _exit(0); }
				if(read(fd[0], closed[r], sizeof(closed[r])) != sizeof(closed[r]) || read(fd[0], own[r], sizeof(own[r])) != sizeof(own[r])) return 1; close(fd[0]); close(fd[1]); wait(NULL);
			}
			const int openSame = !memcmp(own[0], own[1], sizeof(own[0]));
			check(!memcmp(closed[0], closed[1], sizeof(closed[0])) && openSame == synth, synth ? "synth hats: both exactly as without" : "closed hits sound exactly as without the open one's values");
		}
		h->waveform = 3; HIT(6, same); check(!h->altWave && !h->smpWave, "a synth hat: its own values rest"); slot_setOpenHat(none); HIT(6, first); HIT(6, own[0]); HIT(6, own[1]); check(OFF(first, same) < OFF(own[0], own[1])*2 + .002f, "and change nothing at all"); slot_setOpenHat(none); h->waveform = 6;
	}
	printf(fails ? "SAMPLE TEST FAILED\n" : "sample test passed\n"); return fails;
}
#endif
