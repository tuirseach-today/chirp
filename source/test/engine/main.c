/*
 * Host render harness for the OpenElixir-02 audio engine.
 *
 * Drives the engine only through entry points that stay stable while the
 * engine is refactored:
 *   soundengine_init()            engine start-up
 *   frontParser_parseUartData()   UI -> engine bytes: parameters, LFO and velocity targets
 *   voiceControl_noteOn()         triggers (tracks 1-7)
 *   mixer_calcNextSampleBlock()   rendering
 * and writes every rendered sample of both DACs to a file, so the output of two
 * source trees can be compared with cmp. Usage: render <output file>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <math.h>
#include "stm32f7xx_hal.h"
#include "main.h"
#include "Soundengine/Soundengine.h"
#include "Soundengine/DSPAudio/mixer.h"
#include "Soundengine/MIDI/MidiVoiceControl.h"
#include "Soundengine/MIDI/CortexParser.h"
#include "Soundengine/MIDI/MidiMessages.h"
#include "Parameters.h"
#include "menu/menu.h"
#include "Preset/InitKit.h"
#include "Soundengine/MIDI/ParameterArray.h"
#include "Soundengine/DSPAudio/wavetable.h"
#include "Soundengine/DSPAudio/transientTables.h"

#define NUM_KITS		32
#define BLOCKS_PER_KIT	400

//---------------------------------------------------------------- environment
static uint32_t rngState = 1;
static uint32_t rnd(uint32_t n)	//deterministic, independent of the engine's RNG
{
	rngState = rngState * 1103515245u + 12345u;
	return (rngState >> 8) % n;
}

static uint32_t hwRngState = 0x12345678;
uint32_t HAL_RNG_GetRandomNumber(RNG_HandleTypeDef *h)
{
	(void)h;
	hwRngState ^= hwRngState << 13;
	hwRngState ^= hwRngState >> 17;
	hwRngState ^= hwRngState << 5;
	return hwRngState;
}

static float faders[6];
float adc_getFaderVolume(uint8_t idx)
{
	return faders[idx];
}

//map the peripheral and core register ranges as plain memory (GPIO jack
//switches, DWT, FPU, timers are read/written by the engine)
static void mapPeripherals(void)
{
	static int done;
	if(done++) return;
	const struct { uintptr_t base; size_t size; } regions[] = {
		{ 0x40000000u, 0x20000000u },
		{ 0xE0000000u, 0x00100000u },
	};
	for(unsigned i = 0; i < sizeof(regions) / sizeof(regions[0]); i++)
	{
		void* p = mmap((void*)regions[i].base, regions[i].size, PROT_READ | PROT_WRITE,
				MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		if(p != (void*)regions[i].base)
		{
			perror("mmap peripheral region");
			exit(2);
		}
	}
}

static void setJackSwitches(uint32_t mask)
{
	*(volatile uint32_t*)&switch_l1_GPIO_Port->IDR = ((mask & 1) ? switch_l1_Pin : 0) | ((mask & 2) ? switch_r1_Pin : 0);
	*(volatile uint32_t*)&switch_l2_GPIO_Port->IDR = ((mask & 4) ? switch_l2_Pin : 0) | ((mask & 8) ? switch_r2_Pin : 0);
}

//---------------------------------------------------------------- UI messages
static void sendFront(uint8_t status, uint8_t data1, uint8_t data2)
{
	frontParser_parseUartData(status);
	frontParser_parseUartData(data1);
	frontParser_parseUartData(data2);
}

static void sendParam(uint16_t par, uint8_t value)
{
	//the UI keeps the kit in activeParameters; the engine reads it back when it
	//resets modulation targets to the unmodulated values
	activeParameters[par] = value;
	if(par < 128)
	{
		sendFront(MIDI_CC, (uint8_t)par, value);
	}
	else
	{
		sendFront(FRONT_CC_2, (uint8_t)(par - 128), value);
	}
}

static void sendTarget(uint8_t status, uint8_t voice, uint8_t param)
{
	sendFront(status, (uint8_t)(((param & 0x80) >> 7) | (voice << 1)), param & 0x7f);
}

//parameters that are not plain sound parameters on the engine side
static int skipParam(uint16_t par)
{
	return par == PAR_NONE || par == PAR_NRPN_DATA_ENTRY_COARSE || par == PAR_NRPN_FINE
		|| par == PAR_NRPN_COARSE || par == PAR_BANK_CHANGE
		|| (par >= PAR_VEL_DEST_1 && par <= PAR_VEL_DEST_6)
		|| (par >= PAR_TARGET_LFO1 && par <= PAR_TARGET_LFO6)
		|| (par >= PAR_VOICE_LFO1 && par <= PAR_VOICE_LFO6);
}

//a random value in the range the UI allows for this parameter (ranges_gen.c)
void harness_valueRange(uint16_t par, uint8_t* min, uint8_t* max);
static uint8_t randomValue(uint16_t par)
{
	uint8_t min, max;
	harness_valueRange(par, &min, &max);
	return (uint8_t)(min + rnd(max - min + 1u));
}

//a random modulation target the UI could send (it only offers parameters the
//engine can modulate, i.e. with a parameterArray pointer)
static uint8_t randomTarget(void)
{
	uint16_t par;
	do { par = (uint16_t)(1 + rnd(END_OF_SOUND_PARAMETERS - 1)); } while(parameterArray[par].ptr == NULL);
	return (uint8_t)par;
}

static void loadKit(int kit)
{
	for(uint16_t par = 0; par < END_OF_SOUND_PARAMETERS; par++)
	{
		if(skipParam(par)) continue;
		const uint8_t init = par < INIT_KIT_SIZE - 8 ? initKit[8 + par] : 0;	//the init kit lacks the last parameter
		sendParam(par, kit == 0 ? init : randomValue(par));
	}
	for(uint8_t v = 0; v < 6; v++)
	{
		sendTarget(FRONT_CC_LFO_TARGET, v, randomTarget());
		sendTarget(FRONT_CC_VELO_TARGET, v, randomTarget());
	}
	for(uint8_t i = 0; i < 6; i++)
	{
		const float f = (float)rnd(128) / 127.f;
		faders[i] = kit == 0 ? 1.f : f * f;
	}
	setJackSwitches(kit == 0 ? 0xf : rnd(16));
}

//---------------------------------------------------------------- integrity
//the constant tables in DTCM are writable memory on the target: an out-of-bounds
//write from a neighbouring buffer would silently change them (and the sound)
static uint32_t fnv(const void* p, size_t n)
{
	const uint8_t* b = p;
	uint32_t h = 2166136261u;
	while(n--) h = (h ^ *b++) * 16777619u;
	return h;
}
static uint32_t tablesHash(void)
{
	return fnv(transientData, sizeof(transientData)) ^ fnv(transientVolumeTable, sizeof(transientVolumeTable)) * 3u
		^ fnv(sine_table, sizeof(sine_table)) * 7u;
}

//---------------------------------------------------------------- engine switching
#if __has_include("Soundengine/DSPAudio/VoiceSlot.h")
#include "Soundengine/DSPAudio/VoiceSlot.h"
#define HAVE_VOICE_SLOTS 1
#if __has_include("Preset/KitEngines.h")
#include "Preset/KitEngines.h"
#include "Soundengine/MIDI/MidiParser.h"
#ifdef KIT_ENGINES_BLOCK_SIZE	//the engine checks need the current KitEngines API (older trees only render)
#define HAVE_KIT_ENGINES 1
#endif

//the UI sends to the sound engine like this in the firmware too
void frontPanel_sendData(uint8_t status, uint8_t data1, uint8_t data2)
{
	sendFront(status, data1, data2);
}
#endif

static int16_t engOut[OUTPUT_DMA_SIZE * 2], engOut2[OUTPUT_DMA_SIZE * 2];

static int slotHasNan(void)
{
	for(int s = 0; s < NUM_VOICE_SLOTS; s++)
	{
		const VoiceCommon* c = &voiceSlots[s].u.c;
		if(isnan(c->egValueOscVol) || isnan(c->filter.s1) || isnan(c->filter.s2) || isnan(c->combinedVolume)) return 1;
	}
	return 0;
}

//render until silent; returns the number of blocks that had sound, peak in *peak
static int renderSound(int maxBlocks, int* peak, int* nan)
{
	int last = -1;
	*peak = 0;
	for(int b = 0; b < maxBlocks; b++)
	{
		mixer_calcNextSampleBlock(engOut, engOut2);
		for(int i = 0; i < OUTPUT_DMA_SIZE * 2; i++)
		{
			const int a = abs(engOut[i]) > abs(engOut2[i]) ? abs(engOut[i]) : abs(engOut2[i]);
			if(a > *peak) *peak = a;
			if(a > 32) last = b;
		}
		*nan |= slotHasNan();
	}
	return last + 1;
}

static int nrpnFail;
static void switchEngine(uint8_t slot, uint8_t engine)
{
#ifdef HAVE_KIT_ENGINES
	//like a received NRPN 98: the sound engine switches, then the UI applies the switch rules
	MidiMsg m = { 0 };
	m.status = MIDI_CC2;
	m.data1 = PAR_SLOT_ENGINE - 128;
	m.data2 = (uint8_t)(slot * 4 + engine);
#ifdef SLOT_ENGINE_EXT_BASE
	if(engine >= 4)	//engines added later: 24 + slot + 6*(engine-4)
		m.data2 = (uint8_t)(SLOT_ENGINE_EXT_BASE + slot + NUM_VOICE_SLOTS * (engine - 4));
#endif
	midiParser_ccHandler(m, 1, 0, 0.f);
	if(voiceSlots[slot].engine != engine)
	{
		printf("NRPN 98: slot %u didn't get engine %u\n", slot + 1, engine);
		nrpnFail = 1;
	}
	kitEngines_assign(slot, engine);
#else
	slot_setEngine(slot, engine);
#endif
}

#ifdef HAVE_KIT_ENGINES
//Voice level checks render a copy of a slot's voice directly (no mixer, FX or
//other voices), so every run starts from the same state (oscillator phases,
//noise sequence) and only the voice itself is measured.
static void voiceTrigger(VoiceSlot* c, uint8_t slot, uint8_t second)
{
	switch(c->engine)
	{
	case ENGINE_SNARE:	Snare_trigger(&c->u.snare, 127, 60);			break;
	case ENGINE_CYMBAL:	Cymbal_trigger(&c->u.cymbal, 127, 60);			break;
	case ENGINE_HIHAT:	HiHat_trigger(&c->u.hat, 127, second, 60);		break;
#ifdef HAVE_ENGINE_MODAL
	case ENGINE_MODAL:	Modal_trigger(&c->u.modal, 127, 60);			break;
#endif
	default:			Drum_trigger(&c->u.drum, 127, 60);				break;
	}
	if(slot == NUM_VOICE_SLOTS - 1) c->u.c.oscVolEg.decay = c->decay[second];	//as slot_trigger()
}

//render blocks; returns a hash of the output, *len = number of blocks with sound
static uint32_t voiceRender(VoiceSlot* c, int blocks, int* len)
{
	int16_t buf[OUTPUT_DMA_SIZE];
	uint32_t h = 2166136261u;
	int last = -1;
	for(int b = 0; b < blocks; b++)
	{
		SVF_recalcFreq(&c->u.c.filter);
		switch(c->engine)
		{
		case ENGINE_SNARE:	Snare_calcAsync(&c->u.snare);	Snare_calcSyncBlock(&c->u.snare, buf, OUTPUT_DMA_SIZE);		break;
		case ENGINE_CYMBAL:	Cymbal_calcAsync(&c->u.cymbal);	Cymbal_calcSyncBlock(&c->u.cymbal, buf, OUTPUT_DMA_SIZE);	break;
		case ENGINE_HIHAT:	HiHat_calcAsync(&c->u.hat);		HiHat_calcSyncBlock(&c->u.hat, buf, OUTPUT_DMA_SIZE);		break;
#ifdef HAVE_ENGINE_MODAL
		case ENGINE_MODAL:	Modal_calcAsync(&c->u.modal);	Modal_calcSyncBlock(&c->u.modal, buf, OUTPUT_DMA_SIZE);	break;
#endif
		default:			calcDrumVoiceAsync(&c->u.drum);	calcDrumVoiceSyncBlock(&c->u.drum, buf, OUTPUT_DMA_SIZE);	break;
		}
		h = fnv(buf, sizeof(buf)) ^ h * 16777619u;
		for(int i = 0; i < OUTPUT_DMA_SIZE; i++) if(abs(buf[i]) > 32) last = b;
	}
	if(len) *len = last + 1;
	return h;
}

static uint32_t slotSoundHash(uint8_t slot)
{
	static VoiceSlot c;
	c = voiceSlots[slot];
	hwRngState = 0x12345678;
	voiceTrigger(&c, slot, 0);
	return voiceRender(&c, 200, NULL);
}

//slot 6: track 7 must use decay B (longer here) and cut a sounding track 7 the
//other way round: track 6 after track 7 ends no later than track 6 alone
static int decayTest(void)
{
	static VoiceSlot c;
	int lenA, lenB, lenCut;
	const uint8_t slot = NUM_VOICE_SLOTS - 1;
	c = voiceSlots[slot]; hwRngState = 0x12345678;
	voiceTrigger(&c, slot, 0); voiceRender(&c, 3000, &lenA);
	c = voiceSlots[slot]; hwRngState = 0x12345678;
	voiceTrigger(&c, slot, 1); voiceRender(&c, 3000, &lenB);
	c = voiceSlots[slot]; hwRngState = 0x12345678;
	voiceTrigger(&c, slot, 1); voiceRender(&c, 5, NULL);
	voiceTrigger(&c, slot, 0); voiceRender(&c, 3000, &lenCut);
	printf("  slot 6 decay A %d, B %d, B cut by A %d", lenA, lenB, lenCut);
	return !(lenB > lenA && lenCut <= lenA);
}

//every engine specific parameter of a slot must change the sound of the engine
//the slot runs, except the roles that engine doesn't have
static int roleTest(int round)
{
	int fail = 0;
	printf("  roles (x = changes the sound):");
	for(uint8_t s = 0; s < NUM_VOICE_SLOTS; s++)
	{
		const uint8_t engine = voiceSlots[s].engine;
		printf("  %d:", s + 1);
		//an active setting first, so that turning one role to 0 must change the
		//sound: roles 0-5 at 100 (FM amount > 0, waveform PWM, ...), role 6 at 1
		//(mix mode on, 1 repeat; many repeats can silence a short attack), and
		//the slot's PWM at 64 (PWM at pulse width 0 is silent) and its main
		//oscillator a sine (a noise carrier ignores the FM modulators)
		static const uint8_t oscWave[NUM_VOICE_SLOTS] = { PAR_OSC_WAVE_DRUM1, PAR_OSC_WAVE_DRUM2, PAR_OSC_WAVE_DRUM3, PAR_OSC_WAVE_SNARE, PAR_WAVE1_CYM, PAR_WAVE1_HH };
		uint8_t saved[NUM_SLOT_ROLES];
		const uint8_t savedPwm = activeParameters[PAR_PWM_1 + s];
		const uint8_t savedWave = activeParameters[oscWave[s]];
		sendParam(PAR_PWM_1 + s, 64);
		sendParam(oscWave[s], SINE);
		for(uint8_t role = 0; role < NUM_SLOT_ROLES; role++)
		{
			saved[role] = activeParameters[slot_rolePar[s][role]];
			sendParam(slot_rolePar[s][role], role == 6 ? 1 : 100);
		}
		for(uint8_t role = 0; role < NUM_SLOT_ROLES; role++)
		{
			const uint8_t par = slot_rolePar[s][role];
			const uint32_t a = slotSoundHash(s);
			sendParam(par, 0);
			const uint32_t b = slotSoundHash(s);
			sendParam(par, role == 6 ? 1 : 100);
			const int unused = (engine == ENGINE_SNARE && role == 0) || (engine == ENGINE_HIHAT && role == 6);
			printf("%c", a != b ? 'x' : '.');
			if((a != b) == unused)
			{
				fail = 1;
			}
		}
		for(uint8_t role = 0; role < NUM_SLOT_ROLES; role++)
		{
			sendParam(slot_rolePar[s][role], saved[role]);
		}
		sendParam(PAR_PWM_1 + s, savedPwm);
		sendParam(oscWave[s], savedWave);
	}
	printf("\n");
	(void)round;
	return fail;
}
#endif

#ifdef HAVE_KIT_ENGINES
//the engine block in kit files: round trip, and stock engines for anything else
static int blockTest(void)
{
	static const uint8_t engines[KIT_ENGINES_SIZE] = { ENGINE_HIHAT, ENGINE_SNARE, ENGINE_DRUM, ENGINE_CYMBAL, ENGINE_DRUM, ENGINE_SNARE };
	uint8_t stock[KIT_ENGINES_SIZE], out[KIT_ENGINES_SIZE], block[32];
	int fail = 0;
	kitEngines_setStock(stock);
	const uint8_t size = kitEngines_encode(engines, block);
	kitEngines_decode(block, size, out);
	fail |= memcmp(out, engines, sizeof(out)) != 0;
	kitEngines_decode(block, (uint16_t)(size + 10), out);		//more bytes after the block
	fail |= memcmp(out, engines, sizeof(out)) != 0;
	kitEngines_decode(block, (uint16_t)(size - 1), out);		//truncated
	fail |= memcmp(out, stock, sizeof(out)) != 0;
	kitEngines_decode(block, 0, out);							//no block (stock firmware kit)
	fail |= memcmp(out, stock, sizeof(out)) != 0;
	block[1] = 'X';												//not a block
	kitEngines_decode(block, size, out);
	fail |= memcmp(out, stock, sizeof(out)) != 0;
	block[1] = 'E'; block[5] = 9;								//invalid engine: that slot stock
	kitEngines_decode(block, size, out);
	fail |= out[0] != stock[0] || memcmp(&out[1], &engines[1], NUM_VOICE_SLOTS - 1) != 0;
	//the open hi-hat's own values: round trip, older files, damaged values
	uint8_t params[END_OF_SOUND_PARAMETERS] = { 0 }, own[KIT_ENGINES_SIZE];
	memcpy(own, engines, sizeof(own)); own[6] = 9; own[7] = 72; own[8] = 60; own[9] = 30;
	const uint8_t full = kitEngines_encodeKit(own, params, block);
	kitEngines_decodeKit(block, full, out, NULL);
	fail |= full != KIT_BLOCK_SIZE || memcmp(out, own, sizeof(out)) != 0;
	block[4] = 12; kitEngines_decodeKit(block, 17, out, NULL);	//a file of an older version
	fail |= memcmp(out, engines, sizeof(out)) != 0;
	block[4] = 16; block[18] = 200; kitEngines_decodeKit(block, full, out, NULL);
	fail |= memcmp(out, engines, sizeof(out)) != 0;
	printf("engine block in kit files: %s\n", fail ? "FAILED" : "ok");
	return fail;
}

#if KIT_ENGINES_API >= 2
//parameter mapping between slots (menu pages and value types of switched
//slots): every parameter of a slot belongs to it and maps back and forth
static int mapTest(void)
{
	int fail = 0;
	for(uint16_t par = 1; par < END_OF_SOUND_PARAMETERS; par++)
	{
		const uint8_t slot = kitEngines_slotOfParam(par);
		if(slot >= NUM_VOICE_SLOTS)
			continue;
#ifdef PAR_SMP_LEN_1
		if(par == PAR_SMP_LEN_1 || par == PAR_SMP_LEN_2 || par == PAR_SMP_LEN_3)
			continue;	//only drum 1-3 have one
#endif
		for(uint8_t to = 0; to < NUM_VOICE_SLOTS; to++)
		{
			const uint16_t mapped = kitEngines_mapParam(par, slot, to);
			const uint16_t back = kitEngines_mapParam(mapped, to, slot);
			const uint16_t expect = (par == PAR_VELOD6_OPEN && to != slot) ? PAR_VELOD6_CLOSED : par;	//decay B -> decay
			if(kitEngines_slotOfParam(mapped) != to || back != expect)
			{
				printf("  map: par %u slot %u -> %u gives %u, back %u\n", par, slot + 1, to + 1, mapped, back);
				fail = 1;
			}
		}
	}
	printf("parameter mapping between slots: %s\n", fail ? "FAILED" : "ok");
	return fail;
}
#endif
#endif

#if KIT_ENGINES_API >= 3
//loading a voice from another kit (LOAD + voice): the slot gets the other kit's
//values and engine, the other voices stay as they are, the LFO target only
//comes along if that LFO modulated the voice itself
static int loadVoiceTest(void)
{
	static uint8_t kit[END_OF_SOUND_PARAMETERS], before[END_OF_SOUND_PARAMETERS];
	int fail = 0, peak, nan = 0;
	for(uint8_t slot = 0; slot < NUM_VOICE_SLOTS; slot++)
	{
		for(uint8_t engine = 0; engine < NUM_ENGINES; engine++)
		{
			loadKit(0);
			kitEngines_setStock(kitEngines);
			kitEngines_apply();
			for(uint16_t par = 1; par < END_OF_SOUND_PARAMETERS; par++)
				kit[par] = skipParam(par) ? 0 : randomValue(par);
			const uint8_t lfoOnItself = (slot + engine) % 2;
			kit[PAR_VOICE_LFO1 + slot] = lfoOnItself ? slot + 1 : (slot + 1) % NUM_VOICE_SLOTS + 1;
			kit[PAR_TARGET_LFO1 + slot] = pgm_read_byte(&modTargetVoiceOffsets[kit[PAR_VOICE_LFO1 + slot] - 1].start) + 2;
			kit[PAR_VEL_DEST_1 + slot] = pgm_read_byte(&modTargetVoiceOffsets[slot].start) + 1;
			memcpy(before, activeParameters, sizeof(before));

			kitEngines_loadVoice(slot, engine, kit);

			int bad = voiceSlots[slot].engine != engine || kitEngines[slot] != engine;
			for(uint16_t par = 1; par < END_OF_SOUND_PARAMETERS; par++)
			{
				const uint8_t owner = kitEngines_slotOfParam(par);
				if(par == PAR_TARGET_LFO1 + slot)
					bad |= activeParameters[par] != (lfoOnItself ? kit[par] : 0);
				else if(par == PAR_VOICE_LFO1 + slot)
					bad |= activeParameters[par] != slot + 1;
				else if(owner == slot)
					bad |= activeParameters[par] != kit[par];
				else if(!(par >= PAR_TARGET_LFO1 && par <= PAR_TARGET_LFO6) && !(par >= PAR_VEL_DEST_1 && par <= PAR_VEL_DEST_6))
					bad |= activeParameters[par] != before[par];	//other voices (their targets may be turned off)
			}
			voiceControl_noteOn(slot, 60, 127);
			bad |= renderSound(800, &peak, &nan) == 0 && kit[PAR_VOL1 + slot] > 10;
			if(bad)
			{
				printf("  load voice: slot %u engine %u FAILED\n", slot + 1, engine);
				fail = 1;
			}
		}
	}
	printf("load voice from another kit: %s\n", fail || nan ? "FAILED" : "ok");
	return fail || nan;
}
#endif

//every slot gets every engine: each track must sound, track 7 must use decay B,
//track 6 must cut track 7, and the engine specific parameters must reach the engine
static int engineTest(void)
{
	static const char* const names[NUM_ENGINES] = { "drum", "snare", "cymbal", "hihat",
#ifdef HAVE_ENGINE_MODAL
			"modal",
#endif
	};
	int fail = 0, peak, nan = 0;
#if KIT_ENGINES_API >= 3
	fail |= loadVoiceTest();
#endif
	//pitch EG slope 127 made the EG output NaN and stopped the oscillator
	{
		loadKit(0);
		sendParam(PAR_PITCH_SLOPE1, 127);
		sendParam(PAR_MODAMNT1, 100);
		renderSound(400, &peak, &nan);
		voiceControl_noteOn(0, 60, 127);
		const int len = renderSound(800, &peak, &nan);
		const int bad = len == 0 || isnan(voiceSlots[0].u.drum.oscPitchEg.value) || isnan(voiceSlots[0].u.drum.osc.pitchMod);
		printf("pitch EG slope 127: %s\n", bad ? "FAILED" : "ok");
		fail |= bad;
	}
#ifdef HAVE_KIT_ENGINES
	fail |= blockTest();
#if KIT_ENGINES_API >= 2
	fail |= mapTest();
#endif
#endif
	for(int round = 0; round < NUM_ENGINES; round++)
	{
#ifdef HAVE_KIT_ENGINES
		kitEngines_setStock(kitEngines);	//like loading a stock kit
		kitEngines_apply();
#endif
		loadKit(0);
		for(uint8_t v = 0; v < 6; v++)
		{
			sendTarget(FRONT_CC_LFO_TARGET, v, 0);
			sendTarget(FRONT_CC_VELO_TARGET, v, 0);
		}
		for(uint8_t s = 0; s < NUM_VOICE_SLOTS; s++)
		{
			switchEngine(s, (s + round) % NUM_ENGINES);
		}
		sendParam(PAR_VELOD6_CLOSED, 40);
		sendParam(PAR_VELOD6_OPEN, 90);
		renderSound(400, &peak, &nan);

		printf("round %d:", round);
		int len[7];
		for(uint8_t track = 0; track < 7; track++)
		{
			voiceControl_noteOn(track, 60, 127);
			len[track] = renderSound(1500, &peak, &nan);
			printf("  %d %s %d/%d", track + 1, names[voiceSlots[track < 6 ? track : 5].engine], len[track], peak);
			if(len[track] == 0) fail = 1;
		}
		printf("\n");
#ifdef HAVE_KIT_ENGINES
		fail |= decayTest();
		fail |= roleTest(round);
#endif
	}
	if(nan) printf("NaN in a voice\n");
	fail |= nrpnFail;
	printf(fail || nan ? "ENGINE TEST FAILED\n" : "engine test passed\n");
	return fail || nan;
}
#endif

//---------------------------------------------------------------- randomizer
#if defined(HAVE_KIT_ENGINES) && __has_include("Preset/Randomizer.h")
#include "Preset/Randomizer.h"
#include "Soundengine/Sequencer/sequencer.h"
#define HAVE_RANDOMIZER 1

static int cmpInt(const void* a, const void* b) { return *(const int*)a - *(const int*)b; }

//level and length of every voice of the active kit, each on its own
static void measureKit(int peak[7], int len[7], int* nan)
{
	int p;
	for(uint8_t track = 0; track < 7; track++)
	{
		renderSound(60, &p, nan);
		voiceControl_noteOn(track, 63, 127);
		len[track] = renderSound(2200, &peak[track], nan);
		slot_setEngine(track < 6 ? track : 5, kitEngines[track < 6 ? track : 5]);
	}
}

static void sendActiveKit(void)
{
	kitEngines_apply();
	for(uint16_t par = 0; par < END_OF_SOUND_PARAMETERS; par++)
		if(!skipParam(par)) sendParam(par, activeParameters[par]);
	for(uint8_t v = 0; v < 6; v++)
	{
		sendTarget(FRONT_CC_LFO_TARGET, v, (uint8_t)modTargets[activeParameters[PAR_TARGET_LFO1+v]].param);
		sendTarget(FRONT_CC_VELO_TARGET, v, (uint8_t)modTargets[activeParameters[PAR_VEL_DEST_1+v]].param);
	}
}

static int randomKits(const char* title, const char* file, int count, int modal)
{
	static int peaks[7][2000], lens[7][2000];
	int nan = 0, fail = 0, quiet[7] = { 0 };
	FILE* f = file ? fopen(file, "rb") : NULL;
	uint8_t raw[255];
	int n = 0;
	const uint32_t tables = tablesHash();
	for(; n < count; n++)
	{
		if(f)
		{
			if(fread(raw, 255, 1, f) != 1) break;
			kitEngines_setStock(kitEngines);
			memcpy(activeParameters, raw + 8, 247);
		}
		else
		{
			kitEngines_setStock(kitEngines);
			if(modal) for(uint8_t s = 0; s < 6; s++) kitEngines[s] = ENGINE_MODAL;
			for(uint16_t par = 0; par < END_OF_SOUND_PARAMETERS; par++)
				activeParameters[par] = par < INIT_KIT_SIZE - 8 ? initKit[8 + par] : 0;
			kitEngines_apply();
			randomizer_kit(0x3f);
			for(uint16_t par = 0; par < END_OF_SOUND_PARAMETERS; par++)
			{
				uint8_t min, max;
				if(skipParam(par) || kitEngines_slotOfParam(par) >= NUM_VOICE_SLOTS || kitEngines_rolePar2Slot(par) < NUM_VOICE_SLOTS) continue;
				harness_valueRange(par, &min, &max);
				if(activeParameters[par] < min || activeParameters[par] > max)
				{
					printf("parameter %u = %u outside %u-%u\n", par, activeParameters[par], min, max);
					fail = 1;
				}
			}
		}
		for(uint8_t s = 0; s < 6; s++) activeParameters[PAR_AUDIO_OUT1 + s] = 0;	//no FX
		sendActiveKit();
		int peak[7], len[7];
		measureKit(peak, len, &nan);
		for(int t = 0; t < 7; t++)
		{
			peaks[t][n] = peak[t]; lens[t][n] = len[t];
			if(peak[t] < 1000) quiet[t]++;
		}
	}
	if(f) fclose(f);
	printf("%s (%d kits)\n", title, n);
	for(int t = 0; t < 7; t++)
	{
		qsort(peaks[t], n, sizeof(int), cmpInt); qsort(lens[t], n, sizeof(int), cmpInt);
		const double ms = OUTPUT_DMA_SIZE * 1000. / 44100.;
		printf("  voice %d  peak 5%% %5d  50%% %5d  95%% %5d   ms 5%% %4.0f  50%% %4.0f  95%% %4.0f   nearly silent %d\n", t + 1,
				peaks[t][n/20], peaks[t][n/2], peaks[t][n*19/20], lens[t][n/20]*ms, lens[t][n/2]*ms, lens[t][n*19/20]*ms, quiet[t]);
	}
	if(nan) printf("NaN in a voice\n");
	if(tablesHash() != tables) { printf("tables overwritten\n"); fail = 1; }
	return fail || nan;
}

static int randomPatterns(void)
{
	static PatternSet before;
	int fail = 0;
	double hits[3] = { 0 }, kept[3] = { 0 }, flams[3] = { 0 }, probs[3] = { 0 };
	const uint8_t vars[3] = { 10, 40, 100 };
	for(int v = 0; v < 3; v++) for(int round = 0; round < 3000; round++)
	{
		int start = 0, same = 0, end = 0;
		for(unsigned i = 0; i < sizeof(seq_patternSet); i++) ((uint8_t*)&seq_patternSet)[i] = 0;
		for(int t = 0; t < 7; t++)
		{
			seq_patternSet.length[3][t] = (uint8_t)(round % 5 == 0 ? rnd(65) : 16 * (1 + rnd(4)));
			for(int s = 0; s < 64; s++)
			{
				Step* st = &seq_patternSet.seq_subStepPattern[3][t][s];
				st->volume = 0x80 | 100; st->prob = 100; st->note = (uint8_t)(40 + t); st->param1Nr = st->param2Nr = 0xff;
				seq_patternSet.seq_stepTiming[3][t][s].shift = 7;
				if(t != 6 && (rnd(4) == 0 || s == 0)) seq_patternSet.seq_mainSteps[s/16][3][t] |= (uint16_t)(1 << (s % 16));
			}
		}
		before = seq_patternSet;
		const uint8_t mask = (uint8_t)rnd(128);
		const uint8_t amounts[4] = { vars[v], 30, 15, 15 };
		const uint8_t changed = randomizer_varyPattern(3, mask, amounts);
		if(changed != ((mask & 0x3f) != 0)) { printf("wrong result\n"); fail = 1; }
		for(int p = 0; p < NUM_PATTERN; p++) for(int t = 0; t < 7; t++)
		{
			const int mayChange = p == 3 && (mask & (1 << t)) && t != 6;
			const int len = before.length[p][t] ? before.length[p][t] : 16;
			int count = 0;
			for(int s = 0; s < 64; s++)
			{
				const int a = (before.seq_mainSteps[s/16][p][t] >> (s%16)) & 1, b = (seq_patternSet.seq_mainSteps[s/16][p][t] >> (s%16)) & 1;
				const Step* st = &seq_patternSet.seq_subStepPattern[p][t][s];
				const int diff = a != b || memcmp(&before.seq_subStepPattern[p][t][s], st, sizeof(Step))
					|| memcmp(&before.seq_stepTiming[p][t][s], &seq_patternSet.seq_stepTiming[p][t][s], 1) || before.arp[p][t][s] != seq_patternSet.arp[p][t][s];
				if(diff && (!mayChange || s >= len)) { printf("changed locked track or step behind the end\n"); return 1; }
				if(!mayChange) continue;
				if(s < len) { start += a; same += a && b; end += b; count += b; }
				if(b && s < len)
				{
					if(!(st->volume & 0x80) || (st->volume & 0x7f) < 25 || st->prob < 45 || st->prob > 100 || st->note != 40 + t
						|| seq_patternSet.seq_stepTiming[p][t][s].flam > 5 || seq_patternSet.seq_stepTiming[p][t][s].shift != 7
						|| (seq_patternSet.arp[p][t][s] & ARP_CHORD_MASK) >= ARP_NUM_CHORDS) { printf("bad step\n"); return 1; }
					flams[v] += seq_patternSet.seq_stepTiming[p][t][s].flam != 0; probs[v] += st->prob < 100;
				}
			}
			if(mayChange && count == 0) { printf("track became empty\n"); fail = 1; }
			if(before.length[p][t] != seq_patternSet.length[p][t]) { printf("length changed\n"); fail = 1; }
		}
		hits[v] += start ? (double)end / start : 1; kept[v] += start ? (double)same / start : 1;
		if(start) { flams[v] += 0; }
	}
	for(int v = 0; v < 3; v++) printf("var %3d: hits %.0f%% of before, %.0f%% of the original hits in place\n", vars[v], hits[v]/30, kept[v]/30);
	//many rolls in a row must not empty or fill the pattern
	const uint8_t amounts[4] = { 40, 30, 15, 15 };
	int c0 = 0, c1 = 0, fl = 0, pr = 0;
	for(int b = 0; b < 4; b++) for(int t = 0; t < 7; t++) { seq_patternSet.seq_mainSteps[b][0][t] = 0x1111; seq_patternSet.length[0][t] = 64; c0 += 4; }
	for(int t = 0; t < 7; t++) for(int s = 0; s < 64; s++) { seq_patternSet.seq_subStepPattern[0][t][s].prob = 100; seq_patternSet.seq_subStepPattern[0][t][s].volume = 0xff; }
	for(int i = 0; i < 100; i++) randomizer_varyPattern(0, 0x7f, amounts);
	for(int t = 0; t < 7; t++) for(int s = 0; s < 64; s++) if((seq_patternSet.seq_mainSteps[s/16][0][t] >> (s%16)) & 1)
		{ c1++; fl += seq_patternSet.seq_stepTiming[0][t][s].flam != 0; pr += seq_patternSet.seq_subStepPattern[0][t][s].prob < 100; }
	printf("100 rolls in a row: %d hits -> %d, %d with flam, %d with probability\n", c0, c1, fl, pr);
	return fail;
}

//new patterns for one track: nothing else changes, never empty, the length stays
static int newTracks(void)
{
	static PatternSet before;
	const uint8_t amounts[4] = { 40, 30, 15, 15 };
	int hist[7][16] = { 0 }, total[7] = { 0 };
	for(int round = 0; round < 14000; round++)
	{
		const int t = round % 7, len = round % 4 ? 16 << rnd(3) : 1 + rnd(64);
		for(unsigned i = 0; i < sizeof(PatternSet); i++) ((uint8_t*)&seq_patternSet)[i] = (uint8_t)rnd(256);
		for(int k = 0; k < 7; k++) seq_patternSet.length[2][k] = (uint8_t)len;
		if(round % 3 == 0) for(int b = 0; b < 4; b++) seq_patternSet.seq_mainSteps[b][2][t] = 0;	//empty track
		for(int st = 0; st < 64; st++) seq_patternSet.seq_subStepPattern[2][t][st].note &= 0x7f;
		before = seq_patternSet;
		randomizer_newTrack(2, (uint8_t)t, amounts);
		int hits = 0;
		for(int st = 0; st < 64; st++)
		{
			const int on = (seq_patternSet.seq_mainSteps[st/16][2][t] >> (st%16)) & 1;
			if(st < len)
			{
				const Step* p = &seq_patternSet.seq_subStepPattern[2][t][st];
				hits += on; if(len >= 16 && st < 16) hist[t][st] += on;
				if(!(p->volume & 0x80) || (p->volume & 0x7f) < 60 || p->prob < 45 || p->prob > 100 || p->note > 127 || p->param1Nr != 0xff || p->param2Nr != 0xff
					|| seq_patternSet.seq_stepTiming[2][t][st].flam > 5 || seq_patternSet.seq_stepTiming[2][t][st].shift != 7
					|| (seq_patternSet.arp[2][t][st] & ARP_CHORD_MASK) >= ARP_NUM_CHORDS) { printf("new track: bad step\n"); return 1; }
				before.seq_subStepPattern[2][t][st] = *p;
				before.seq_stepTiming[2][t][st] = seq_patternSet.seq_stepTiming[2][t][st];
				before.arp[2][t][st] = seq_patternSet.arp[2][t][st];
				before.seq_mainSteps[st/16][2][t] = (uint16_t)((before.seq_mainSteps[st/16][2][t] & ~(1 << (st%16))) | (on << (st%16)));
			}
		}
		if(hits == 0) { printf("new track is empty\n"); return 1; }
		if(memcmp(&before, &seq_patternSet, sizeof(PatternSet))) { printf("new track: changed something else\n"); return 1; }
		if(len >= 16) total[t]++;
	}
	for(int t = 0; t < 7; t++) { printf("new track %d, hits per step in %%:", t + 1); for(int i = 0; i < 16; i++) printf(" %3d", hist[t][i]*100/total[t]); printf("\n"); }
	return 0;
}

static int randomTest(const char* kits)
{
	const int KITS = getenv("KITS") ? atoi(getenv("KITS")) : 200;
	if(getenv("SEED")) randomizer_seed((uint32_t)atoi(getenv("SEED")) * 2654435761u);
	int fail = 0;
	if(kits) randomKits("real kits", kits, 2000, 0);
	fail |= randomKits("random kits", NULL, KITS, 0);
	fail |= randomKits("random kits, all modal", NULL, KITS/4, 1);
	fail |= randomPatterns();
	fail |= newTracks();
	printf(fail ? "RANDOMIZER TEST FAILED\n" : "randomizer test passed\n");
	return fail;
}
#endif

//---------------------------------------------------------------- kit files, user samples
#ifdef HAVE_KIT_ENGINES
//plays kit files (.SND) with dense triggers and writes the output: two trees must match
static int kitFiles(const char* out, char** files, int n)
{
	int16_t output[OUTPUT_DMA_SIZE * 2], output2[OUTPUT_DMA_SIZE * 2];
	FILE* o = fopen(out, "wb");
	int waves = 0, lens = 0;
	for(int k = 0; k < n; k++)
	{
		uint8_t raw[8 + 247 + 32] = { 0 };
		FILE* f = fopen(files[k], "rb");
		const int len = f ? (int)fread(raw, 1, sizeof(raw), f) : 0;
		if(f) fclose(f);
		if(len < 255) { printf("%s: too short\n", files[k]); return 1; }
		memcpy(activeParameters, raw + 8, 247);
		kitEngines_decodeKit(raw + 255, (uint16_t)(len - 255), kitEngines, activeParameters);
		static const uint8_t osc[6] = { PAR_OSC_WAVE_DRUM1, PAR_OSC_WAVE_DRUM2, PAR_OSC_WAVE_DRUM3, PAR_OSC_WAVE_SNARE, PAR_WAVE1_CYM, PAR_WAVE1_HH };
		for(int i = 0; i < 6; i++) if(activeParameters[osc[i]] > 5) { waves++; printf("%s: voice %d waveform %d\n", files[k], i+1, activeParameters[osc[i]]); }
		if(activeParameters[PAR_UNUSED_1] || activeParameters[PAR_UNUSED_2] || activeParameters[PAR_UNUSED_5]) lens++;
		sendActiveKit();
		for(int b = 0; b < 3000; b++)
		{
			for(uint8_t t = 0; t < 7; t++)
				if(rnd(90) == 0) voiceControl_noteOn(t, (uint8_t)(rnd(3) ? 60 : 36 + rnd(48)), (uint8_t)(1 + rnd(127)));
			mixer_calcNextSampleBlock(output, output2);
			fwrite(output, sizeof(output), 1, o);
			fwrite(output2, sizeof(output2), 1, o);
		}
	}
	fclose(o);
	printf("%d kits, voices with a waveform beyond the built-in ones: %d, kits with a value in the sample length bytes: %d\n", n, waves, lens);
	return 0;
}
#endif
#if __has_include("SampleRom/sampleFlash.h")
#include "SampleRom/sampleFlash.h"
void samples_init(const char* root);
#define HAVE_SAMPLES 1
int samplesTest(void);
#endif

//1 = limiter, 0 = stock mix (OpenElixir-02 config "lim"); weak: older trees don't have it
extern uint8_t mixer_limiterOn __attribute__((weak));
//1 = wavetable rows by octave, 0 = stock rows (OpenElixir-02 config "wtf"); weak like above
extern uint8_t osc_wavetableOctaves __attribute__((weak));

//---------------------------------------------------------------- main
int main(int argc, char** argv)
{
	//--no-limiter: render with the stock mix (compare with trees before the 32-bit mix)
	//--octave-tables: wavetable rows by octave also below 440 Hz
	while(argc >= 3 && (strcmp(argv[1], "--no-limiter") == 0 || strcmp(argv[1], "--octave-tables") == 0))
	{
		if(strcmp(argv[1], "--no-limiter") == 0 && &mixer_limiterOn)
			mixer_limiterOn = 0;
		if(strcmp(argv[1], "--octave-tables") == 0 && &osc_wavetableOctaves)
			osc_wavetableOctaves = 1;
		argv++;
		argc--;
	}
#ifdef HAVE_VOICE_SLOTS
#ifdef ARP_SLIDE_SHIFT
	int slideTest(void);
	if(argc >= 2 && strcmp(argv[1], "--slide") == 0)
	{
		mapPeripherals();
#ifdef HAVE_SAMPLES
		samples_init("/nonexistent");
#endif
		for(int i = 0; i < 6; i++) faders[i] = 1.f;
		setJackSwitches(0xf);
		soundengine_init();
		loadKit(0);
		return slideTest();
	}
#endif
#ifdef OSC_PITCH_ALL_OFF
	int pitchTest(const char* wavOut);
	if(argc >= 2 && strcmp(argv[1], "--pitch") == 0)
	{
		mapPeripherals();
#ifdef HAVE_SAMPLES
		samples_init("/nonexistent");
#endif
		for(int i = 0; i < 6; i++) faders[i] = 1.f;
		setJackSwitches(0xf);
		soundengine_init();
		loadKit(0);
		return pitchTest(argc > 2 ? argv[2] : NULL);
	}
#endif
	if(argc == 2 && strcmp(argv[1], "--engines") == 0)
	{
		mapPeripherals();
#ifdef HAVE_SAMPLES
		samples_init("/nonexistent");
#endif
		for(int i = 0; i < 6; i++) faders[i] = 1.f;
		setJackSwitches(0xf);
		soundengine_init();
		return engineTest();
	}
#endif
#ifdef HAVE_SAMPLES
	//SAMPLES=<folder with a SAMPLES folder>: loaded for any of the tests
	mapPeripherals();
	samples_init(getenv("SAMPLES") ? getenv("SAMPLES") : "/nonexistent");
	if(getenv("SAMPLES")) { sampleFlash_importAtBoot(); extern uint8_t menu_numSamples; sampleFlash_init(); menu_numSamples = sampleFlash_getCount(); printf("%d samples\n", menu_numSamples); }
	if(argc == 2 && strcmp(argv[1], "--hits") == 0)
	{
		for(int i = 0; i < 6; i++) faders[i] = 1.f;
		setJackSwitches(0xf);
		soundengine_init();
		int randomHitsTest(void (*)(void));
		return randomHitsTest((void (*)(void))sendActiveKit);
	}
	if(argc == 2 && strcmp(argv[1], "--samples") == 0)
	{
		for(int i = 0; i < 6; i++) faders[i] = 1.f;
		setJackSwitches(0xf);
		soundengine_init();
		return samplesTest();
	}
#endif
#ifdef HAVE_KIT_ENGINES
	if(argc >= 4 && strcmp(argv[1], "--kits") == 0)
	{
		mapPeripherals();
		for(int i = 0; i < 6; i++) faders[i] = 1.f;
		setJackSwitches(0xf);
		soundengine_init();
		return kitFiles(argv[2], argv + 3, argc - 3);
	}
#endif
#ifdef HAVE_RANDOMIZER
	if(argc >= 2 && strcmp(argv[1], "--random") == 0)
	{
		mapPeripherals();
		for(int i = 0; i < 6; i++) faders[i] = 1.f;
		setJackSwitches(0xf);
		soundengine_init();
		return randomTest(argc > 2 ? argv[2] : NULL);
	}
#endif
	if(argc != 2)
	{
		fprintf(stderr, "usage: %s [--no-limiter] [--octave-tables] <output file> | --engines\n", argv[0]);
		return 2;
	}
	mapPeripherals();
	FILE* out = fopen(argv[1], "wb");
	if(!out)
	{
		perror(argv[1]);
		return 2;
	}

	for(int i = 0; i < 6; i++) faders[i] = 1.f;
	setJackSwitches(0xf);
	soundengine_init();

	int16_t output[OUTPUT_DMA_SIZE * 2];
	int16_t output2[OUTPUT_DMA_SIZE * 2];

	const uint32_t tables = tablesHash();
	for(int kit = 0; kit < NUM_KITS; kit++)
	{
		loadKit(kit);
		uint32_t hash = 2166136261u;
		for(int block = 0; block < BLOCKS_PER_KIT; block++)
		{
			//triggers: dense, every track, random notes and velocities
			for(uint8_t track = 0; track < 7; track++)
			{
				if(rnd(8) == 0)
				{
					voiceControl_noteOn(track, (uint8_t)(24 + rnd(72)), (uint8_t)(1 + rnd(127)));
				}
			}
			//parameter changes while voices sound (knob turns)
			if(kit > 0 && rnd(4) == 0)
			{
				uint16_t par;
				do { par = (uint16_t)rnd(END_OF_SOUND_PARAMETERS); } while(skipParam(par));
				sendParam(par, randomValue(par));
			}

			mixer_calcNextSampleBlock(output, output2);
			fwrite(output, sizeof(output), 1, out);
			fwrite(output2, sizeof(output2), 1, out);
			for(unsigned i = 0; i < sizeof(output) / 2; i++)
			{
				hash = (hash ^ (uint16_t)output[i]) * 16777619u;
				hash = (hash ^ (uint16_t)output2[i]) * 16777619u;
			}
		}
		printf("kit %2d %08x\n", kit, hash);
		if(tablesHash() != tables)
		{
			fprintf(stderr, "kit %d: constant tables in DTCM were overwritten (out-of-bounds write)\n", kit);
			return 3;
		}
	}
	fclose(out);
	return 0;
}
