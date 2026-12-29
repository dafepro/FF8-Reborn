# FF8 Reborn + Quick Triad

Quick Triad **v1.8.0-qt.1** combines Reborn 1.8.0 with local bug reports, four Triple Triad features, two battle options and fixes for train rides, field movement, animation, dialogue and widescreen rendering. Windows and Steam Deck share the same version tag and have separate installers. The six options under **Gameplay** work at Original, 30 FPS and 60 FPS, including at 3× speed. The **Smooth Field Animations** option under **Display** requires 60 FPS in the field at normal speed.

## Changes in v1.8.0-qt.1

In **Display**, you can now override FPS for fields, the world map and battles separately. All three follow the main FPS setting by default. You can keep field animation at 60 FPS while running the world map at 30 FPS. With the world map set to 60, automatic recovery remains active. Changing a different scene's frame rate leaves that recovery in progress.

This release includes [Reborn's battle timing fix](https://github.com/Faga250885/FF8-Reborn/pull/58). If a graphics check finishes late, the renderer checks the current frame. A mismatch still triggers 30 consecutive checks.

Quick Triad releases temporary field and world textures in batches after presentation. This keeps driver waits out of the interval between the frame deadline and the swap. The log reports field and world batches separately. A long loading pause no longer adds a full frame of sleep or forces the next frame to catch up immediately.

When entering the world map at 60 FPS, the game checks whether the last 12 frames of the first 24-frame sample have already recovered to at least 58 FPS. If so, it stays at 60 and resumes the regular checks. This exception does not apply during train rides or recovery trials.

HD textures keep their original pixel values, including transparency and filtering at tile boundaries. Full pages can use an OpenGL upload buffer. If the driver cannot map it, the renderer returns to direct uploads. Battle replay can share a fully covered HD page until the game changes its contents. Earlier frames retain the previous image.

Dense battles such as X-ATM092 at Dollet could show the HUD over a black screen. Rebuilding the interpolated poses could exhaust the engine's 16,384 drawing slots. The renderer now reuses a continuous block at the end of the draw list only when every slot there belongs to geometry being replaced. If there is too little space, it keeps the original pose for that tick.

## World map performance in v1.7.9-qt.2

Select **60 FPS** and keep **HD textures** enabled. The game now collects temporary world texture names and frees them together after the frame limiter wait. Texture bindings and cache entries are cleared immediately. A texture still attached to the active framebuffer, an unknown texture or a change in graphics context takes the conservative path. The log records how many textures were released in each reporting interval and the average time per batch.

When the game repeatedly misses the frame budget, the map temporarily runs full updates at 30 FPS to preserve movement speed. Once the workload eases, it returns to 60. If the cost of a full update makes recovery ambiguous, the game tries a short run at 60 and spaces out unsuccessful attempts. The trial starts only on a complete game step. Train rides still use the stricter recovery rule. This feature leaves fixed lower rates and 3× speed alone.

The game can still slow down if a full update takes longer than 33 ms. Loading a new area can also cause a brief drop.

## Reborn 1.7.9 and Quick Triad

- **Smooth Field Animations** is the new name for HD animations. Your previous setting stays in effect. Reborn's setting is used if Quick Triad has no saved value.
- **Gameplay** still holds Draw to 100 and GF AP. Each action runs once. A saved Quick Triad choice takes priority over the corresponding Reborn Cheats setting. With neither set, the defaults remain Draw to 100 enabled and GF AP at 2×.
- The GF learning marker stays aligned as the selection moves between list rows. Animation blending safely restores overlapping poses, including during a change of field control. See the [four-disc reload tests](FIELD-SAVE-TESTS.md) for the earlier reload and NPC contact fixes.
- The fork retains [HD texture reuse, world map pacing and battle rendering optimizations](#performance-in-v178-qt1). The in-game updater continues to use only the Quick Triad release channel.

## Field movement in v1.7.8-qt.9

Keep **Smooth Field Animations** enabled under **Reborn → Display** for the full set of field improvements, including analog steering. The option applies to the controlled character on Western editions at normal speed and 60 FPS.

- Switch directly between walking and running. The new gait starts at the corresponding point in the previous stride and blends in over four ticks. Starting from rest or coming to a stop still takes six ticks.
- Reverse direction while moving. The displayed turn takes three ticks up to 90° and four ticks beyond that. Input and movement respond immediately.
- Run behind a walking NPC. A rejected step holds the visible pose, including the body's local offset, for up to eight ticks. Repeated contact after a successful step can extend that to twelve ticks. Releasing the controls ends the hold. Neither the player's location nor the collision result is changed.
- Party members following the player's trail keep their own strides through brief contact. The game can show their original poses until enough steps have been taken to identify each follower. Shared animation clips and actors that leave the trail keep the game's normal behavior.
- When a field script freezes the animation, holds a pose or controls a shorter loop, the carried stride gives way to the script.

## Display changes in v1.7.8-qt.8

The experimental **HD models** option has been removed. It subdivided the original triangles with little visible benefit. Town characters now use their original geometry. **Smooth Field Animations**, **HD textures** and **HD backgrounds** keep their existing settings. Any old model setting in the INI file is ignored.

The GF learning list now ignores icons behind the active panel when aligning a marked row. Field reports keep the last camera offset shown before Reborn opened.

## Field motion and menu fixes in v1.7.8-qt.7

- The **Smooth Field Animations** option blends each joint as one rotation during movement transitions, between animation frames and when a stride resumes. Different angle encodings of the same pose now produce the same joint orientation. Test by tapping forward briefly and releasing while in run mode.
- **Widescreen field scrolling** keeps the fractional camera position when presenting the scene in supported Western editions at normal speed and 60 FPS. This runs independently of Smooth Field Animations. Walk slowly across an area where the camera follows the player. In a local report, `Field camera` counts frames that tracked the player and frames that received a visible correction. Camera bounds, player coordinates and collision results remain under game control.
- **Widescreen menus** keep the two parts of the play-time label together, anchor the selection hand at its native tip, and align the marked learning row with the other ability icons.

At 3× speed, the game uses its original field timing. Returning to normal speed at 60 FPS restores widescreen camera correction. With **Smooth Field Animations** enabled, fine stick control, eased turns and joint blending also resume.

## Short steps and NPC contact in v1.7.8-qt.6

With **Smooth Field Animations** enabled, each transition starts from the pose visible on screen and blends toward the current walk, run or idle pose. A quick tap and release no longer carries the first running frame's rotation into later frames.

When following a moving NPC, a briefly blocked player can resume the same stride on the next successful step. This only affects the visible pose. The game still decides movement, collisions and when interactions start. Releasing the direction starts the normal stop blend. Staying blocked for more than eight ticks (about 133 ms) also lets the character settle into idle.

To check a scene, try a short tap from rest and hold forward behind a walking NPC. The **Field stride** line in a local report counts paused ticks and resumed strides. These counters apply to actor contact on supported Western editions. Ordinary stops at walls do not need an NPC pause.

## Field steering in v1.7.8-qt.5

In **Reborn → Display**, enable **Smooth Field Animations** and **60 FPS** with the game's **3×** speed off. In a town on a Western edition, walk or run in an open area and slowly circle the left stick. The player can steer through 256 headings. FFVIII still chooses when you start moving, your speed, room rotation and how you move along walls. This change applies to the controlled field character only.

The mod uses the first XInput controller with a recent reading. Steam Input should send a left stick, as a D-pad or keyboard mapping only supplies eight directions. A stale or conflicting sample, active dialogue, locked facing or a missing hook keeps the game's direction. The keyboard and D-pad retain eight-way movement. With any of these controls the model turns through the shorter arc over four to six frames on abrupt changes of direction. This visual transition does not delay a reversal or change the facing used for interactions.

In a local bug report, check **Field turns**. An increasing count for `intermediate` means the stick supplied finer headings. The `blended` count measures eased poses, so it can increase with digital controls too.

## Smooth Field Animations in v1.7.8-qt.4

This option is off by default. Open **Reborn → Display** during a playable field scene. Changes save immediately.

Set **Frame rate** to **60 FPS**, switch off the game's **3×** speed and enable **Smooth Field Animations**. Start walking from rest, release the controls, then repeat at a run. On supported Western editions, the field player eases into and out of the new limb pose over six ticks (100 ms). The blend changes only the visible pose. The game still controls speed, collision, encounter timing and script clocks. The blend uses changes in movement, controls and the current animation. Locked controls, active dialogue, shared clips and abrupt position changes cancel it.

### Checking a scene

**Local bug report** records animation transitions, blended ticks, turns and pauses during contact. The session log keeps the existing `field HD animations` label while the option is enabled.

## World map in v1.7.8-qt.3

Terrain keeps the widescreen camera even when the renderer cannot read a batch of vertices from the CPU. The log counts these batches under `projection-only batches`. HD pages now follow the current texture's wrapping and filtering settings when reused. The renderer also isolates its own pixel transfers from the game's buffer and row settings and refreshes its record of the drawing target when a texture disappears.

The `world update` entries in `FF8_geometry.log` compare elapsed time with approximate CPU time on the game thread. They also show how much time the thread spent in tracked drawing, full uploads and other texture calls during an update. A gap between elapsed and CPU time can reflect waiting or time spent running other threads. The CPU estimate is meaningful over many samples. These figures overlap with the `world timing` totals below.

## Transitions in v1.7.8-qt.2

At the end of a field movie, the renderer keeps the movie framing through brief gaps between decoder frames. This avoids repeatedly resizing HD backgrounds. The first resumed 60 FPS gameplay tick starts at 16.67 ms. Movie playback, input and scripted waits keep their original timing.

When a battle wipe ends before the battle camera is ready, Quick Triad keeps the current loading image full width. It crops the top and bottom proportionally, then hands off to the battle camera as soon as the widescreen replay succeeds. The original 4:3 option stays unchanged.

## Performance in v1.7.8-qt.1

Reborn 1.7.8 keeps random encounters on the original game clock. Quick Triad retains the later field animation, widescreen menu and battle wipe fixes described below.

* **Field transitions** read neighboring HD tiles together and keep four recent room images in memory. The texture loader also checks up to eight recent source pages so it can reuse identical pixels across uploads. Together the extra buffers use about 4 MiB.
* **World travel** checks projected terrain in pairs and reuses memory region information within each frame. The 60 FPS option can still switch to 30 when frames consistently run long and recover automatically. The game handles its own 3× speed.
* **Battles** check the first 30 frames synchronously. Once the scene is stable, the renderer starts its periodic comparison up to three frames early. If the driver cannot finish in time, the renderer checks the current frame synchronously.

For a slowdown on the world map, use the local bug report while travelling or check the `world timing` entries in `FF8_geometry.log`. Each mode has its own figures. At 60 FPS the budget is 16.67 ms. The p95 figure gives an upper bound on the time spent before the limiter in 95% of sampled ticks. The log counts gaps of 100 ms or more separately. Update, drawing and upload times can overlap. Sparse passes are draws that add a few HD tiles to a page. The `world timing` figures measure elapsed time on the game thread, including any driver waits.

## Field animation speed in v1.7.6-qt.10

At 60 FPS, switching between running, walking and standing still could gradually slow or freeze the animation while the character kept moving. The fix preserves each field actor's animation speed across those switches. It keeps scripted holds, changes to animation speed and movement distances intact.

Local field reports now show the model's animation position and clip length alongside the script cursor. The `full_step` value is the animation rate per original tick. A `split` value of 1 means the reported `step` is one part of that rate at 60 FPS.

## Widescreen battle entry in v1.7.6-qt.9

The flash and wipe into battle use the full widescreen picture. If Reborn cannot reconstruct a frame, it fills the width from the center of that frame, cropping the top and bottom as needed to preserve proportions. The sweep can resume on the next recognized frame. The original 4:3 setting and battle timing stay the same.

## Widescreen menus in v1.7.6-qt.8

With **General menus** set to **Widescreen**, the main menu and its submenus use one fixed frame. Opening **Item → Rearrange**, moving the cursor or backing out keeps the panels at the same size. Edge labels move together to preserve letter spacing. The title, opening save screen and battle results retain their own framing.

## Performance and stability in v1.7.6-qt.7

With **60 FPS** selected, the world map aims for 60 and temporarily returns to full 30 Hz simulation steps if the machine consistently falls behind. The change happens between complete steps. It takes at least four overruns and an average below 55 FPS over 24 frames to switch. Recovery checks 36 frames of work before the limiter waits, so an isolated fast frame cannot immediately flip it back. A machine that cannot sustain 30 FPS can still slow down. Your saved setting stays at 60. Original, 30 FPS and the built-in 3× booster retain their own timing.

HD texture processing now reuses valid uploads, combines adjacent tile updates and computes the same pixels with less work. In-game Exit clears the old graphics resources before another session. Field animation rates follow their actors across scene changes. Short world animations and scripted loops now play through their wrap points.

If the Memory prompt stops drawing, it stops accepting choices and returns to manual selection after eight missed ticks. The GF AP multiplier restores each unconsumed award separately after results.

## World map trains

With 60 FPS selected at normal speed, the world map draws a new view of the train and its camera every frame. The game advances the route, station stops and camera script 30 times a second. For each extra frame, Quick Triad places the cars halfway between the two known positions and samples the camera at the same time. It skips interpolation across large jumps, after a failed redraw and during adaptive 30 FPS travel. Unrecognized trains use the game's native timing. The game's 3× speed setting still controls boosted travel. Station scenes, carriage interiors and trains seen while walking keep their usual timing.

The game identifies a train ride through the party's [world-map vehicle ID](https://hobbitdur.github.io/FF8ModdingWiki/technical-reference/field/field-opcodes/10d-worldmapjump/) (16 through 22). The train leaving Timber uses ID 20 on rail 4. A local report opened during the ride shows the vehicle, whether interpolation was active, the rail, how many halfway frames were drawn and how many updates skipped blending.

## World map edges

Widescreen terrain keeps its full width when the game rounds the drawing area by a pixel or two. The renderer also checks horizontal and vertical terrain visibility independently so that a triangle can remain visible when one corner leaves the side of the screen. The inset map, atlas and intentional menu crops keep their own clipping rules.

## Local bug reports

1. Open Reborn as soon as you see a problem. The mod captures the game behind the menu before drawing it. To capture a different moment, close Reborn and open it again.
2. Choose **Display → Local bug report**. Type what happened or paste with Ctrl+V. Shift+Enter adds a line. You can also leave the notes blank and use just the controller.
3. Use Up and Down to choose attachments. **Screenshot** starts on when an image is available. **Attach save** starts off. It copies the displayed manual save only if the file is unchanged. It may be from an earlier scene. The mod never saves over your game or creates a resumable snapshot.
4. Choose **Save report** and press Enter or A. Use **Open folder** to see the result. **Cancel** discards the draft. Closing Reborn also clears any unsaved notes.

Each report gets its own dated folder in `%LOCALAPPDATA%\FF8-Reborn\BugReports`. The UTF-8 file `report.txt` contains your notes, version, settings, scene, recent changes in framing and background state, and available field, animation and dialogue status. The history covers up to 180 frames or four seconds. The optional `scene.bmp` is a single game image up to 1920 × 1080. The optional `.ff8` file comes from the most recently modified regular save in a single Steam profile. The option is unavailable if the profile is ambiguous or the file is busy.

When available, `Field camera before panel` shows the last field frame displayed before you opened Reborn. The `correction_px` values are the horizontal and vertical offsets in display pixels. A zero offset is normal on a stationary camera or a frame that lands on a whole pixel.

The history includes the recent average frame rate, worst frame time and count of intervals above 20 ms even with the FPS counter hidden. The world map section shows `adaptive_30=1` during a temporary slowdown response. The game log records each switch and counts HD texture uploads and readbacks.

This action sends nothing. Reborn's separate **Report a bug** entry is marked **Online** and does not read the local reports. Review notes, images and game saves before sharing them.

## Backgrounds and menus

When HD backgrounds are enabled, the outgoing room keeps its HD textures until its fade ends. In widescreen menus, opening an overwrite prompt leaves the save slots in place. Moving the pointer or changing the length of help text no longer shifts the whole page. Field dialogue and battle commands keep the gameplay framing when they are the only visible layer on the gameplay canvas.

## Field movement at 60 FPS

The movement fix applies automatically to all fields. Characters keep their scripted speeds, even when they start running after a delay, as the MiniMog kid does in Balamb Garden. Each 60 FPS movement update covers half a step. Switching to Original or using the built-in 3× boost immediately returns to the game's full steps.

Scripted animations that end in a held pose stay on their last frame. Loops return to the start of the range chosen by the game. This prevents the brief snap when the handstand kid in Timber gets up or goes back down.

## Dialogue at 60 FPS

Tap Confirm as usual. On the EFIGS build, Quick Triad now remembers a tap for one frame if it falls between script checks for the same ready message. This applies to one open message at a time. Choices, timed pauses and lines that the scene still controls keep their original behavior. Holding Confirm does not repeat it.

## Choose a hand

Pick and confirm your first five cards normally. The next time you choose a hand, the game displays those cards and highlights **Memory**. Press your usual confirm button to reuse them. You can still review and edit the hand before starting the match.

To pick different cards, move to **Manual** and confirm, or press Cancel. This applies to the current hand. The next match defaults to **Memory** again, using the latest hand you confirmed.

The mod remembers your hand for this game session. If a card is missing, including a duplicate, it goes straight to manual selection. Random and Sudden Death redeals keep their normal behavior.

## Play again

After a win, loss or draw, finish the trade and any dialogue. Release the controls and stay by your opponent. When field control returns, **Play again?** opens with **Rematch** highlighted. Press your usual confirm button to challenge the same opponent once. Choose **Finish** or press Cancel to leave. Neither this menu nor **Choose hand** needs a shortcut.

The game handles invitations, rules and quest events normally. The prompt skips the Queen of Cards, declined invitations and matches that continue automatically. Moving away, changing fields or a busy scene can prevent the prompt from appearing. If the original opponent leaves or another NPC steps in, the game will not issue a challenge to the wrong person. To skip the question after every match, turn off **Quick rematch** in Gameplay.

## Install or upgrade

[Windows installer](https://github.com/dafepro/FF8-Reborn/releases/download/v1.8.0-qt.1/FF8-Reborn-Quick-Triad-Setup.exe) | [Steam Deck installer](https://github.com/dafepro/FF8-Reborn/releases/download/v1.8.0-qt.1/FF8-Reborn-Quick-Triad-Deck-Setup)

**Upgrading from `212f4c0` or earlier?** Run the Quick Triad installer once to switch to this fork's update channel. The old in-game updater still downloads standard Reborn. You can install over the existing mod and keep your settings and textures. You can also [build the installers from this branch](#build-and-verify-this-branch).

1. Close FFVIII and its launcher. Keep a separate save from before you use the battle options. The game saves the resulting magic, AP, learned abilities and cards normally.
2. On Windows, run **FF8-Reborn-Quick-Triad-Setup.exe**. Check that the installer says **FF8 Reborn + Quick Triad**, confirm your game folder and choose **Install**.
3. On Steam Deck, use **FF8-Reborn-Quick-Triad-Deck-Setup** instead. In Desktop Mode, mark the file executable in its properties and run it. Use the Deck build only on the Deck.
4. Launch through Steam and play. To change defaults, press **F8**, then **Tab** until **Gameplay** is highlighted and press **Enter**. Use the arrows to change a row. On a controller use **Select + Start**, switch sections with the shoulders and adjust with the D-pad.

Gameplay appears when Reborn recognizes the EFIGS engine (English, French, Italian, German and Spanish) and its core engine calls match. Memory, Rematch, Draw and GF AP are checked separately. An incompatible option displays **Unavailable** and keeps its saved setting. Other working options and frame timing remain available. Gameplay stays hidden on the Japanese engine and when forced engine stages are active. Card and item names use English.

## Updates

Open **Display → Installed version** to check for the `-qt.` tag. Use **Display → Check for updates** and choose **Download update** when available. Once **Update ready** appears, save your game, close FFVIII and its launcher, then reopen the game.

The updater accepts only Quick Triad releases from `dafepro/FF8-Reborn` for your platform. New Reborn versions become available here after their changes are merged, tested and published by this fork. The loader ignores cached standard Reborn DLLs. **HD textures** still come from the original Reborn project through their separate menu option.

**Keep the Quick Triad installer.** Manually installing standard Reborn can replace this fork. To remove the mod, close the game and choose **Uninstall** in the Quick Triad installer. This restores the original audio library and removes downloaded Reborn texture packs. It cannot undo progress already saved.

## Play

| Gameplay setting | Initial value | How to use it |
| --- | --- | --- |
| Quick card rewards | On | Win and choose prizes normally. All incoming cards finish together. Under All that means five cards. Direct still shows outgoing cards. Draws and losses keep their usual sequence. |
| Hand selection | Memory | Offer the last hand in the card game. Set this to **Manual** to skip the prompt and always pick your own cards. |
| Quick rematch | On | Offer **Rematch** or **Finish** when you return to the same opponent after a match. |
| Track card level and Target card | Level 5, Elnoyle | Choose a level, then a card. After a win, gold numbers mark matching prizes from left to right. The display shows copies owned, the cost of one refinement and the resulting item. Level **Off** hides the guide. |
| Draw to 100 | On | A successful **Draw → Stock** fills that character's chosen spell up to 100, subject to available inventory space. Failure, Draw → Cast and drawing GFs stay unchanged. |
| GF ability points | 2× | Choose **1×**, **2×** or **4×**. Only GFs receiving AP benefit. Multiplied awards cap at 255 per GF per battle. Character and GF EXP stay unchanged. |

For example, **Elnoyle 7/10** above **Energy Crystal** means you need three more copies. Cards you brought into the match are included in the count. If you win the tracked card, the guide reads your inventory again on return to the field. The guide never chooses prizes or refines cards. The 110 targets follow the [card IDs](https://hobbitdur.github.io/FF8ModdingWiki/technical-reference/list/card-list/) and [Card Mod recipes](https://hobbitdur.github.io/FF8ModdingWiki/technical-reference/menu/gf-refinement/refine-abilities-default-values/#card-mod) for the standard game. Mods that change recipes may give different results.

## Settings file

Changes save immediately to `FF8-Horizonte.ini` beside `FFVIII.exe`. Existing choices take priority. The following are the defaults. If editing by hand, close the game first and keep unrelated sections intact.

```ini
[Display]
HDAnimations=0

[TripleTriad]
QuickRewards=1
ReuseHand=1
QuickRematch=1
CardTarget=52

[Battle]
Draw100=1
GFAP=2
```

Switches use 0 or 1. ReuseHand keeps the existing choice on upgrade, with 1 for Memory and 0 for Manual. CardTarget accepts card IDs 0 through 109, with -1 for Off. GFAP accepts 1, 2 or 4.

## Build and verify this branch

For new upstream merges, follow the [Quick Triad release guide](QUICK-TRIAD-RELEASES.md). The updater checks the fork's two feeds independently of the HD texture downloads.

Use the [Windows build prerequisites](BUILD.md#building-the-installers) on `qol/quick-triad`. Run both commands from the repository root with paths to your local tools.

```powershell
$tools = @{ GlewInclude = 'C:\deps\glew\include'; Zig = 'C:\tools\zig\zig.exe' }
.\build.ps1 @tools
.\tests\quick-triad.ps1 @tools
```

The build produces `dist/FF8-Reborn-Setup.exe` and `dist/FF8-Reborn-Deck-Setup`. The packaged copies add Quick Triad to their filenames for identification. The test script covers gameplay, settings, controllers, card transitions, field animation, camera scrolling, menu layout and rendering on both build profiles. Use `-Platform windows` or `-Platform deck` to run just one. The Deck tests exercise the Proton-targeted DLL logic on Windows. They do not start SteamOS.

For an in-game check, keep a separate save and compare inventory before and after One, Diff, All and a Direct trade with an outgoing card. Check that Memory stops at the final confirmation and that cancelling the menu allows manual picks. Confirm that Rematch starts one challenge and that Finish and Cancel leave you on the field. Try Draw on a partly stocked spell, then switch AP to 1× for a baseline. Compare the ability progress and EXP with a repeat battle at 2×.
