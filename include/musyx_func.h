#ifndef MUSYX_FUNC_H
#define MUSYX_FUNC_H

#include "types.h"

struct SND_HOOKS;

/* The library's bool. */
#ifdef PC_PORT
typedef _Bool SND_BOOL;
#else
typedef ulong SND_BOOL;
#endif

ulong sndFXCheck(ulong id);
SND_BOOL sndFXCtrl(ulong vid, uchar ctrl, uchar value);
SND_BOOL sndFXCtrl14(ulong vid, uchar ctrl, ushort value);
SND_BOOL sndFXKeyOff(ulong vid);
ulong sndFXStartEx(ushort fid, uchar vol, uchar pan, uchar studio);
long sndInit(uchar voices, uchar music, uchar sfx, uchar studios, ulong flags, ulong aramSize);
void sndMasterVolume(uchar volume, ushort time, uchar music, uchar fx);
void sndOutputMode(long mode);
SND_BOOL sndPopGroup(void);
SND_BOOL sndPushGroup(void *prj, ushort gid, void *samples, void *sdir, void *pool);
void sndQuit(void);
void sndSetHooks(struct SND_HOOKS *hooks);
void sndSetSampleDataUploadCallback(void *(*callback)(ulong, ulong), ulong chunkSize);
long sndStreamARAMUpdate(ulong id, ulong off1, ulong len1, ulong off2, ulong len2);
SND_BOOL sndStreamActivate(ulong id);
ulong sndStreamAllocEx(uchar prio, void *buf, ulong samples, ulong frq, uchar vol, uchar pan, uchar span, uchar auxa,
                       uchar auxb, uchar studio, ulong flags, ulong (*cb)(void *, ulong, void *, ulong, ulong),
                       ulong user, void *adpcm);
ulong sndStreamAllocLength(ulong frq, ulong flags);
void sndStreamDeactivate(ulong id);
void sndStreamFree(ulong id);
void sndStreamFrq(ulong id, ulong frq);
void sndStreamMixParameter(ulong id, uchar vol, uchar pan, uchar span, uchar auxa);
void sndStreamMixParameterEx(ulong id, uchar vol, uchar pan, uchar span, uchar auxa, uchar auxb);
void sndVolume(uchar volume, ushort time, uchar group);

#endif
