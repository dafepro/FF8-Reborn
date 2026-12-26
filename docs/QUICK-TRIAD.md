# FF8 Reborn + Quick Triad

One installer adds four Triple Triad shortcuts and two battle options to FFVIII Remastered. Manage them under **F8 → Gameplay**. They work at Original or 60 FPS, independently of the game's 3× speed setting.

## Install or upgrade

1. Close FFVIII and its launcher. Keep a separate save from before you use the battle options. The game saves the resulting magic, AP, learned abilities and cards normally.
2. On Windows, run **FF8-Reborn-Quick-Triad-Setup.exe**. Check the detected Steam game folder and choose **Install**. You can upgrade the previous Quick Triad build (`2a44a85`) directly. You do not need to install standard Reborn first.
3. On Steam Deck, use **FF8-Reborn-Quick-Triad-Deck-Setup** instead. In Desktop Mode, mark the file executable in its properties and run it. Use the Deck build only on the Deck.
4. Launch through Steam. Press **F8**, then **Tab** until **Gameplay** is highlighted and press **Enter**. Use the arrows to select and change a row. On a controller use **Select + Start**, switch sections with the shoulders and adjust with the D-pad.

Gameplay appears when Reborn recognizes the Steam EFIGS engine (English, French, Italian, German and Spanish) and all required engine calls match. It stays hidden on the Japanese engine and when forced engine stages are active. Card and item names use English.

**Keep this installer.** The upstream download links and **Download update** inside the game install standard Reborn and can replace these features. The optional HD texture pack is separate. To remove the mod, close the game and choose **Uninstall** in the same installer. This restores the original audio library and removes downloaded Reborn texture packs. It cannot undo progress already saved. To keep Reborn alone, switch the options off, choose **Off** for the target level and set GF AP to **1×**.

## Play

| Gameplay setting | Initial value | How to use it |
| --- | --- | --- |
| Quick card rewards | On | Win and choose prizes normally. All incoming cards finish together. Under All that means five cards. Direct still shows outgoing cards. Draws and losses keep their usual sequence. |
| Reuse last hand | On | Confirm a hand manually once. At the next empty hand picker press **F6** or hold **Select** and tap **X**. The game picks the same five cards, including duplicates. Review the hand and confirm normally. |
| Quick rematch | On | Press **F7** or **Select + Y** during a match to queue one more challenge. Repeat to cancel. After the match release the controls and stay in place. |
| Track card level and Target card | Level 5, Elnoyle | Choose a level, then a card. After a win, gold numbers mark matching prizes from left to right. The display shows copies owned, the cost of one refinement and the resulting item. Level **Off** hides the guide. |
| Draw to 100 | On | A successful **Draw → Stock** fills that character's chosen spell up to 100, subject to available inventory space. Failure, Draw → Cast and drawing GFs stay unchanged. |
| GF ability points | 2× | Choose **1×**, **2×** or **4×**. Only GFs receiving AP benefit. Multiplied awards cap at 255 per GF per battle. Character and GF EXP stay unchanged. |

The last hand is remembered only for the current session. The picker checks every copy before starting and stops if you intervene. It leaves Random deals and Sudden Death redeals alone. Custom Reborn controller bindings take priority over the two new combinations.

A rematch uses the game's field challenge button once control returns. It preserves invitations, rule prompts and post-game events. It cancels if the field, player position or target changes, or if the field stays busy for too long. It skips the Queen of Cards. If the shortcut says the rematch is unavailable, challenge the NPC manually.

For example, **Elnoyle 7/10** above **Energy Crystal** means you need three more copies. Cards you brought into the match are included in the count. If you win the tracked card, the guide reads your inventory again on return to the field. The guide never chooses prizes or refines cards. The 110 targets follow the [card IDs](https://hobbitdur.github.io/FF8ModdingWiki/technical-reference/list/card-list/) and [Card Mod recipes](https://hobbitdur.github.io/FF8ModdingWiki/technical-reference/menu/gf-refinement/refine-abilities-default-values/#card-mod) for the standard game. Mods that change recipes may give different results.

## Settings file

Changes save immediately to `FF8-Horizonte.ini` beside `FFVIII.exe`. Existing choices take priority. The following are the defaults. If editing by hand, close the game first and keep unrelated sections intact.

```ini
[TripleTriad]
QuickRewards=1
ReuseHand=1
QuickRematch=1
CardTarget=52

[Battle]
Draw100=1
GFAP=2
```

Switches use 0 or 1. CardTarget accepts card IDs 0 through 109, with -1 for Off. GFAP accepts 1, 2 or 4.

## Build and verify this branch

Use the [Windows build prerequisites](BUILD.md#building-the-installers) on `qol/quick-triad`. Run both commands from the repository root with paths to your local tools.

```powershell
$tools = @{ GlewInclude = 'C:\deps\glew\include'; Zig = 'C:\tools\zig\zig.exe' }
.\build.ps1 @tools
.\tests\quick-triad.ps1 @tools
```

The build produces `dist/FF8-Reborn-Setup.exe` and `dist/FF8-Reborn-Deck-Setup`. The packaged copies add Quick Triad to their filenames for identification. The test script runs the gameplay, settings, controller, card transition and display tests for both renderer configurations. Use `-Platform windows` or `-Platform deck` to run just one. The Deck tests exercise the Proton-targeted DLL logic on Windows. They do not start SteamOS.

For an in-game check, keep a separate save and compare inventory before and after One, Diff, All and a Direct trade with an outgoing card. Confirm that F6 stops at the question, F7 can be cancelled and moving away prevents the next challenge. Try Draw on a partly stocked spell, then switch AP to 1× for a baseline. Compare the ability progress and EXP with a repeat battle at 2×.
