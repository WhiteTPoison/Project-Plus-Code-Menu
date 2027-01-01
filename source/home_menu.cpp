// Keeps the Code Menu and the HOME Menu from being loaded at the same time.

#include "code_menu.h"

struct gfHomeMenu {
    char _0[0x9C];
    s32 isActive; // 0x9c
    char _a0[0x10];
    u32 state : 4; // 0xb0, 0 if its files aren't loaded
    u32 : 7;
    u32 isOpen : 1;
    u32 : 20;
};

extern "C" {
bool gfHomeMenu_release(gfHomeMenu* homeMenu);
bool gfHomeMenu_setBan(gfHomeMenu* homeMenu, bool isBanned, int id);
extern gfHomeMenu* g_gfHomeMenu;
}

namespace HomeMenu {
    const u32 LOAD_FILES = 0x80037808; // in the function that loads home_*.pac
    const int BAN_ID = 6;              // the last of 7, the game uses the others

    bool isOpen() { return g_gfHomeMenu->isOpen || g_gfHomeMenu->isActive; }

    // Its files stay loaded after it closes. False if they're still being read.
    bool release() { return g_gfHomeMenu->state == 0 || gfHomeMenu_release(g_gfHomeMenu); }

    // The game shows its icon for this if HOME is pressed.
    void setBan(bool isBanned) { gfHomeMenu_setBan(g_gfHomeMenu, isBanned, BAN_ID); }

    void Init(CoreApi* api)
    {
        // The game can load the HOME Menu without a press, like after quitting a match.
        api->syInlineHook(LOAD_FILES, Scene::unload);
        CodeMenu::flushHook(LOAD_FILES, NULL);
    }
}
