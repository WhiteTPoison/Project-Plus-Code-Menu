#pragma once

#include <StaticAssert.h>
#include <sy_core.h>
#include <types.h>

// Layout of data.cmnu, as written by QuickLava's Code Menu builder (PowerPC-Assembly-Functions).
namespace CodeMenu {
    const int PORTS = 4;
    const int PADS = 8;

    enum LineType {
        Line_Selection = 0,
        Line_Integer = 1,
        Line_Float = 2,
        Line_SubMenu = 3,
        Line_Comment = 4,
        Line_Print = 5,
    };

    enum LineFlags {
        Line_KeepOnPageReset = 0x1,
        Line_Hidden = 0x2,
    };

    enum LineColor {
        Color_Highlighted = 0x4,
        Color_Changed = 0x8,
    };

    enum MenuState {
        Menu_Closed = 0,
        Menu_Primed = 1,
        Menu_Triggered = 2,
        Menu_Closing = 3,
        Menu_Open = 4,
    };

    struct Option {
        u16 text; // from the source line
        u16 value;
    };

    struct Line {
        u16 size;
        u8 type;
        u8 flags;
        u8 color;
        u8 textOffset[2];
        u8 number;
        union {
            s32 value;
            f32 valueF;
        };
        union {
            struct {
                u16 up; // from the page
                u16 down;
            };
            u32 numArgs; // print lines, their arguments are at the end of the line
        };
        union {
            s32 defaultValue;
            u16 page; // from the current page
        };
        union {
            s32 max;
            f32 maxF;
        };
        union {
            s32 min;
            f32 minF;
            Line* source; // selections, the line that has the options
        };
        union {
            s32 speed;
            f32 speedF;
            Option options[1];
        };

        const char* text() const { return reinterpret_cast<const char*>(this) + (textOffset[0] << 8 | textOffset[1]); }
        Line* next() { return reinterpret_cast<Line*>(reinterpret_cast<u8*>(this) + size); }
        u32* args() { return reinterpret_cast<u32*>(next()) - numArgs; }
        const Option& option() const { return source->options[value]; }
        const char* optionText() const { return reinterpret_cast<const char*>(source) + option().text; }
        bool hasValue() const { return type <= Line_Float; }
        bool isHidden() const { return (flags & Line_Hidden) != 0; }
    };

    struct Page {
        s32 current;
        s32 previous; // from this page, 0 on the main page
        s32 numChanged;
        s32 printLow;
        Line* calledFrom;

        Line* lines() { return reinterpret_cast<Line*>(this + 1); }
        Line* at(s32 offset) { return reinterpret_cast<Line*>(reinterpret_cast<u8*>(this) + offset); }
        Page* page(s32 offset) { return reinterpret_cast<Page*>(at(offset)); }
        bool isMain() const { return reinterpret_cast<s32>(calledFrom) == -1; }
    };

    struct Menu {
        Page* page;
        Page* mainPage;
        u32 openButtons[2];
        char _10[0x14];
        s32 moveTimer; // 0x24
        s32 changeTimer;
        s32 frameAdvanceTimer;
        s32 oldState;
        s32 state; // 0x34
        char _38[0x4];
        s32 autoSave; // 0x3c
        char _40[0x4];
        u32 buttonMask; // 0x44
        char _48[0x4];
        u32 padMasks[PADS]; // 0x4c
        s32 oldPause;       // 0x6c
        char _70[0x7c];
        Line* character[PORTS]; // 0xec
        Line* infiniteShield[PORTS];
        Line* percent[PORTS];
        Line* percentOnDPad[PORTS];
        Line* disableDPad[PORTS];
        char _13c[0x28];
        u8 replay[0x14]; // 0x164, nteFileDataReplay
        u32* replaySection[2];
        u32 replayCrypto[12]; // 0x180
        u8 wiiButtons[3][0x10];
        char tagHex[PORTS][0x18]; // 0x1e0
        char _240[0x5c];
        s32 hudHidden; // 0x29c
        s32 modelsHidden;
        s32 stageHidden;
        char _2a8[0x78];
        u8 message[0x324]; // 0x320
        void** characters;  // 0x644
        char text[0x80];    // 0x648
        char _6c8[0x90];
        s32 inGame; // 0x758
        u32 sdFile[6];
        char _774[0x58];
        u8* replayData; // 0x7cc
        char _7d0[0x8];
    };

    static_assert(sizeof(Menu) == 0x7D8, "Class is wrong size!");

    Menu* const g_menu = reinterpret_cast<Menu*>(0x804E0000);

    void Init(CoreApi* api);
    bool isLoaded();
    bool isOpen();
    void close();
    Line* findLine(const char* name);
    bool isOn(Line* line);
    void flushHook(u32 address, void* trampoline);
}

namespace Scene {
    void update(bool isOpen);
    bool isReady();
    void draw();
    void unload();
}

namespace HomeMenu {
    bool isOpen();
    bool release();
    void setBan(bool isBanned);
    void Init(CoreApi* api);
}

namespace Replay {
    void requestSave();
    void update();
}
