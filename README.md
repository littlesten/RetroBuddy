# RetroBuddy 0.13.5
Game Boy, Game Boy Color, Game Boy Advance, Mega Drive, PlayStation, Nintendo 64, PlayStation 2, GameCube, Xbox, Nintendo DS and PSP emulator for Steam Deck (Linux) and Windows 10/11. Only PlayStation 2 and Xbox need BIOS files.

Download the installers: [Steam Deck and Windows](https://github.com/littlesten/RetroBuddy/tree/downloads).

## Steam Deck
1. In Desktop Mode, extract RetroBuddy-SteamDeck-Installer.tar.gz.
2. Double-click `RetroBuddy Installer.sh` and choose Execute. (Or run it from a terminal.)
3. Choose Install. If RetroBuddy is already there you'll see Update, Reinstall and Uninstall instead.
4. Choose Restart Steam now when asked. Steam closes, RetroBuddy is added to your library with all its pictures, and Steam opens again. The desktop icon opens it through Steam too, so the controls work in Desktop Mode.

To update, run a newer installer and choose Update. Games, saves and settings are kept.
Everything lives in `~/RetroBuddy`: the program in `app`, your games in `roms` with a folder for each console.
To uninstall, run the installer again, or right-click RetroBuddy in the app menu. It can remove the Steam entry and pictures as well.
Before changing Steam's list of games it saves a copy beside it, called shortcuts.vdf.retrobuddy-backup.

## Windows
1. Extract RetroBuddy-Windows-Installer.zip and open `RetroBuddy Setup.exe`. Windows may show "Windows protected your PC", because the app isn't signed: choose More info, then Run anyway.
2. Choose Install. If RetroBuddy is already installed you'll see Update, Reinstall and Uninstall instead.

It needs no administrator rights. Everything lives in a RetroBuddy folder in your user folder: the program in `app`, your games in `roms` with a folder for each console. It adds a desktop icon and a Start menu entry.
If you used the older zip version, the installer moves its games over, and copies its box art and BIOS files. Your saves and settings carry on as they were.
To update, close RetroBuddy, run a newer installer and choose Update. Games, saves and settings are kept.
To uninstall, use Windows' list of installed apps, or run the installer again. BIOS files are left for you to delete, and a small copy of the uninstaller stays in Windows' temporary folder.

## Updates
- RetroBuddy looks for a new version when you open it, and asks before installing it. Choose Not now and it won't ask about that version again.
- To look yourself, go to Settings > Check for updates.
- To skip the question, turn on Install updates automatically. It downloads in the background and installs when you're in the library, never during a game.
- It closes and opens again by itself. Games, saves and settings are kept. If anything goes wrong, the version you had stays.
- This works in copies put in by the installer. It reads a public page, https://github.com/littlesten/RetroBuddy, and sends nothing but the request itself.

## Adding games
Choose Install games, pick any folder, and RetroBuddy moves (or copies) the games it recognises into its own console folders. Nothing is overwritten. You can also put games in `roms` yourself.

## Box art
A PNG or JPG with the same name as a game is used automatically. Put it beside the game, or in the `art` folder next to `roms` (optionally in a folder named after the console). Or select a game, choose Details, then Choose box art.

## Nintendo DS
- No BIOS needed. Works with .nds files, zipped or not. Games made only for the DSi don't work. Games for both do.
- Screen layout: Side by side, Stacked, or One at a time. Set it for every game in Nintendo DS settings, or for the game you're playing in the pause menu. A game keeps its own choice.
- With One at a time, press the right stick to swap screens.
- Touching the lower screen: use the Deck's touchscreen, the right trackpad (press it to touch) or a mouse. Or move the pointer with the right stick and hold R2 to touch.
- Press the left stick to blow into the microphone. For games that ask you to close the console, choose Close the lid for a moment in the pause menu.
- L2 is fast-forward (hold). Other extras: the back buttons, or hold View as on PlayStation.
- 3D detail: Original, 2x or 4x, from the next time you start a game. 2x and 4x need OpenGL 4.3, which the Deck has. The first few seconds can stutter.
- In-game saves from other emulators (.sav or .dsv) are picked up if they're beside the game with the same name.
- Rewind is off to begin with, as each moment is 18 MB. Turn it on in Nintendo DS settings.
- Cheats: value search, and Action Replay codes of 16 digits starting 0, 1 or 2.
- There's no online or local wireless play.

## PSP
- No BIOS needed. Works with .iso, .cso, .chd and .pbp files. Packed games are unpacked when you add them with Install games or the downloads folder.
- Homebrew: keep each program in its own folder inside `roms/PSP`, with its EBOOT.PBP in it. The folder's name is shown.
- Controls match the PSP: L1 and R1 are L and R, and the left stick is the analogue nub. R2 is fast-forward (hold).
- 3D detail: Original, 2x (standard) or 4x, from the next time you start a game. Try Original if a game slows down.
- Saves are kept as folders in `core/psp/SAVEDATA`, inside RetroBuddy's data folder (see Your data).
- No rewind. Save states work, and Carry on where I left off is saved when you close the game.
- Cheats: value search, and CWCheat codes of 16 digits (leave out the 0x) starting 0, 1 or 2.

## BIOS files
- Put a BIOS file anywhere in `roms`, or pick its folder with Install games, and RetroBuddy moves it to the `bios` folder for you. You can put it straight in `bios` too.
- They're recognised by what's inside, so any name is fine, and a zip works. Several can sit side by side: the one for each game's region is chosen.
- Settings, BIOS files shows what's been found and what's missing.
- They have to come from your own consoles.

## PlayStation
- Works with .cue and .bin, .iso, .chd and .pbp files. Keep a .cue beside its .bin files.
- Games on several discs show as one, as long as they're named the usual way: `Game (Disc 1).cue`, `Game (Disc 2).cue`. Swap discs from the pause menu.
- Each game has its own memory card. A card from another emulator (.mcr, .mcd or .srm) is picked up if it's beside the game with the same name.
- No BIOS file needed: a free replacement is built in. If a game won't start, one from your own console may help. Add it as above, then choose BIOS: Your own in PlayStation settings.
- PlayStation settings also has 3D detail (sharper graphics), Analogue sticks (turn off for games that only know the original pad) and Disc speed.
- Extras: see Back buttons below, or hold View and press R1 (fast-forward on or off), L1 (rewind), R2 (quick save), L2 (quick load) or Menu (pause).
- Cheats: value search, and GameShark or Action Replay codes starting 80 or 30.
- Core: PlayStation settings has a choice of two. Beetle PSX is the standard one and runs the most games. Ours is RetroBuddy's own, written from scratch, and early: expect some games to crash, glitch or not start. It has no sharper 3D detail yet. Memory cards work in both, but each core has its own save states. A change takes effect the next time you start a game.

## Nintendo 64
- Works with .z64, .n64 and .v64 files, zipped or not. No BIOS needed. It needs a graphics chip with OpenGL 3.3, which every Steam Deck has.
- Controls: left stick is the stick, right stick is the C buttons. A is A, X is B, B is C down, Y is C left, L2 is Z, R2 is fast-forward (hold). Change them under Settings, Nintendo 64 settings, Buttons.
- Extras: the back buttons, or hold View as on PlayStation.
- 3D detail: Original, 2x (standard) or 4x. If a game slows down, or bits of its scenery flicker, try Original.
- Rewind is off to begin with, as each moment is 17 MB. Turn it on in Nintendo 64 settings.
- Cheats: value search, and GameShark codes starting 80 or 81.
- Carry on where I left off is saved when you open the pause menu or close the game.

## PlayStation 2
- Needs a BIOS from your own console. See BIOS files. One is enough for every game.
- Works with .iso, .chd, .cso, .zso, and .cue with .bin files. Packed discs are unpacked when you add them with Install games or the downloads folder.
- Each game has its own 8 MB memory card, already formatted. It's named after the game file, so renaming the file starts a new card.
- Controls match the PlayStation controller. Extras: the back buttons, or hold View and press R1 (fast-forward on or off), R2 (quick save), L2 (quick load) or Menu (pause).
- PlayStation 2 settings has 3D detail (Original, 2x or 4x, from the next time you start a game) and Disc speed. Stay on Original if a game slows down: this console asks a lot of a Steam Deck.
- Cheats: value search, and raw codes of 16 digits starting 0, 1 or 2.

## GameCube
- No BIOS needed. Works with .iso, .gcm, .rvz, .ciso and .gcz files, and homebrew .dol files.
- Controls are laid out as on the GameCube controller: A is A, X is B, B is X, Y is Y, R1 is Z, and L2 and R2 are the L and R triggers, which know how far they're pressed. The right stick is the C stick.
- Each game's memory card saves are kept as separate files.
- 3D detail, Disc speed and the extras work as on PlayStation 2. The first time an effect appears there can be a short hitch, which doesn't come back.
- Cheats: value search, and raw Action Replay or Gecko codes of 16 digits starting 00, 02 or 04.

## Xbox
- Needs two files from an Xbox: the boot ROM (512 bytes) and the main BIOS (256 KB, 512 KB or 1 MB). The main BIOS has to be a modified or developer one: the emulator can't do the disc check a standard Xbox BIOS insists on. A blank hard disk is made for you.
- Works with .iso (full or trimmed), .xiso and .chd files.
- Controls match the Xbox controller: L1 is White, R1 is Black, View is Back and Menu is Start. L2 and R2 know how far they're pressed.
- Saves in games go to the console's hard disk, which all games share, as on a real Xbox.
- Games can't be sped up or slowed down, as the emulator keeps its own time.
- A save state can't be made while the game is writing to its disk. If you see that message, try again in a moment.
- Cheats: value search only.
- Around four in five of the games people have tested can be played in this emulator, and many ask a lot of a Steam Deck. Stay on Original 3D detail to begin with.

## PlayStation 2, GameCube and Xbox: what's different
- No rewind, as each moment is tens of megabytes. Save states work.
- Carry on where I left off is saved when you close the game, not when you pause.
- They need a graphics chip with OpenGL 3.3, or 4.0 for Xbox. Every Steam Deck has that.

## Back buttons (Steam Deck)
On every console: L4 pause menu, R4 fast-forward on or off, L5 rewind (hold, where there is rewind), R5 quick save.
Steam doesn't pass these on until you choose RetroBuddy's layout, once: in Gaming Mode, select RetroBuddy, choose the controller icon, then the current layout, then Templates, then RetroBuddy, then Apply. If it isn't listed, restart Steam.
Without the layout, set the back buttons yourself in Steam to the keys F6 (pause menu), F7 (fast-forward), F9 (rewind) and F10 (quick save).

## Downloads and the browser
Browser (R3, or F4) opens a browser inside RetroBuddy, starting on Google. The first time, it fetches the browser part from GitHub: about 125 MB on the Steam Deck and 160 MB on Windows.
- Controller: right stick moves the pointer, R2 or A clicks, left stick scrolls, B goes back, X types an address or search, Y reloads, View is the home page, L1 and R1 zoom, Menu shows downloads and L2 returns to the library. Choose a text box and a keyboard appears. The touchscreen, mouse and keyboard work too.
- What you download goes into the `downloads` folder inside RetroBuddy. You can put games there yourself as well.
- .zip, .7z and .rar files are unpacked, including ones split into parts, then each game goes into its console's folder. Files with a password can't be opened.
- Programs aren't downloaded, and nothing that is downloaded is ever run. Pages can't use your camera, microphone, location or files.
- Settings, Downloads: install automatically or be asked first; what happens while you play (download and install, download only, or pause everything); whether the original is deleted once it's installed; messages while playing; clear history; remove the browser.
- Downloads that haven't finished when you close RetroBuddy have to be started again.
- Only download games you're allowed to have, such as homebrew that its maker shares.
- The browser part is Electron, which is built on Chromium. It only gets security fixes through new versions of RetroBuddy, so keep RetroBuddy up to date, and avoid signing in to important accounts in it.

## Covers, details and descriptions
Settings, then Update game info, finds the cover, year, developer, genre and description for every game. No account or key needed. Details (Menu / F1) shows them for one game, where you can also update just that game or correct a wrong match.
- Everything is saved, so it works offline afterwards. Pictures you chose yourself are never replaced.
- Games are recognised by their contents, then by file name. If a name could mean several games, you're asked to pick. Homebrew often isn't listed.
- Game names are sent to Wikipedia, and to libretro and GitHub for pictures. Nothing is sent unless you choose it.
- Wikipedia limits how much can be fetched an hour. If a big library reaches that, run it again later and it carries on.
- Credits: game lists from the libretro database (CC BY-SA 4.0), covers from the libretro thumbnails project (artwork belongs to its publishers), descriptions from Wikipedia (CC BY-SA 4.0, shortened; each names its article), console logos from the Carbon theme for EmulationStation by Rookervik and others (Creative Commons, non-commercial; the logos are trademarks of their owners). RetroBuddy does not come with any covers or logos: your copy fetches them when you choose Update game info. Logos are drawn with NanoSVG (zlib licence).

## Controls (change them under Settings, for each console)
| | Game Boy / Color | Game Boy Advance | Mega Drive | Keyboard |
|---|---|---|---|---|
| Move | D-pad or left stick | same | same | Arrows |
| Game buttons | A, B | A, B, L1, R1 | X, A, B = A, B, C; L1, Y, R1 = X, Y, Z | X, Z (GBA also A, S). Mega Drive: Z, X, C and A, S, D |
| Start / Select (Mode) | Menu / View | Menu / View | Menu / View | Enter / Right Shift |
| Fast-forward (hold) | R2 | R2 | R2 | Tab |
| Fast-forward (on/off) | R1 | R3 | not set | F |
| Slow motion (hold) | L1 | L3 | L3 | Left Shift |
| Rewind (hold) | L2 | L2 | L2 | Backspace |
| Pause menu | Y | Y | R3 | Esc |
| Quick save / load | View+R1 / View+L1 | View+R2 / View+L2 | View+R2 / View+L2 | F5 / F8 |

View + Menu opens the pause menu on every console. In the Library: Search L2 / F3, Install games R2 / F2, Refresh View / F5.

## Your data
Settings, in-game saves, save states and cheats are kept outside the app folder, so replacing the app keeps them:
Deck `~/.local/share/RetroBuddy`, Windows `%APPDATA%\RetroBuddy`.
A `.sav` from another emulator is picked up if it sits beside the game with the same name.

## Logs
Each game keeps a log in the `logs` folder next to `roms`, in a folder for the console and then the game: `logs/PlayStation/Game name/logs.txt`. New sessions are added to the end, and old entries are removed once the file passes 512 KB.
It records the version, settings and core used, messages and errors, slow running, and when the picture goes blank or stops changing. With RetroBuddy's own PlayStation core it also records what the game was doing at that moment, and each time you open the pause menu.
The log stays on your device. It contains the game's file name, but not your saves or account details.

## What changed in 0.13.5
- Steam Deck: the browser's real window now shows RetroBuddy's bars too, so the buttons are there in Gaming Mode. It's on by default, as it is on Windows.

## What changed in 0.13.4
- Menus show how downloads and installs are getting on in the bottom left corner, such as Download 1/3 55%. Click it to open Downloads.

## What changed in 0.13.3
- The browser shows pages in a real window over RetroBuddy, with everything about the browser left as standard and its true name given to websites. This is for sites and captchas that refused the old way. It's on for Windows. On the Steam Deck it's off for now: turn it on in Settings, Downloads, Show pages in a real window.

## What changed in 0.13.2
- Fixed: the browser told web pages that nobody was using them, and gave the wrong pointer position. Some captchas and buttons failed because of it.
- Web pages can use your graphics chip. If that doesn't work on your computer, the browser switches back by itself, or use Settings, Downloads, Simpler page drawing.
- Downloads, opened from the browser, has a row to open the page in your usual browser, for sites that won't work in this one.

## What changed in 0.13.1
- Fixed: captchas, and other boxes that websites borrow from another site, couldn't be clicked in the browser.

## What changed in 0.13.0
- A browser inside RetroBuddy that works with a controller, for Gaming Mode.
- A downloads folder that RetroBuddy watches. Games are unpacked, sorted and added, by themselves if you like, even while you play.
- Install games opens .7z and .rar files, and zipped disc games.
- Everything in 0.12.1, which wasn't released on its own.

## What changed in 0.12.1
- Update game info fetches each console's logo for its tile in the library. In a console's settings, Logo picture lets you use a picture of your own, or go back to the plain name.
- Fixed: Update game info skipped a game's cover if the game had been looked up before but its picture was missing.
- Front page tiles and Continue show covers, with the last screen you saw beside Continue.
- A black screen is no longer used as a game's picture. The last proper one is kept.
- When new games turn up in your folders, RetroBuddy offers to get their covers.
- Each console has its own small drawing.

## What changed in 0.12.0
- RetroBuddy can update itself: a check when it opens, a Check for updates button, and a switch to install updates automatically.

## What changed in 0.11.0
- Plays Nintendo DS games, using the melonDS DS core, with three screen layouts and touch. No BIOS needed.
- Plays PSP games, using the PPSSPP core. No BIOS needed.

## What changed in 0.10.0
- Plays original Xbox games, using the xemu core. Needs a boot ROM and a modified or developer BIOS.
- BIOS files sort themselves: they're recognised in `roms` and Install games, and moved to `bios`.
- A PlayStation BIOS can have any name now.
- Settings, BIOS files shows what's there.
- Fixed: opening a second PlayStation 2 game without closing RetroBuddy could start it with the first game's graphics memory, which could cause glitches or a crash.

## What changed in 0.9.0
- Plays PlayStation 2 games, using the LRPS2 core. Needs a BIOS from your own console.
- Plays GameCube games, using the Dolphin core. No BIOS needed.

## What changed in 0.8.4
- An installer for Windows, which can also update, reinstall and uninstall. It replaces the zip you unpacked yourself.

## What changed in 0.8.3
- RetroBuddy's own PlayStation core shows a loading screen while a game starts, and a small Loading sign when the picture goes black during a load.
- Black loading screens are shorter with that core: while there's nothing to see or hear, it runs as fast as it can. Turn this off with Shorten black loading screens in PlayStation settings if a game misbehaves.
- The mouse pointer disappears in games when it isn't moving, and in the menus when you use the controller.
- The log notes how long each black loading screen took.

## What changed in 0.8.2
- RetroBuddy's own PlayStation core no longer waits forever when a game switches off the graphics channel as its last drawing finishes. This stopped Tenchu: Stealth Assassins after its loading screen.
- The log no longer reports European games as running slowly just after a restart.

## What changed in 0.8.1
- A log for every game, to help find faults. See Logs.

## What changed in 0.8.0
- RetroBuddy's own PlayStation core, as an early alternative to Beetle PSX.

## What changed in 0.7.0
- Plays Nintendo 64 games, using the Mupen64Plus-Next core.
- Back buttons for the pause menu, fast-forward, rewind and quick save on every console.
- A reminder of how to open the pause menu when a PlayStation or Nintendo 64 game starts.

## What changed in 0.6.0
- Plays PlayStation games, using the Beetle PSX core.
- Save states and rewind on PlayStation too. Rewind keeps five moments a second there.

## What changed in 0.5.0
- Update game info: covers, details and descriptions, with no login.
- A Details page for each game, replacing Options.
- Install games offers to fetch info for what it just added.

## What changed in 0.4.0
- Plays Game Boy Advance and Mega Drive games, using cores written for RetroBuddy. No BIOS files needed.
- Cheats for both: value search with larger numbers, CodeBreaker, GameShark, Action Replay and Game Genie codes.
- A Region setting for Mega Drive.

## What changed in 0.3.0
- Continue: go straight back into your last game.
- Box art, and Search by game or console.
- The installer adds RetroBuddy to Steam with a full set of pictures, and can remove it again.

## What changed in 0.2.0
- Steam Deck installer with Install, Update, Reinstall and Uninstall.
- The Library opens on your consoles. Pick one to see its games, sorted by name.
- Settings is a tab along the top. Install games and Refresh are at the top right.
- Install games: moves or copies games in from any folder.

## What changed in 0.1.2
- Finds games whose file name has no ending (such as .gbc).

## What changed in 0.1.1
- Menu controls are raised buttons with the key set into them.
- Labels follow what you last used: controller, or mouse and keyboard. Settings has a Button labels choice to force one.
- On a Steam Deck, controller labels show from the start, with a message if the app needs opening through Steam.
- The `roms` folder is the game folder until you choose another.
- Loose files in the `roms` folder are sorted into a folder for each console. Other folders you choose are never rearranged. Turn it off in Settings.
- Finds modified and translated Game Boy games and files with a copier header, picks up games added while the library is open, and says which files it couldn't recognise. (.7z and .rar files need extracting first.)

## Known limits
- Game Boy: rare cartridges (camera, motion sensor, multi-game) aren't supported. No link cable or rumble on any handheld.
- Game Boy Advance: no motion, light or rumble cartridges, and no e-Reader.
- Mega Drive: one player. No Mega-CD or 32X. A few sports games that save to a special memory chip (EEPROM) won't keep their saves.
- PlayStation 2, GameCube and Xbox: one player, no rumble or online play. Not every game runs, and heavy ones may be slow on a Steam Deck.
- Accuracy tests are in `tests/`.

## Licences
PlayStation games are run by Beetle PSX, Nintendo 64 games by Mupen64Plus-Next, GameCube games by Dolphin, PlayStation 2 games by LRPS2 and Xbox games by xemu: open-source cores under the GNU General Public License (version 2, or later for some; version 3 for LRPS2), kept as their own files in the `cores` folder. RetroBuddy's source is in RetroBuddy-Source.zip and shared under version 2 or any later version. `coresrc` there has the full source of the first two. The last three are too big to include, so it has the exact version, where to download it, and the changes made. RetroBuddy's own PlayStation core reads .chd discs with libchdr (BSD), which includes LZMA (public domain), Zstandard (BSD) and dr_flac (public domain). The built-in PlayStation BIOS replacement is OpenBIOS (MIT). Archives are opened with libarchive (BSD), XZ Utils (liblzma, 0BSD) and zlib. The browser part, fetched only if you ask for it, is Electron (MIT) with Chromium (BSD and others); its licences come with it. The texts are in `licenses`. If you pass RetroBuddy on, pass on the source too, or say where to get it.

## Building
`pip install ziglang`, get the SDL2 2.30 mingw development package and a Linux libSDL2, set SDL_WIN and SDL_LINUX, then `./build.sh linux` or `./build.sh windows`. `installer/make.sh` wraps the Linux build into the installer.
Source layout: core (what every console provides), gb and gbcore, gba and gba_cpu, md with mdsound, m68k and z80, detect (file recognition), cheats, rewind, store (saves, library), scrape and net (finding game info), info (the game page), play (game loop), screens (menus), ui (drawing, input). outside runs cores kept in their own files.
The outside cores: see `coresrc/README.md`.
