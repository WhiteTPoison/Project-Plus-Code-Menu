// Code Menu graphics. The models, cameras, and help text are in /menu2/mu_codemenu.pac.

#include "code_menu.h"
#include <OS/OSCache.h>
#include <OS/OSError.h>
#include <revolution/GX/GXMisc.h>
#include <gf/gf_archive.h>
#include <gf/gf_heap_manager.h>
#include <gf/gf_model.h>
#include <ms/ms_message.h>
#include <mu/mu_msg.h>
#include <mu/mu_object.h>
#include <nw4r/g3d/g3d_anmscn.h>
#include <stdio.h>
#include <string.h>

using nw4r::g3d::AnmScnRes;
using nw4r::g3d::ResAnmScn;
using nw4r::g3d::ResFile;
using nw4r::g3d::ScnMdl;

struct ScnRoot;

extern "C" {
void nwSMSetNodeVisibility(ScnMdl* model, u32 node, bool isVisible);
f32 gfModelAnimation_getFrame(gfModelAnimation* anim);
void gfModelAnimation_setUpdateRate(gfModelAnimation* anim, f32 rate);
MuObject* MuObject_create(ResFile* models, const char* name, int priority, ResFile* textures, u32 heap);
void MuObject_dt(MuObject* object, int shouldFree);
void MuObject_changeAnimN(MuObject* object, const char* name);
void MuObject_setFrame(MuObject* object, f32 frame);
bool ScnObj_SetMtx(void* object, int type, const f32 (*mtx)[4]);
void MuObject_setObjScale(MuObject* object, const f32* scale);
u32 MuObject_getNodeId(MuObject* object, const char* name);
void MuObject_changeMaterialTex(MuObject* object, u32 material, const char* texture, ResFile* textures);
void MuMsg_dt(MuMsg* msg, int shouldFree);
bool gfArchive_readFileRequest(gfArchive* archive, const char* path, u32 heap, int, int, int);
u8* gfCameraManager_getManager();
void ResFile_Init(ResFile* file);
void ResFile_Release(ResFile* file);
void ResAnmScn_Init(ResAnmScn* anim, const ResAnmScn* bound);
u32* ResMdl_GetResMat(void* model, const char* name);
AnmScnRes* AnmScnRes_Construct(MEMAllocator* allocator, u32* size, ResAnmScn* anim, bool hasCache);
void G3dObj_Destroy(void* object);
ScnRoot* ScnRoot_Construct(MEMAllocator* allocator, u32* size, u32 maxChildren, u32 maxObjects, u32 numLights, u32 numLightSets);
void ScnRoot_SetCurrentCamera(ScnRoot* root, int id);
void ScnRoot_SetAnmScn(ScnRoot* root, AnmScnRes* anim);
void ScnRoot_RemoveAnmScn(ScnRoot* root);
void ScnRoot_UpdateFrame(ScnRoot* root);
void ScnRoot_CalcWorld(ScnRoot* root);
void ScnRoot_CalcMaterial(ScnRoot* root);
void ScnRoot_CalcVtx(ScnRoot* root);
void ScnRoot_CalcView(ScnRoot* root);
void ScnRoot_GatherDrawScnObj(ScnRoot* root);
void ScnRoot_ZSort(ScnRoot* root);
void ScnRoot_DrawOpa(ScnRoot* root);
void ScnRoot_DrawXlu(ScnRoot* root);
bool ScnGroup_Insert(ScnRoot* group, u32 index, void* object);
void* ScnGroup_Remove(ScnRoot* group, void* object);
void G3DState_Invalidate(u32 flags);
extern void* g_normalFont;
extern void* g_normal12Font;
}

namespace Scene {
    using namespace CodeMenu;

    const char FILE_PATH[] = "/menu2/mu_codemenu.pac";
    // The HOME Menu loads here too, and only one of them fits at a time.
    const Heaps::HeapType HEAP = Heaps::Network;
    const int MEMORY_NEEDED = 0xB8000;

    const char ROW_MODEL[] = "MenMainIcon0122_TopN";
    const char TITLE_MODEL[] = "MenMainTitle_TopN";
    const char BACKGROUND_MODEL[] = "MenMainBg_TopN";
    const char ROW_IN[] = "MenMainIcon0122_TopN__0";
    const char ROW_SELECTED[] = "MenMainIcon0122_TopN__5";
    const f32 ROW_IN_END = 9.0f;

    // ---- layout ----

    const int NUM_ROWS = 7;
    const f32 ROW_X = 2.4f;
    const f32 ROW_Y = 5.7f;
    const f32 ROW_STEP_X = -0.95f; // same slant as the Rules menu
    const f32 ROW_STEP_Y = -4.2f;
    const f32 ROW_SCALE = 0.88f;

    const f32 LABEL_SIZE = 0.07f;
    const f32 TITLE_SIZE = 0.07f;
    const f32 HELP_SIZE = 0.0625f;
    const f32 SMALL_SIZE = 0.05f;
    const f32 SPLIT_SIZE = 0.056f;

    // Anything longer gets split onto two lines so that it doesn't get squished.
    const u32 LABEL_LENGTH = 19;
    const u32 VALUE_LENGTH = 13;
    const u32 HELP_LENGTH = 58;

    // Frames where the header has 1, 2, and 3 marks.
    const f32 TITLE_FRAMES[] = {70.0f, 110.0f, 150.0f};
    const int MAX_DEPTH = 2;

    // Labels, values, and help each take three: one line, then the two used when it's split.
    enum RowText {
        Row_Label,
        Row_Value = 3,
        Row_Note = 6,
        ROW_TEXTS,
    };
    enum Text {
        Text_Help,
        Text_Title = 3,
        Text_Count,
        Text_Buttons,
        Text_Rows,
        NUM_TEXTS = Text_Rows + NUM_ROWS * ROW_TEXTS,
    };
    const u32 TEXT_SIZE = 0xC0;

    const u32 FONT_NONE = 8; // use a font that's already loaded
    const u32 FONT_TYPE_MELEE = 4 << 22;
    const u32 WINDOW_WORDS = 0x48 / 4; // MuMsg::WindowSetting

    struct Color {
        u8 r, g, b;
    };
    const Color COLOR_ROW = {0x30, 0x38, 0x38};
    const Color COLOR_SELECTED = {0x10, 0x10, 0x10};
    const Color COLOR_CHANGED = {0x10, 0x38, 0xC0};
    const Color COLOR_LIGHT = {0xE8, 0xE8, 0xE8};
    const Color COLOR_DIM = {0xA8, 0xB4, 0xB4};

    enum HelpEntry {
        Help_Title,
        Help_Buttons,
        Help_Lines,
    };

    // ---- state ----

    enum State {
        State_None,
        State_Loading,
        State_Ready,
        State_Unloading,
    };

    // ScnObj's options
    enum ScnObjOption {
        Option_DisableGather = 1,
        Option_DisableCalcWorld,
        Option_DisableCalcMat,
        Option_DisableCalcVtx,
        Option_DisableCalcView,
    };

    enum RowNode {
        Node_Label,
        Node_ArrowLeft,
        Node_ArrowRight,
        Node_Parts,
        NUM_NODES = Node_Parts + 9,
    };
    const char* const NODE_NAMES[NUM_NODES] = {"En01", "arrowL1", "arrowR1", "base_base", "base_grade", "cursor",
                                               "cursor11", "cursor8", "frame", "frame2", "mark1", "redseat"};

    struct Row {
        MuObject* object;
        Line* line;
        s32 value;
        u8 color;
        bool isSelected;
        s8 wait; // frames before it slides in
    };

    struct {
        State state;
        int idleFrames;
        gfArchive* archive;
        ResFile models;
        ResFile camera;
        void* help;
        ScnRoot* root;
        AnmScnRes* cameraAnim;
        MuObject* background;
        MuObject* title;
        MuMsg* msg;
        Row rows[NUM_ROWS];
        u32 nodes[NUM_NODES];
        u32 iconMaterial;
        Page* page;
        int top;
        int count;
        f32 titleEnd;
        Line* helpLine;
        s32 helpValue;
    } s;

    // ---- help text ----

    int numHelp() { return s.help ? *static_cast<u32*>(s.help) / 4 - 1 : 0; }

    void getHelp(int index, const char** text, u32* length)
    {
        *length = 0;
        if (index < numHelp()) Message::getPrintIndexData(s.help, index, const_cast<char**>(text), length);
    }

    void copy(char* out, u32 size, const char* text, u32 length)
    {
        if (length > size - 1) length = size - 1;
        memcpy(out, text, length);
        out[length] = 0;
    }

    // Cuts off the value, or the arrow on a submenu.
    void getName(char* out, u32 size, Line* line)
    {
        const char* text = line->text();
        u32 length = strlen(text);
        const char* colon = strchr(text, ':');
        if (colon) length = colon - text;
        else if (line->type == Line_SubMenu && length > 2) length -= 2;
        copy(out, size, text, length);
    }

    bool isEntry(const char* entry, u32 length, const char* key)
    {
        u32 n = strlen(key);
        return length >= n && strncmp(entry, key, n) == 0;
    }

    // Uses "Name=Option: text" if there is one, then "Name: text".
    void findHelp(char* out, u32 size, Line* line)
    {
        char name[64], key[2][100];
        getName(name, sizeof(name), line);
        sprintf(key[0], "%s: ", name);
        key[1][0] = 0;
        if (line->type == Line_Selection) sprintf(key[1], "%s=%.32s: ", name, line->optionText());
        out[0] = 0;
        for (int i = Help_Lines; i < numHelp(); i++) {
            const char* text;
            u32 length;
            getHelp(i, &text, &length);
            for (int k = 1; k >= 0; k--) {
                if (!key[k][0] || !isEntry(text, length, key[k])) continue;
                u32 n = strlen(key[k]);
                copy(out, size, text + n, length - n);
                if (k == 1) return;
            }
        }
    }

    // "-Name" in the help text hides that line.
    bool isListedHidden(Line* line)
    {
        char name[64];
        getName(name, sizeof(name), line);
        u32 n = strlen(name);
        for (int i = Help_Lines; i < numHelp(); i++) {
            const char* text;
            u32 length;
            getHelp(i, &text, &length);
            if (length == n + 1 && text[0] == '-' && strncmp(text + 1, name, n) == 0) return true;
        }
        return false;
    }

    // ---- text ----

    void print(int index, const Color& color, const char* text)
    {
        s.msg->setFontColor(index, color.r, color.g, color.b, 0xFF);
        s.msg->printf(index, "%s", text);
    }

    // Splits at the space closest to the middle.
    void printLines(int index, const Color& color, const char* text, u32 maxLength)
    {
        u32 length = strlen(text), split = 0, best = length;
        for (u32 i = 1; length > maxLength && i < length; i++) {
            u32 gap = i * 2 < length ? length - i * 2 : i * 2 - length;
            if (text[i] != ' ' || gap >= best) continue;
            best = gap;
            split = i;
        }
        char first[TEXT_SIZE];
        copy(first, sizeof(first), text, split);
        print(index, color, split ? "" : text);
        print(index + 1, color, first);
        print(index + 2, color, split ? text + split + 1 : "");
    }

    void attach(int index, MuObject* object, int bone, f32 size, MuMsg::AlignMode align)
    {
        s.msg->attachScnMdlSimple(index, reinterpret_cast<nw4r::g3d::ScnMdlSimple*>(object->m_sceneModel), bone, size);
        s.msg->setAlignMode(index, align);
        s.msg->setFontWidthModeAuto(index);
        // The menu fonts aren't loaded in a match, but the melee font always is.
        u32* windows = *reinterpret_cast<u32**>(reinterpret_cast<u8*>(s.msg) + 0xC);
        if (!g_normalFont && !g_normal12Font) windows[index * WINDOW_WORDS] |= FONT_TYPE_MELEE;
    }

    void attachLines(int index, MuObject* object, int bone, f32 size, MuMsg::AlignMode align)
    {
        attach(index, object, bone, size, align);
        attach(index + 1, object, bone + 1, SPLIT_SIZE, align);
        attach(index + 2, object, bone + 2, SPLIT_SIZE, align);
    }

    // ---- objects ----

    void setOption(MuObject* object, u32 option, u32 value)
    {
        void* scnObj = object->m_scnMdl;
        void** vtable = *static_cast<void***>(scnObj);
        reinterpret_cast<bool (*)(void*, u32, u32)>(vtable[8])(scnObj, option, value);
    }

    MuObject* createObject(const char* model, const char* anim, int index)
    {
        MuObject* object = MuObject_create(&s.models, model, 0, NULL, HEAP);
        if (!object) return NULL;
        MuObject_changeAnimN(object, anim);
        gfModelAnimation_setUpdateRate(object->m_modelAnim, 1.0f);
        ScnGroup_Insert(s.root, index, object->m_scnMdl);
        return object;
    }

    void destroyObject(MuObject*& object)
    {
        if (!object) return;
        ScnGroup_Remove(s.root, object->m_scnMdl);
        MuObject_dt(object, 1);
        object = NULL;
    }

    // ---- rows ----

    bool isShown(Line* line)
    {
        if (line->isHidden() || !line->text()[0]) return false;
        return line->type < Line_Comment || !isListedHidden(line);
    }

    Line* lineAt(int index)
    {
        for (Line* l = s.page->lines(); l->size; l = l->next())
            if (isShown(l) && index-- == 0) return l;
        return NULL;
    }

    int selectedIndex()
    {
        Line* selected = s.page->at(s.page->current);
        int index = 0;
        for (Line* l = s.page->lines(); l->size && l != selected; l = l->next()) index += isShown(l);
        return index;
    }

    const char* iconFor(Line* line)
    {
        switch (line->type) {
        case Line_SubMenu: return "MenMainRule00mark01";
        case Line_Selection: return "MenMainRule00mark07";
        case Line_Float: return strstr(line->text(), "%%") ? "MenMainRule00mark12" : "MenMainRule00mark05";
        default: return "MenMainRule00mark13";
        }
    }

    void showNode(Row& row, int node, bool isVisible)
    {
        nwSMSetNodeVisibility(row.object->m_sceneModel, s.nodes[node], isVisible);
    }

    void getValue(char* out, Line* line)
    {
        const char* format = strchr(line->text(), ':');
        format = format ? format + 1 : line->text();
        while (*format == ' ') format++;
        if (line->type == Line_Selection) sprintf(out, format, line->optionText());
        else if (line->type == Line_Float) sprintf(out, format, line->valueF);
        else if (line->type == Line_Integer) sprintf(out, format, line->value);
        else out[0] = 0;
    }

    void printRow(int index)
    {
        Row& row = s.rows[index];
        char label[128], value[128], note[128];
        int text = Text_Rows + index * ROW_TEXTS;
        label[0] = value[0] = note[0] = 0;
        bool isNote = row.line->type >= Line_Comment;
        if (isNote) {
            if (row.line->type == Line_Print) sprintf(note, row.line->text(), *row.line->args());
            else copy(note, sizeof(note), row.line->text(), strlen(row.line->text()));
        }
        else {
            getName(label, sizeof(label), row.line);
            getValue(value, row.line);
        }
        const Color& color = row.line->color & Color_Changed ? COLOR_CHANGED
            : row.isSelected ? COLOR_SELECTED : COLOR_ROW;
        printLines(text + Row_Label, color, label, LABEL_LENGTH);
        printLines(text + Row_Value, color, value, VALUE_LENGTH);
        print(text + Row_Note, COLOR_LIGHT, note);
        if (!isNote) MuObject_changeMaterialTex(row.object, s.iconMaterial, iconFor(row.line), NULL);
    }

    // Has to run after CalcWorld, which shows every node again.
    void showNodes(Row& row)
    {
        bool isNote = row.line->type >= Line_Comment;
        bool isChangeable = row.isSelected && row.line->hasValue();
        showNode(row, Node_Label, false); // rule name texture
        showNode(row, Node_ArrowLeft, isChangeable);
        showNode(row, Node_ArrowRight, isChangeable || row.line->type == Line_SubMenu);
        for (int i = Node_Parts; i < NUM_NODES; i++) showNode(row, i, !isNote);
    }

    void playRow(Row& row, const char* anim, f32 frame)
    {
        MuObject_changeAnimN(row.object, anim);
        MuObject_setFrame(row.object, frame);
        gfModelAnimation_setUpdateRate(row.object->m_modelAnim, 1.0f);
    }

    void updateRow(int index, Line* line, bool isSelected, bool isNewPage)
    {
        Row& row = s.rows[index];
        bool isLineNew = isNewPage || line != row.line;
        bool isSelectionNew = isNewPage || isSelected != row.isSelected;
        bool isValueNew = line && (line->value != row.value || line->color != row.color || line->type == Line_Print);
        row.line = line;
        row.isSelected = isSelected;
        if (line) {
            row.value = line->value;
            row.color = line->color;
            if (isLineNew || isSelectionNew || isValueNew) printRow(index);
        }

        if (isNewPage) {
            row.wait = index;
            playRow(row, ROW_IN, 0.0f);
        }
        if (row.wait > 0) {
            row.wait--;
            MuObject_setFrame(row.object, 0.0f);
        }
        else if (row.wait == 0) {
            if (gfModelAnimation_getFrame(row.object->m_modelAnim) >= ROW_IN_END) {
                row.wait = -1;
                isSelectionNew = true;
            }
        }
        if (row.wait < 0 && isSelectionNew) {
            if (isSelected) playRow(row, ROW_SELECTED, 0.0f);
            else playRow(row, ROW_IN, ROW_IN_END);
        }
        setOption(row.object, Option_DisableGather, line == NULL);
    }

    // ---- menu ----

    void updateTitle(bool isNewPage)
    {
        if (isNewPage) {
            int depth = 0;
            for (Page* p = s.page; !p->isMain() && p->previous && depth < MAX_DEPTH; p = p->page(p->previous)) depth++;
            char name[64];
            if (s.page->isMain()) {
                const char* text;
                u32 length;
                getHelp(Help_Title, &text, &length);
                copy(name, sizeof(name), text, length);
            }
            else getName(name, sizeof(name), s.page->calledFrom);
            print(Text_Title, COLOR_LIGHT, name);
            f32 end = TITLE_FRAMES[depth];
            if (end < s.titleEnd) MuObject_setFrame(s.title, end);
            s.titleEnd = end;
        }
        f32 frame = gfModelAnimation_getFrame(s.title->m_modelAnim);
        gfModelAnimation_setUpdateRate(s.title->m_modelAnim, frame < s.titleEnd ? 1.0f : 0.0f);
    }

    void updateHelp(bool isNewPage)
    {
        Line* line = s.page->at(s.page->current);
        if (!isNewPage && line == s.helpLine && line->value == s.helpValue) return;
        s.helpLine = line;
        s.helpValue = line->value;
        char text[200];
        findHelp(text, sizeof(text), line);
        printLines(Text_Help, COLOR_LIGHT, text, HELP_LENGTH);

        int index = 1, count = 0;
        for (Line* l = s.page->lines(); l->size; l = l->next()) {
            if (l->type >= Line_Comment || !isShown(l)) continue;
            count++;
            if (l < line) index++;
        }
        sprintf(text, "%d / %d", index, count);
        print(Text_Count, COLOR_DIM, text);
    }

    void updateMenu()
    {
        bool isNewPage = s.page != g_menu->page;
        s.page = g_menu->page;
        if (isNewPage) {
            s.top = s.count = 0;
            for (Line* l = s.page->lines(); l->size; l = l->next()) s.count += isShown(l);
        }
        int selected = selectedIndex();
        // Scroll before the cursor gets to the first or last row.
        if (selected - 1 < s.top) s.top = selected - 1;
        if (selected + 2 - NUM_ROWS > s.top) s.top = selected + 2 - NUM_ROWS;
        if (s.top > s.count - NUM_ROWS) s.top = s.count - NUM_ROWS;
        if (s.top < 0) s.top = 0;

        for (int i = 0; i < NUM_ROWS; i++) updateRow(i, lineAt(s.top + i), s.top + i == selected, isNewPage);
        updateTitle(isNewPage);
        updateHelp(isNewPage);
    }

    bool build()
    {
        s.models = s.archive->getData(Data_Type_Model, 0, 0xFFFE);
        bool isWide = *reinterpret_cast<f32*>(gfCameraManager_getManager() + 0x738) > 1.5f;
        s.camera = s.archive->getData(Data_Type_Scene, isWide, 0xFFFE);
        s.help = s.archive->getData(Data_Type_Misc, 0, 0xFFFE);
        if (!s.models.ptr() || !s.camera.ptr() || !s.help) return false;
        ResFile_Init(&s.models);
        ResFile_Init(&s.camera);
        DCFlushRange(s.models.ptr(), s.models.ptr()->fileHeader.fileSize);

        MEMAllocator* allocator = gfHeapManager::getMEMAllocator(HEAP);
        u32 size;
        s.root = ScnRoot_Construct(allocator, &size, NUM_ROWS + 2, NUM_ROWS + 2, 128, 128);
        if (!s.root) return false;
        ResAnmScn anim = s.camera.GetResAnmScn(0);
        ResAnmScn_Init(&anim, &anim);
        s.cameraAnim = AnmScnRes_Construct(allocator, &size, &anim, false);
        if (!s.cameraAnim) return false;
        ScnRoot_SetAnmScn(s.root, s.cameraAnim);
        ScnRoot_SetCurrentCamera(s.root, 0);

        s.msg = MuMsg::create(FONT_NONE, HEAP, HEAP);
        if (!s.msg || !s.msg->allocMsgBuf(TEXT_SIZE, NUM_TEXTS)) return false;
        s.background = createObject(BACKGROUND_MODEL, BACKGROUND_MODEL, 0);
        s.title = createObject(TITLE_MODEL, TITLE_MODEL, 1);
        if (!s.background || !s.title) return false;
        attach(Text_Help, s.title, 0, HELP_SIZE, MuMsg::Align_Center);
        attach(Text_Help + 1, s.title, 4, SPLIT_SIZE, MuMsg::Align_Center);
        attach(Text_Help + 2, s.title, 5, SPLIT_SIZE, MuMsg::Align_Center);
        attach(Text_Title, s.title, 1, TITLE_SIZE, MuMsg::Align_Left);
        attach(Text_Count, s.title, 2, SMALL_SIZE, MuMsg::Align_Right);
        attach(Text_Buttons, s.title, 3, SMALL_SIZE, MuMsg::Align_Center);
        const char* entry;
        u32 length;
        char buttons[128];
        getHelp(Help_Buttons, &entry, &length);
        copy(buttons, sizeof(buttons), entry, length);
        print(Text_Buttons, COLOR_DIM, buttons);

        for (int i = 0; i < NUM_ROWS; i++) {
            Row& row = s.rows[i];
            row.object = createObject(ROW_MODEL, ROW_IN, i + 2);
            if (!row.object) return false;
            const f32 mtx[3][4] = {{1, 0, 0, ROW_X + i * ROW_STEP_X}, {0, 1, 0, ROW_Y + i * ROW_STEP_Y}, {0, 0, 1, 0}};
            f32 scale[3] = {ROW_SCALE, ROW_SCALE, 1};
            ScnObj_SetMtx(row.object->m_scnMdl, 0, mtx);
            MuObject_setObjScale(row.object, scale);
            int text = Text_Rows + i * ROW_TEXTS;
            attachLines(text + Row_Label, row.object, Row_Label, LABEL_SIZE, MuMsg::Align_Left);
            attachLines(text + Row_Value, row.object, Row_Value, LABEL_SIZE, MuMsg::Align_Center);
            attach(text + Row_Note, row.object, Row_Note, LABEL_SIZE, MuMsg::Align_Left);
        }
        for (int i = 0; i < NUM_NODES; i++) s.nodes[i] = MuObject_getNodeId(s.rows[0].object, NODE_NAMES[i]);
        s.iconMaterial = ResMdl_GetResMat(&s.rows[0].object->m_resMdl, "icon")[3];
        return true;
    }

    void destroy()
    {
        for (int i = 0; i < NUM_ROWS; i++) destroyObject(s.rows[i].object);
        destroyObject(s.title);
        destroyObject(s.background);
        if (s.msg) MuMsg_dt(s.msg, 1);
        if (s.root) {
            ScnRoot_RemoveAnmScn(s.root);
            G3dObj_Destroy(s.root);
        }
        if (s.cameraAnim) G3dObj_Destroy(s.cameraAnim);
        if (s.models.ptr()) ResFile_Release(&s.models);
        if (s.camera.ptr()) ResFile_Release(&s.camera);
        delete s.archive;
        memset(&s, 0, sizeof(s));
        HomeMenu::setBan(false);
    }

    void load()
    {
        if (HomeMenu::isOpen()) return CodeMenu::close();
        if (!HomeMenu::release()) return; // tries again next frame
        if (gfHeapManager::getMaxFreeSize(HEAP) < MEMORY_NEEDED) {
            OSReport("Code Menu: not enough room in the Network heap\n");
            return CodeMenu::close();
        }
        s.archive = new (HEAP) gfArchive;
        if (!s.archive) return CodeMenu::close();
        HomeMenu::setBan(true);
        gfArchive_readFileRequest(s.archive, FILE_PATH, HEAP, 0, 0, 0xFF);
        s.state = State_Loading;
    }

    bool isReady() { return s.state == State_Ready; }

    void unload()
    {
        if (s.state == State_None) return;
        GXDrawDone();
        destroy();
        if (CodeMenu::isOpen()) CodeMenu::close();
    }

    void update(bool isOpen)
    {
        switch (s.state) {
        case State_None:
            if (isOpen) load();
            break;
        case State_Loading:
            if (!(reinterpret_cast<u8*>(s.archive)[9] & 0x80)) break;
            if (!isOpen) s.state = State_Unloading;
            else if (build()) s.state = State_Ready;
            else {
                OSReport("Code Menu: %s didn't load\n", FILE_PATH);
                CodeMenu::close();
                s.state = State_Unloading;
            }
            break;
        case State_Ready:
            if (!isOpen) s.state = State_Unloading;
            break;
        case State_Unloading:
            // Wait a few frames in case the GPU is still drawing.
            if (++s.idleFrames > 3 && !isOpen) destroy();
            break;
        }
        if (s.state == State_Ready) updateMenu();
    }

    void draw()
    {
        // MuObject turns these off once an animation ends.
        for (int i = -2; i < NUM_ROWS; i++) {
            MuObject* object = i == -2 ? s.background : i == -1 ? s.title : s.rows[i].object;
            for (u32 o = Option_DisableCalcWorld; o <= Option_DisableCalcView; o++) setOption(object, o, 0);
        }
        ScnRoot_UpdateFrame(s.root);
        ScnRoot_CalcWorld(s.root);
        for (int i = 0; i < NUM_ROWS; i++)
            if (s.rows[i].line) showNodes(s.rows[i]);
        ScnRoot_CalcMaterial(s.root);
        ScnRoot_CalcVtx(s.root);
        ScnRoot_CalcView(s.root);
        ScnRoot_GatherDrawScnObj(s.root);
        ScnRoot_ZSort(s.root);
        G3DState_Invalidate(0x7FF);
        ScnRoot_DrawOpa(s.root);
        ScnRoot_DrawXlu(s.root);
    }
}
