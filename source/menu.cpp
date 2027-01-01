// Code Menu controls, plus the settings the old Control Code Menu code handled.
// Original codes by Fracture17, DesiacX, and QuickLava.

#include "code_menu.h"
#include <OS/OSCache.h>
#include <OS/OSError.h>
#include <gf/gf_task.h>
#include <snd/snd_system.h>
#include <stdio.h>
#include <string.h>

extern "C" {
void gfTaskScheduler_render(void* scheduler);
void gfSceneRoot_setLayerDispStatus(void* root, u32 layer, bool isVisible);
void* Fighter_getOwner(void* fighter);
void Message_setDefaultEnv(void* message, int, u32 heap);
void* gfCameraManager_getManager();
extern u32 g_normalFont;
extern u32 g_normal12Font;
void gfCamera_setGX(void* camera);
void GXLoadPosMtxImm(const void* mtx, u32 id);
void CharWriter_Print(void* writer, u16 c);
}

namespace CodeMenu {
    // ---- game ----

    const u32 PAD_UPDATE_END = 0x80029574; // the end of gfPadSystem::updateLow
    const u32 RENDER_CALL = 0x80017928;    // gfApplication's call to gfTaskScheduler::render

    struct GamePad {
        u32 buttons;
        char _4[0x28];
        s8 stickX;
        s8 stickY;
        char _2e[0x12];
    };

    struct DebugPad {
        u16 buttons;
        char _2[0x6];
    };

    GamePad* const g_pads = reinterpret_cast<GamePad*>(0x805BAD04);
    DebugPad* const g_startPads = reinterpret_cast<DebugPad*>(0x804DE4B0);
    u8* const g_wiiPads = reinterpret_cast<u8*>(0x804F7880);
    const u32 WII_PAD_SIZE = 0x9A0;

    s32* const g_isPaused = reinterpret_cast<s32*>(0x805B8A08);
    u32* const g_debugPads = reinterpret_cast<u32*>(0x80584000);
    u8* const g_debugFlags = reinterpret_cast<u8*>(0x80583FF0);
    u8** const g_playerNames = reinterpret_cast<u8**>(0x805882E0); // set by wiiztec's 0 to Death code
    const u8* const g_saveTags = reinterpret_cast<const u8*>(0x90172E20);
    const u32 SAVE_TAG_SIZE = 0x124;
    void** const g_infoManager = reinterpret_cast<void**>(0x805A02D0);
    void** const g_gameGlobal = reinterpret_cast<void**>(0x805A00E0);
    void* const g_sceneRoot = reinterpret_cast<void*>(0x80672F40);
    s32* const g_replayState = reinterpret_cast<s32*>(0x805BBFC0);
    u16* const g_fps = reinterpret_cast<u16*>(0x805A0856);
    const u32 MELEE_FONT = 0x80497E44;
    void* const g_textMtx = reinterpret_cast<void*>(0x805B71F0);
    f32* const g_textScale = reinterpret_cast<f32*>(0x805B6DF8);

    enum Button {
        Pad_Left = 0x1,
        Pad_Right = 0x2,
        Pad_Down = 0x4,
        Pad_Up = 0x8,
        Pad_DPad = 0xF,
        Pad_Z = 0x10,
        Pad_R = 0x20,
        Pad_L = 0x40,
        Pad_A = 0x100,
        Pad_B = 0x200,
        Pad_X = 0x400,
        Pad_Y = 0x800,
        Pad_Start = 0x1000,
    };

    enum Sound {
        Sound_Cursor = 0x00,
        Sound_Reset = 0x02,
        Sound_Open = 0x05,
        Sound_Close = 0x08,
        Sound_Back = 0x14,
        Sound_Enter = 0x23,
        Sound_Change = 0x25,
    };

    const u32 GC_OPEN = Pad_L | Pad_R | Pad_Down;
    const u32 WIIMOTE_OPEN = 0x1900;
    const u32 CLASSIC_OPEN = 0x2200;
    const u32 CLASSIC_DPAD = 0xC003;
    const u8 WII_CLASSIC = 2;

    const int MOVE_STICK = 65;
    const int CHANGE_STICK = 50;
    const s32 FIRST_WAIT = 10;
    const s32 WAIT = 6;
    const s32 FAST_WAIT = 3;

    void (*s_render)(void* scheduler);
    bool s_isClosing;

    template <typename T>
    T& at(void* p, u32 offset) { return *reinterpret_cast<T*>(static_cast<u8*>(p) + offset); }

    void playSound(int id) { g_sndSystem->playSE(static_cast<SndID>(id), -1, 0, 0, -1); }

    int abs(int x) { return x < 0 ? -x : x; }

    // ---- lines ----

    struct Settings {
        Line* activation;
        Line* autoSave;
        Line* savePrevious;
        Line* hud;
        Line* debugMode;
        Line* hitboxes;
        Line* collisions;
        Line* stageCollisions;
        Line* cameraLock;
        Line* fps;
        Line* tagHex[PORTS];
        bool isFound;
    } s_lines;

    bool isLoaded() { return g_menu->mainPage == reinterpret_cast<Page*>(g_menu + 1); }
    bool isOpen() { return isLoaded() && g_menu->state == Menu_Open; }
    void close() { s_isClosing = true; }
    bool isOn(Line* line) { return line && line->value == 1; }

    Line* findIn(Page* page, const char* name, int& skip)
    {
        u32 length = strlen(name);
        for (Line* l = page->lines(); l->size; l = l->next()) {
            if (strncmp(l->text(), name, length) == 0 && l->text()[length] == ':' && skip-- == 0) return l;
            if (l->type == Line_SubMenu) {
                Line* found = findIn(page->page(l->page), name, skip);
                if (found) return found;
            }
        }
        return NULL;
    }

    Line* findLine(const char* name)
    {
        int skip = 0;
        return findIn(g_menu->mainPage, name, skip);
    }

    void findLines()
    {
        s_lines.activation = findLine("Code Menu Activation");
        s_lines.autoSave = findLine("Autosave Replays");
        s_lines.savePrevious = findLine("Save Previous Replay");
        s_lines.hud = findLine("HUD");
        s_lines.debugMode = findLine("Debug Mode");
        s_lines.hitboxes = findLine("Hitbox Display");
        s_lines.collisions = findLine("Collision Display");
        s_lines.stageCollisions = findLine("Stage Collisions");
        s_lines.cameraLock = findLine("Camera Lock");
        s_lines.fps = findLine("FPS Display");
        for (int i = 0; i < PORTS; i++) {
            int skip = i;
            s_lines.tagHex[i] = findIn(g_menu->mainPage, "Tag Hex", skip);
        }
        s_lines.isFound = true;
    }

    // Submenus turn blue if anything inside them was changed.
    s32 countChanged(Page* page)
    {
        page->numChanged = 0;
        for (Line* l = page->lines(); l->size; l = l->next()) {
            bool isChanged = false;
            if (l->hasValue()) isChanged = l->value != l->defaultValue;
            else if (l->type == Line_SubMenu) isChanged = countChanged(page->page(l->page)) != 0;
            l->color = isChanged ? l->color | Color_Changed : l->color & ~Color_Changed;
            page->numChanged += isChanged;
        }
        return page->numChanged;
    }

    void change(Line* l, int direction)
    {
        if (l->type == Line_Float) {
            f32 value = l->valueF + (direction < 0 ? -l->speedF : l->speedF);
            if (value < l->minF) value = l->maxF;
            else if (value > l->maxF) value = l->minF;
            l->valueF = value;
        }
        else {
            bool isInteger = l->type == Line_Integer;
            s32 min = isInteger ? l->min : 0;
            s32 value = l->value + direction * (isInteger ? l->speed : 1);
            if (value < min) value = l->max;
            else if (value > l->max) value = min;
            l->value = value;
        }
        playSound(Sound_Change);
    }

    bool resetPage(Page* page)
    {
        bool wasChanged = false;
        for (Line* l = page->lines(); l->size; l = l->next()) {
            if (l->flags & Line_KeepOnPageReset) continue;
            if (l->hasValue()) {
                wasChanged |= l->value != l->defaultValue;
                l->value = l->defaultValue;
            }
            else if (l->type == Line_SubMenu) wasChanged |= resetPage(page->page(l->page));
        }
        return wasChanged;
    }

    bool resetLine(Page* page, Line* l)
    {
        if (l->type == Line_SubMenu) return resetPage(page->page(l->page));
        bool wasChanged = l->value != l->defaultValue;
        l->value = l->defaultValue;
        return wasChanged;
    }

    void move(Page* page, bool isUp)
    {
        Line* l = page->at(page->current);
        l->color ^= Color_Highlighted;
        do {
            page->current = isUp ? l->up : l->down;
            l = page->at(page->current);
        } while (l->isHidden());
        l->color ^= Color_Highlighted;
        playSound(Sound_Cursor);
    }

    // ---- controls ----

    // Repeats while the direction is held.
    bool isRepeating(s32& timer, int stick, int threshold)
    {
        if (abs(stick) < threshold) {
            timer = 0;
            return false;
        }
        if (--timer > 0) return false;
        if (timer < 0) timer = FIRST_WAIT;
        timer += WAIT;
        return true;
    }

    void updateOpen(u32 buttons, int stickX, int stickY)
    {
        Menu* m = g_menu;
        for (int i = 0; i < PADS; i++) {
            m->padMasks[i] = 0xFFFFFFFF;
            g_pads[i].stickX = g_pads[i].stickY = 0;
        }
        *g_isPaused = 1;

        if (buttons & Pad_Z) {
            if (m->moveTimer > FAST_WAIT) m->moveTimer = FAST_WAIT;
            if (m->changeTimer > FAST_WAIT) m->changeTimer = FAST_WAIT;
        }
        if (buttons & Pad_Up) stickY = MOVE_STICK;
        if (buttons & Pad_Down) stickY = -MOVE_STICK;
        if (buttons & Pad_Right) stickX = CHANGE_STICK;
        if (buttons & Pad_Left) stickX = -CHANGE_STICK;
        bool isMoving = isRepeating(m->moveTimer, stickY, MOVE_STICK);
        bool isChanging = isRepeating(m->changeTimer, stickX, CHANGE_STICK);

        Page* page = m->page;
        Line* line = page->at(page->current);
        if ((buttons & Pad_Start) || ((buttons & Pad_B) && page == m->mainPage) || s_isClosing) {
            s_isClosing = false;
            m->state = Menu_Closing;
            *g_isPaused = m->oldPause;
            playSound(Sound_Close);
        }
        else if (buttons & Pad_B) {
            m->page = page->page(page->previous);
            playSound(Sound_Back);
        }
        else if ((buttons & Pad_A) && line->type == Line_SubMenu) {
            Page* next = page->page(line->page);
            next->previous = -static_cast<s32>(line->page);
            m->page = next;
            playSound(Sound_Enter);
        }
        else if (buttons & Pad_A) {
            if (line->hasValue()) change(line, 1);
        }
        else if (buttons & (Pad_X | Pad_Y)) {
            if (buttons & Pad_Y ? resetPage(page) : resetLine(page, line)) playSound(Sound_Reset);
        }
        else if (isChanging) {
            if (line->hasValue()) change(line, stickX > 0 ? 1 : -1);
        }
        else if (isMoving) move(page, stickY > 0);
        countChanged(m->mainPage);
    }

    // Any controller can use the menu, so they all get combined into one set of GameCube buttons.
    u32 readPads(int& stickX, int& stickY, bool& isOpening)
    {
        u32 buttons = 0;
        stickX = stickY = 0;
        isOpening = false;
        for (int i = 0; i < PADS; i++) {
            stickX += g_pads[i].stickX;
            stickY += g_pads[i].stickY;
        }
        for (int i = 0; i < PORTS; i++) {
            u32 pad = g_pads[i].buttons;
            u32 start = g_startPads[i].buttons;
            buttons |= pad;
            if (start < 0x2000) buttons |= start & Pad_Start;
            if ((pad & GC_OPEN) == GC_OPEN) isOpening = true;
        }
        for (int i = 0; i < PORTS; i++) {
            u8* pad = g_wiiPads + i * WII_PAD_SIZE;
            u8 type = pad[0x28];
            u32 held = at<u16>(pad, 0);
            if (type == WII_CLASSIC) {
                held = at<u16>(pad, 0x2A);
                if ((held & CLASSIC_DPAD) && (held & CLASSIC_OPEN) == CLASSIC_OPEN) isOpening = true;
            }
            else if ((held & WIIMOTE_OPEN) == WIIMOTE_OPEN) isOpening = true;
            const u8* map = g_menu->wiiButtons[0] + type * 0x10;
            for (; held; held >>= 1, map++)
                if (held & 1) buttons |= (1 << (*map & 0x1F)) & 0x1FFFF;
        }
        return buttons;
    }

    // Tag-based costumes use the tag in hex for their file names.
    void updateTags()
    {
        for (int i = 0; i < PORTS; i++) {
            char* out = g_menu->tagHex[i] + 1;
            *out = 0;
            u8* name = g_playerNames[i];
            if (name) {
                name += 0x1FC;
                u32 index = at<u32>(name, 0x44) - 1;
                u32 tag = index < 120 ? at<u16>(name, 0x70 + index * 2) : 120;
                if (tag < 120) {
                    const u8* text = g_saveTags + tag * SAVE_TAG_SIZE;
                    for (int c = 0; c < 10 && (text[c] || text[c + 1]); c++) out += sprintf(out, "%02X", text[c]);
                }
            }
            if (s_lines.tagHex[i]) *s_lines.tagHex[i]->args() = reinterpret_cast<u32>(g_menu->tagHex[i]);
        }
    }

    // ---- settings ----

    void updateFrameAdvance(u32 buttons, bool isOpen)
    {
        Menu* m = g_menu;
        if ((buttons & Pad_Z) && !isOpen) {
            if (--m->frameAdvanceTimer <= 0) {
                m->frameAdvanceTimer = m->frameAdvanceTimer < 0 ? 16 : 4;
                for (int i = 0; i < PORTS; i++) g_debugPads[i * 2] &= 0xFFEFFFFF;
            }
        }
        else m->frameAdvanceTimer = 0;
        for (int i = 0; i < PORTS; i++) g_debugPads[i * 2] |= isOpen ? 0xFFFFFFFF : 0xEFEFFFFF;

        if (s_lines.debugMode) g_debugFlags[0xF] = s_lines.debugMode->value;
        if (s_lines.hitboxes) g_debugFlags[0xD] = s_lines.hitboxes->value;
        if (s_lines.stageCollisions) g_debugFlags[0x9] = s_lines.stageCollisions->value;
        if (s_lines.collisions) g_debugFlags[0x7] = s_lines.collisions->value;
        if (s_lines.cameraLock) g_debugFlags[0xB] = s_lines.cameraLock->value;
    }

    struct CharacterBuffer {
        void* variables;
        char _4[0x30];
        u8* initData; // 0x34
        s32 port;
        void* fighter;
    };

    struct CharacterEntry {
        void* key;
        CharacterBuffer* buffer;
    };

    void setPercent(CharacterBuffer* c, f32 percent)
    {
        void* player = at<void*>(*g_infoManager, 0x4C + c->port * 4);
        at<s32>(player, 0x18) = static_cast<s32>(percent);
        at<s32>(player, 0x1C) = static_cast<s32>(percent) + 1;
        void* modules = at<void*>(at<void*>(c->fighter, 0x60), 0xD8);
        at<f32>(at<void*>(at<void*>(modules, 0x38), 0x40), 0xC) = percent;
        at<f32>(*static_cast<void**>(Fighter_getOwner(c->fighter)), 0x24) = percent;
    }

    void switchCharacter(CharacterBuffer* c)
    {
        Line* line = g_menu->character[c->port];
        line->defaultValue = line->value;
        u8 character = line->option().value;
        if (c->initData[0] == character) return;
        c->initData[0] = character;
        c->initData[5] = c->initData[6] = 0;
        void* global = at<void*>(*g_gameGlobal, 0x10);
        at<s32>(global, 0x43AD8 + c->port * 0x5C) = 0;
    }

    void updateCharacters(u32 buttons)
    {
        Menu* m = g_menu;
        CharacterEntry* entry = reinterpret_cast<CharacterEntry*>(m->characters);
        for (; entry->buffer; entry++) {
            CharacterBuffer* c = entry->buffer;
            if (c->port < 0 || c->port >= PORTS) continue;
            if (isOn(m->disableDPad[c->port])) {
                // Ports in initData start at 1.
                (g_pads - 1)[c->initData[7]].buttons &= 0xFFF0;
            }
            if (isOn(m->percentOnDPad[c->port]) && (buttons & Pad_DPad)) setPercent(c, m->percent[c->port]->valueF);
            if (m->state == Menu_Closing) switchCharacter(c);
            if (isOn(m->infiniteShield[c->port])) at<f32>(c->variables, 0x19C) = 60.0f;
        }
    }

    // Shows the layers again once the setting is turned off.
    void updateLayers()
    {
        Menu* m = g_menu;
        if (s_lines.hud) {
            if (s_lines.hud->value == 0) {
                m->hudHidden = 1;
                gfSceneRoot_setLayerDispStatus(g_sceneRoot, 8, false);
            }
            else if (m->hudHidden) {
                m->hudHidden = 0;
                gfSceneRoot_setLayerDispStatus(g_sceneRoot, 8, true);
            }
        }
        if (g_debugFlags[0x9] == 2) m->stageHidden = 1;
        else if (m->stageHidden) {
            m->stageHidden = 0;
            gfSceneRoot_setLayerDispStatus(g_sceneRoot, 0, true);
        }
        if (g_debugFlags[0xD] == 2) m->modelsHidden = 1;
        else if (m->modelsHidden) {
            m->modelsHidden = 0;
            for (int i = 1; i <= 5; i++) gfSceneRoot_setLayerDispStatus(g_sceneRoot, i, true);
        }
    }

    bool canOpen()
    {
        if (HomeMenu::isOpen()) return false;
        if (!s_lines.activation) return true;
        s32 value = s_lines.activation->value;
        return value == 0 || (value == 1 && g_menu->inGame != 1);
    }

    void updatePads()
    {
        if (!isLoaded()) return;
        if (!s_lines.isFound) findLines();
        updateTags();
        updateLayers();

        Menu* m = g_menu;
        int stickX, stickY;
        bool isOpening;
        u32 buttons = readPads(stickX, stickY, isOpening);
        s32 state = m->state;
        if (isOpening && state != Menu_Open) state = Menu_Triggered;

        if (state == Menu_Primed) state = buttons & (Pad_A | Pad_Start) ? Menu_Triggered : Menu_Closed;
        else if (state == Menu_Triggered && !canOpen()) state = Menu_Closed;
        if (state == Menu_Triggered) {
            state = Menu_Open;
            s_isClosing = false;
            m->oldPause = *g_isPaused;
            m->buttonMask = buttons;
            playSound(Sound_Open);
        }

        u32 mask = m->buttonMask;
        m->buttonMask = buttons & (mask | 0xFFE0);
        buttons &= ~mask;
        m->state = state;
        if (state == Menu_Open) updateOpen(buttons, stickX, stickY);

        // Buttons held while the menu closes don't reach the game until you let go of them.
        for (int i = 0; i < PADS; i++) {
            u32 pad = g_pads[i].buttons;
            g_pads[i].buttons = pad & ~m->padMasks[i];
            m->padMasks[i] &= pad;
        }

        bool isBlocked = m->inGame == 1 && isOn(s_lines.activation) && m->state == Menu_Closed;
        // Closing with Start would toggle frame advance too without this.
        if (!isBlocked) updateFrameAdvance(buttons, state == Menu_Open);
        if (m->state != Menu_Open && m->inGame == 1) updateCharacters(buttons);

        if (*g_replayState == 2) m->autoSave = 2;
        if (!isOn(s_lines.autoSave)) m->autoSave = 0;

        if (m->state == Menu_Closing) {
            m->state = m->oldState;
            if (isOn(s_lines.savePrevious)) {
                s_lines.savePrevious->value = 0;
                countChanged(m->mainPage);
                if (!m->inGame) Replay::requestSave();
            }
        }
    }

    // ---- drawing ----

    void drawFps()
    {
        u8* message = g_menu->message;
        // setDefaultEnv uses the menu fonts if they're loaded.
        u32 normalFont = g_normalFont, normal12Font = g_normal12Font;
        g_normalFont = g_normal12Font = 0;
        char text[16];
        sprintf(text, "FPS: %2d", *g_fps);
        Message_setDefaultEnv(message, 0, 9);
        gfCamera_setGX(gfCameraManager_getManager());
        at<u32>(message, 0x48) = MELEE_FONT;
        GXLoadPosMtxImm(g_textMtx, 0);
        at<f32>(message, 0x50) = 0.33f * *g_textScale;
        at<f32>(message, 0x2C) = -165.0f;
        at<f32>(message, 0x30) = -115.0f;
        for (int i = 0; i < 4; i++) at<u32>(message, 0x8 + i * 4) = *g_fps < 60 ? 0xFF0000FF : 0x0066FFFF;
        g_normalFont = normalFont;
        g_normal12Font = normal12Font;
        for (const char* c = text; *c; c++) CharWriter_Print(message, *c);
    }

    void render(void* scheduler)
    {
        Replay::update();
        Scene::update(isOpen());
        if (isOpen() && Scene::isReady()) {
            Scene::draw();
            return;
        }
        s_render(scheduler);
        if (isLoaded() && !isOpen() && isOn(s_lines.fps)) drawFps();
    }

    // ---- hooks ----

    const u32 HOOK_SIZE = 0x30;

    // Syringe only invalidates the hooked address, which can crash a Wii.
    void flushHook(u32 address, void* trampoline)
    {
        DCFlushRange(reinterpret_cast<void*>(address), 4);
        ICInvalidateRange(reinterpret_cast<void*>(address), 4);
        // The hook branches to a block in Syringe's heap.
        s32 offset = static_cast<s32>(*reinterpret_cast<u32*>(address) << 6) >> 6;
        void* block = reinterpret_cast<void*>(address + (offset & ~3));
        DCFlushRange(block, HOOK_SIZE);
        ICInvalidateRange(block, HOOK_SIZE);
        if (trampoline) {
            DCFlushRange(trampoline, 8);
            ICInvalidateRange(trampoline, 8);
        }
    }

    void Init(CoreApi* api)
    {
        const u32 BLR = 0x4E800020;
        const u32 BL_RENDER = 0x48016F1D;
        if (*reinterpret_cast<u32*>(PAD_UPDATE_END) != BLR || *reinterpret_cast<u32*>(RENDER_CALL) != BL_RENDER) {
            OSReport("Code Menu: the GCT still has the text menu, not loading\n");
            return;
        }
        api->sySimpleHook(PAD_UPDATE_END, updatePads);
        flushHook(PAD_UPDATE_END, NULL);
        api->syReplaceFunc(reinterpret_cast<u32>(gfTaskScheduler_render), render, reinterpret_cast<void**>(&s_render));
        flushHook(reinterpret_cast<u32>(gfTaskScheduler_render), reinterpret_cast<void*>(s_render));
        HomeMenu::Init(api);
    }
}
