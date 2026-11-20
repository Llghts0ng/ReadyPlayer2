# The Dragonborn's Skyrim interface over Minecraft (research, November 20, 2026)

Status: DECIDED (owner confirmed the plan, November 20, 2026: "go ahead all is good"). Applies DECIDED principle 20 (controls and menus
follow the character) and master design 4.4 item 1c (overlays only for 2D personal screens).

## Goal

In one line: an **overlay**. Skyrim draws its interface into a see-through picture of its own, and Minecraft lays that
picture over its finished frame.

While the Dragonborn visits Minecraft, the player sees and uses Skyrim's own interface in Minecraft's window: the HUD
(health, magicka, stamina, shout meter, sneak eye, crosshair, notifications, subtitles) and his menus (Tab menu, inventory,
magic, favourites, journal with save and quit, skills, the level-up screen, dialogue later). Minecraft's own HUD and menus
are hidden for him (his inventory and stats are Skyrim's). It is the same job as step 5e-1 (Minecraft's HUD over Skyrim,
`Overlay.cpp`, `OverlayExporter.java`), in the other direction.

## What already exists

- The avatar link's shared memory, with a triple buffer for a picture going Minecraft to Skyrim (5e-1). A second picture
  buffer going Skyrim to Minecraft is the same code.
- Skyrim already runs at full rate in the background while he visits (it animates him and streams his pose), so its
  interface is already being drawn every frame, unseen, in Skyrim's own window.
- `DragonbornControls.cpp` already plays Minecraft's key presses and mouse movement into Skyrim's input queue for the
  movement controls. Menus need the rest of the keys, the mouse buttons and, inside menus, the pointer.
- `plugin.cpp` already intercepts Present (Detours, Address Library); DirectXTex is already used (5d-6b).

## How Skyrim draws its interface (findings)

- Every Skyrim menu, the HUD included, is a Scaleform movie (`IMenu`, CommonLibSSE-NG `include/RE/I/IMenu.h`). Each frame
  each open menu's `PostDisplay` calls its movie's `Display()`, which is entry 0x26 of the Scaleform movie's function
  table (`GFxMovieView.h`). All Skyrim movies share one movie class, so **one interception of `Display()` catches every
  menu**, vanilla, SkyUI and modded menus alike, without a list of menu names. (Confirm at runtime: log the function
  table address of two different menus' movies; UNVERIFIED that they match.)
- Plan for the picture: inside the intercepted `Display()`, point the graphics card at a texture of our own (cleared to
  fully transparent once per frame, before the first menu draws), let the menu draw, then put Skyrim's own target back.
  Skyrim's screen then shows no interface (nobody sees it anyway), and our texture holds only the interface.
- Transparency (UNVERIFIED, first thing to measure): drawn over a transparent texture with Scaleform's usual blending,
  the colour comes out multiplied by its transparency ("premultiplied"), which is the form Minecraft's overlay already uses
  in 5e-1. Whether the transparency channel itself comes out right depends on Scaleform's blend settings; test 1 below
  dumps one frame to a PNG to check. Fallback if it is wrong: our own blend setting while the menus draw.
- Searched for an existing mod to reuse: frame generation and upscaling mods for Skyrim (UFGU, SkyrimSE MFG) separate the
  interface from the world, but their code is not reachable or not open; Community Shaders' private textures are for the
  3D world only and its own menu is ImGui. None is a library we can depend on, so the interception is our own code (small).
- Parts drawn by the 3D renderer, not Scaleform, will be missing at first: the turning 3D item in the inventory, the
  skills menu's star constellations, the world map, and the blurred world behind menus. The skills menu and the map are
  the hard ones (UNVERIFIED how they draw); they come last.

## Which parts of the HUD show (PROPOSED)

Shown: health, magicka, stamina, shout meter, sneak eye, crosshair (Skyrim's; Minecraft's is hidden), notifications,
subtitles, the arrow count, the charge meters. Hidden at first: the compass (it would point at Skyrim's holding cell),
the activation prompt ("Open chest" for things in the holding cell) and the enemy health bar (enemies are Minecraft mobs,
which come with combat translation). Hiding uses the same HUD element paths as 5e-1 (vanilla paths; SkyUI may differ).
*Changed while building 6c-1 (Claude Code):* nothing is hidden. While he visits he stands in the Minecraft space cell, which
holds only invisible boxes, so there is nothing to point at, activate or fight there, and Skyrim's north is Minecraft's north
(Skyrim y is Minecraft -z), so the compass is right. Minecraft's crosshair, hotbar, hearts, hunger and effects are hidden.

## Getting the picture to Minecraft

- Skyrim copies the texture to memory the CPU can read through a small ring of staging textures (reading the one filled a
  frame earlier, so Skyrim never waits for the graphics card), into a new Skyrim-to-Minecraft triple buffer in shared
  memory. Link version 24. At 1920 x 1080 that is about 8 MB a frame, like 5e-1, which the owner's PC already handles.
- Saving (PROPOSED): send a frame only when the picture changed (a quick checksum); the HUD is still most of the time.
- Minecraft uploads it to a texture and draws it last, over its finished frame and in place of its own HUD.
- Later, if the copy costs too much: share the texture between DirectX and OpenGL directly (WGL_NV_DX_interop2), which
  skips the CPU. Not first, since it depends on the graphics driver (UNVERIFIED on the owner's card).

## Controls while a menu is open (PROPOSED)

- With no Skyrim menu open: as now (movement and look go to Skyrim), plus every other key Skyrim's control map binds
  (Tab, I, J, M, P, B, F for favourites, the hotkeys, Esc for his journal) and the mouse buttons go to Skyrim, through the
  same input queue. Minecraft's chat and command keys stay Minecraft's for tests only (T and /).
- With a Skyrim menu open: everything goes to Skyrim (keys, wheel, buttons, mouse movement). Skyrim's own pointer is a
  Scaleform menu too (the cursor menu), so it arrives in the picture; nothing extra to draw. Minecraft's camera stays
  still while a menu is open (Skyrim stops turning him itself).
- Skyrim pauses the world behind most menus, as in Skyrim. In multiplayer this cannot pause Minecraft: Minecraft keeps
  running (OPEN for the owner later: does the Dragonborn stand still and vulnerable while his inventory is open in
  Minecraft? Today's Skyrim online mods leave the world running).

## Steps (each tested by the owner)

1. **6c-1 picture:** intercept `Display()`, draw the interface into our texture, dump one frame to a PNG on a test key
   (checks transparency and that every menu is caught). Then the new picture buffer and Minecraft drawing it, HUD only.
   Test: the Dragonborn's health, magicka and stamina bars and crosshair appear in Minecraft; hurt him (fall) and the
   health bar moves.
2. **6c-2 menus and keys:** the rest of his keys and the mouse buttons go to Skyrim; everything goes to Skyrim while a
   menu is open. Test: Tab, inventory (equip a sword: Minecraft's drawing of him changes, from 5d-6a), magic, favourites,
   journal (save), level-up.
3. **6c-3 the 3D parts:** the inventory's 3D item, the skills menu, the map. Research when 1 and 2 pass.
4. Later: the compass and enemy health with real Minecraft targets (with combat), the efficiency item 1d(1) (Skyrim stops
   drawing its unseen world while he visits, which now also saves the interface work's cost).

## Risks

- A Skyrim update or a mod changing the movie class (Address Library protects the Present hook, not a function table
  entry read at runtime; reading it at runtime is the safer choice).
- Menus that draw into their own offscreen textures first (`kRendersOffscreenTargets`, `PreDisplay`) may need care.
- Sizes: Skyrim's picture size and Minecraft's window size differ; the interface is scaled to Minecraft's window
  (Scaleform lays out for Skyrim's size, so best when both are the same shape; 5e-1 sized Minecraft's window to Skyrim's,
  here Minecraft's window is the one on screen, so Skyrim's render size should follow Minecraft's: UNVERIFIED how).
