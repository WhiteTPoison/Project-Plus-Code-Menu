# Project+ Code Menu
A [Syriinge](https://github.com/Sammi-Husky/Syriinge) plugin that turns Project+'s Code Menu into a real Brawl menu. It uses the rows, header, background, sounds, and font from the game's own menus instead of drawing text over the screen.

![The main page](screenshots/menu_1_main.png)
![Gameplay modifiers](screenshots/menu_6_gameplay.png)

You open it the same way as before (L + R + D-Pad Down on a GameCube controller), and it still works in the middle of a match. The options and their defaults come from `pf/menu3/data.cmnu`, so a menu you made with [QuickLava's builder](https://github.com/QuickLava/PowerPC-Assembly-Functions) shows up without changing the plugin.

The menu loads into the same memory as the HOME Menu and is freed when you close it, so the HOME Menu is disabled while it's open.

The plugin only replaces the two codes that draw and control the menu. The codes behind the options are still in the GCT.

# Installing
1. Copy `CodeMenu.rel` to `Project+/pf/plugins/`.
2. Copy `mu_codemenu.pac` to `Project+/pf/menu2/`.
3. Copy the `Source` folder from this repo's `Project+` folder over yours.
4. In `RSBE01.txt`, change `.include Source/CodeMenu/CodeMenu.asm` to `.include Source/Project+/CodeMenu.asm`.
5. Rebuild `RSBE01.GCT` with GCTRealMate (`compile_codesets.bat` does this).

If the GCT still has the text menu in it, the plugin sees that and leaves it alone. Netplay uses its own GCT, so it keeps the text menu unless you trim `Net-CodeMenu.asm` too.

# Building
You need devkitPro. Get the submodules first, BrawlHeaders has one of its own:

    git submodule update --init --recursive

Then run `./build.sh` from devkitPro's MSYS2 shell to get `CodeMenu.rel`. If it lists any unresolved symbols, add them to `EXTRA.lst`.

`mu_codemenu.pac` is made from Project+'s `mu_menumain.pac`, so it isn't in the repo. To build it you need the folder BrawlCrate is in:

    tools/buildpac/build.sh <BrawlCrate folder> <mu_menumain.pac> assets/mu_codemenu.pac

You can open the result in BrawlCrate and edit it like any other menu file. The models and textures are in the first BRRES, the cameras for 4:3 and 16:9 are in their own, and the text is an MSBin.

# Using your own Code Menu
Build your menu with QuickLava's builder, then take the text menu out of the `CodeMenu.asm` it writes:

    python tools/trim_code_menu.py CodeMenu.asm

The line at the bottom of the screen comes from `assets/help.txt`, which goes into the pac's MSBin with one entry per line. The first two are the title and the button list. After that:

    Hitstun Multiplier: Shown when that line is selected.
    Autosave Replays=ON: Shown only when the line is set to ON.
    -Some comment

A line that starts with `-` hides a comment that has the same text. A line without any help still works, it just doesn't show anything at the bottom.

# Credits
- Fracture17, DesiacX, QuickLava, and UnclePunch: the original Code Menu and its codes
- Sammi Husky: Syriinge, BrawlHeaders, and the plugin template
- The BrawlCrate team: BrawlLib
- Project+ Team: the menu art
