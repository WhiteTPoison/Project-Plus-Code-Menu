// Save Previous Replay. Original code by QuickLava.

#include "code_menu.h"
#include <OS/OSTime.h>
#include <stdio.h>

extern "C" {
void nteFileDataReplay_ct(void* replay, u32 heap);
void nteFileDataReplay_dt(void* replay, int shouldFree);
void nteFileDataReplay_setData(void* replay, void* data);
void nteSection_createSection(void* section, void* replay, s64 time, u32 heap, int, int);
void gfCryptoESP_run(void* crypto);
void gfFileIO_writeSDFile(void* file);
void gfPoolFree(void* p);
}

namespace Replay {
    using CodeMenu::g_menu;

    const Heaps::HeapType HEAP = Heaps::MenuInstance;

    bool s_isRequested;

    void save()
    {
        static const u32 KEY[4] = {0x4E0341DE, 0xE6BBAA41, 0x6419B3EA, 0xE8F53BD9};
        CodeMenu::Menu* m = g_menu;
        u32* crypto = m->replayCrypto;
        m->replaySection[0] = m->replaySection[1] = NULL;
        for (int i = 0; i < 4; i++) crypto[i] = KEY[i];
        crypto[6] = HEAP;
        crypto[7] = 1;

        s64 time = OSGetTime();
        nteFileDataReplay_ct(m->replay, HEAP);
        nteFileDataReplay_setData(m->replay, m->replayData + 0x100);
        nteSection_createSection(m->replaySection, m->replay, time, HEAP, 0, 0);
        u32* section = m->replaySection[0];
        crypto[4] = reinterpret_cast<u32>(section);
        crypto[5] = section[7] + 0x20;
        gfCryptoESP_run(reinterpret_cast<u8*>(crypto) - 0x340);

        OSCalendarTime now;
        OSTicksToCalendarTime(time, &now);
        sprintf(m->text, "/Project+/rp/rp_%02d%02d%02d_%02d%02d_%02d.bin", now.year % 100, now.month + 1, now.mday,
                now.hour, now.min, now.sec);
        u32* file = m->sdFile;
        file[0] = reinterpret_cast<u32>(m->text);
        file[1] = 0;
        file[2] = crypto[11];
        file[3] = crypto[10];
        file[4] = file[5] = 0;
        gfFileIO_writeSDFile(file);

        nteFileDataReplay_dt(m->replay, 0);
        gfPoolFree(reinterpret_cast<void*>(crypto[10]));
        gfPoolFree(section);
    }

    void requestSave() { s_isRequested = true; }

    void update()
    {
        if (!s_isRequested) return;
        s_isRequested = false;
        if (g_menu->replayData) save();
    }
}
