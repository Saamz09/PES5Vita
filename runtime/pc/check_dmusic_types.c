/* Vérification à la compilation : les structures de host_dmusic_types.h (synthétiseur
 * portable) ont la même disposition que celles des en-têtes de Windows (MinGW). Rien à
 * l'exécution : ce fichier ne fait qu'échouer à la compilation en cas d'écart. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <dmusici.h>
#include <dmdls.h>

#define HD(n) hd_##n
#include "host_dmusic_types.h"

#define SAME(T, f) \
    _Static_assert(offsetof(T, f) == offsetof(hd_##T, f) && sizeof(((T *)0)->f) == sizeof(((hd_##T *)0)->f), \
                   #T "." #f)
#define SIZE(T) _Static_assert(sizeof(T) == sizeof(hd_##T), "sizeof " #T)

SAME(DMUS_DOWNLOADINFO, dwDLType); SAME(DMUS_DOWNLOADINFO, dwDLId); SAME(DMUS_DOWNLOADINFO, dwNumOffsetTableEntries);
SIZE(DMUS_DOWNLOADINFO);
SAME(DMUS_INSTRUMENT, ulPatch); SAME(DMUS_INSTRUMENT, ulFirstRegionIdx); SAME(DMUS_INSTRUMENT, ulGlobalArtIdx);
SIZE(DMUS_INSTRUMENT);
SAME(DMUS_REGION, RangeKey); SAME(DMUS_REGION, RangeVelocity); SAME(DMUS_REGION, usKeyGroup);
SAME(DMUS_REGION, ulRegionArtIdx); SAME(DMUS_REGION, ulNextRegionIdx); SAME(DMUS_REGION, WaveLink);
SAME(DMUS_REGION, WSMP); SAME(DMUS_REGION, WLOOP); SIZE(DMUS_REGION);
SAME(WAVELINK, ulTableIndex);
SAME(WSMPL, usUnityNote); SAME(WSMPL, sFineTune); SAME(WSMPL, lAttenuation); SAME(WSMPL, cSampleLoops);
SAME(WLOOP, ulType); SAME(WLOOP, ulStart); SAME(WLOOP, ulLength);
SAME(DMUS_ARTICPARAMS, VolEG); SIZE(DMUS_ARTICPARAMS);
SAME(DMUS_VEGPARAMS, tcAttack); SAME(DMUS_VEGPARAMS, tcDecay); SAME(DMUS_VEGPARAMS, ptSustain); SAME(DMUS_VEGPARAMS, tcRelease);
SAME(DMUS_ARTICULATION, ulArt1Idx); SIZE(DMUS_ARTICULATION);
SAME(DMUS_ARTICULATION2, ulArtIdx); SAME(DMUS_ARTICULATION2, ulNextArtIdx); SIZE(DMUS_ARTICULATION2);
SAME(CONNECTIONLIST, cbSize); SAME(CONNECTIONLIST, cConnections); SIZE(CONNECTIONLIST);
SAME(CONNECTION, usSource); SAME(CONNECTION, usControl); SAME(CONNECTION, usDestination); SAME(CONNECTION, lScale);
SIZE(CONNECTION);
SAME(DMUS_WAVEDATA, cbSize); SAME(DMUS_WAVEDATA, byData);
SAME(DMUS_WAVE, ulWaveDataIdx); SAME(DMUS_WAVE, WaveformatEx);
SAME(WAVEFORMATEX, wFormatTag); SAME(WAVEFORMATEX, nChannels); SAME(WAVEFORMATEX, nSamplesPerSec);
SAME(WAVEFORMATEX, wBitsPerSample);
SAME(DMUS_PORTCAPS, dwSize); SAME(DMUS_PORTCAPS, dwFlags); SAME(DMUS_PORTCAPS, dwClass); SAME(DMUS_PORTCAPS, dwType);
SAME(DMUS_PORTCAPS, dwMemorySize); SAME(DMUS_PORTCAPS, dwMaxChannelGroups); SAME(DMUS_PORTCAPS, dwMaxVoices);
SAME(DMUS_PORTCAPS, dwMaxAudioChannels); SAME(DMUS_PORTCAPS, wszDescription); SIZE(DMUS_PORTCAPS);
SAME(DMUS_PMSG, dwSize); SAME(DMUS_PMSG, rtTime); SAME(DMUS_PMSG, dwPChannel); SAME(DMUS_PMSG, dwType);
SAME(DMUS_PMSG, punkUser); SIZE(DMUS_PMSG);
SAME(DMUS_NOTE_PMSG, mtDuration); SAME(DMUS_NOTE_PMSG, bVelocity); SAME(DMUS_NOTE_PMSG, bMidiValue);
SAME(DMUS_MIDI_PMSG, bStatus); SAME(DMUS_MIDI_PMSG, bByte1); SAME(DMUS_MIDI_PMSG, bByte2);
SAME(DMUS_PATCH_PMSG, byInstrument); SAME(DMUS_PATCH_PMSG, byMSB); SAME(DMUS_PATCH_PMSG, byLSB);

_Static_assert(HD_DOWNLOADINFO_INSTRUMENT == DMUS_DOWNLOADINFO_INSTRUMENT && HD_DOWNLOADINFO_WAVE == DMUS_DOWNLOADINFO_WAVE &&
               HD_DOWNLOADINFO_INSTRUMENT2 == DMUS_DOWNLOADINFO_INSTRUMENT2, "types de téléchargement");
_Static_assert(HD_PMSGT_MIDI == DMUS_PMSGT_MIDI && HD_PMSGT_NOTE == DMUS_PMSGT_NOTE && HD_PMSGT_PATCH == DMUS_PMSGT_PATCH,
               "types de messages");
_Static_assert(HD_PC_DLS == DMUS_PC_DLS && HD_PC_DLS2 == DMUS_PC_DLS2 && HD_PC_SOFTWARESYNTH == DMUS_PC_SOFTWARESYNTH &&
               HD_PC_DIRECTSOUND == DMUS_PC_DIRECTSOUND && HD_PC_AUDIOPATH == DMUS_PC_AUDIOPATH &&
               HD_PC_WAVE == DMUS_PC_WAVE && HD_PC_SHAREABLE == DMUS_PC_SHAREABLE &&
               HD_PC_SYSTEMMEMORY == DMUS_PC_SYSTEMMEMORY && HD_PC_OUTPUTCLASS == DMUS_PC_OUTPUTCLASS &&
               HD_PORT_USER_MODE_SYNTH == DMUS_PORT_USER_MODE_SYNTH, "drapeaux du port");

int host_check_dmusic_types;
