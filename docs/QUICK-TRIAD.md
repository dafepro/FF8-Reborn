# FF8 Reborn + Quick Triad

One installer adds four Triple Triad features and two battle options to FFVIII Remastered. They work at Original or 60 FPS, independently of the game's 3× speed setting.

## Field movement at 60 FPS

The movement fix applies automatically to all fields. Characters keep their scripted speeds, even when they start running after a delay, as the MiniMog kid does in Balamb Garden. Each 60 FPS movement update covers half a step. Switching to Original or using the built-in 3× boost immediately returns to the game's full steps.

## Choose a hand

Pick and confirm your first five cards normally. The next time you choose a hand, the game displays those cards and highlights **Memory**. Press your usual confirm button to reuse them. You can still review and edit the hand before starting the match.

To pick different cards, move to **Manual** and confirm, or press Cancel. This applies to the current hand. The next match defaults to **Memory** again, using the latest hand you confirmed.

The mod remembers your hand for this game session. If a card is missing, including a duplicate, it goes straight to manual selection. Random and Sudden Death redeals keep their normal behavior.

## Play again

After a win, loss or draw, finish the trade and any dialogue. Release the controls and stay by your opponent. When field control returns, **Play again?** opens with **Rematch** highlighted. Press your usual confirm button to challenge the same opponent once. Choose **Finish** or press Cancel to leave. Neither this menu nor **Choose hand** needs a shortcut.

The game handles invitations, rules and quest events normally. The prompt skips the Queen of Cards, declined invitations and matches that continue automatically. Moving away, changing fields or a busy scene can prevent the prompt from appearing. If the original opponent leaves or another NPC steps in, the game will not issue a challenge to the wrong person. To skip the question after every match, turn off **Quick rematch** in Gameplay.

## Install or upgrade

1. Close FFVIII and its launcher. Keep a separate save from before you use the battle options. The game saves the resulting magic, AP, learned abilities and cards normally.
2. On Windows, run **FF8-Reborn-Quick-Triad-Setup.exe**. Check the detected Steam game folder and choose **Install**. You can upgrade earlier Quick Triad builds (`2a44a85`, `d651c9a`, `aadafac` and `8f5689c`) directly. You do not need to install standard Reborn first.
3. On Steam Deck, use **FF8-Reborn-Quick-Triad-Deck-Setup** instead. In Desktop Mode, mark the file executable in its properties and run it. Use the Deck build only on the Deck.
4. Launch through Steam and play. To change defaults, press **F8**, then **Tab** until **Gameplay** is highlighted and press **Enter**. Use the arrows to change a row. On a controller use **Select + Start**, switch sections with the shoulders and adjust with the D-pad.

Gameplay appears when Reborn recognizes the Steam EFIGS engine (English, French, Italian, German and Spanish) and all required engine calls match. It stays hidden on the Japanese engine and when forced engine stages are active. Card and item names use English.

**Keep this installer.** The upstream download links and **Download update** inside the game install standard Reborn and can replace these features. The optional HD texture pack is separate. To remove the mod, close the game and choose **Uninstall** in the same installer. This restores the original audio library and removes downloaded Reborn texture packs. It cannot undo progress already saved. To keep Reborn alone, switch the options off, choose **Off** for the target level and set GF AP to **1×**.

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

Use the [Windows build prerequisites](BUILD.md#building-the-installers) on `qol/quick-triad`. Run both commands from the repository root with paths to your local tools.

```powershell
$tools = @{ GlewInclude = 'C:\deps\glew\include'; Zig = 'C:\tools\zig\zig.exe' }
.\build.ps1 @tools
.\tests\quick-triad.ps1 @tools
```

The build produces `dist/FF8-Reborn-Setup.exe` and `dist/FF8-Reborn-Deck-Setup`. The packaged copies add Quick Triad to their filenames for identification. The test script runs the gameplay, settings, controller, card transition and display tests for both renderer configurations. Use `-Platform windows` or `-Platform deck` to run just one. The Deck tests exercise the Proton-targeted DLL logic on Windows. They do not start SteamOS.

For an in-game check, keep a separate save and compare inventory before and after One, Diff, All and a Direct trade with an outgoing card. Check that Memory stops at the final confirmation and that cancelling the menu allows manual picks. Confirm that Rematch starts one challenge and that Finish and Cancel leave you on the field. Try Draw on a partly stocked spell, then switch AP to 1× for a baseline. Compare the ability progress and EXP with a repeat battle at 2×.
