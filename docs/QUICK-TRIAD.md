# Quick Triad

This fork groups the cards **you win** in a single Triple Triad trade. With All, the five prizes clear together. With One or Diff, choose your prizes first. With Direct, the game still shows any cards going the other way. A draw or a loss keeps the original sequence.

## Playing

1. Use the installer built from this branch. To make one, follow [Building the installers](BUILD.md#building-the-installers) from the `qol/quick-triad` branch. Close the game and launcher before running `dist/FF8-Reborn-Setup.exe`.
2. Start the game through Steam. **F8 → Menu settings → Quick card rewards** starts on. On a controller, open the menu with **Select + Start** and toggle the option with **A**. The setting is saved in `FF8-Horizonte.ini` under `[TripleTriad]` as `QuickRewards=1` or `0`.
3. Keep this installer to uninstall this build. Applying an upstream renderer update can replace this feature. The optional HD texture pack is separate.

The setting appears when Reborn recognizes the Steam EFIGS engine and its timing hooks are available. It works independently of Original or 60 FPS and the game's 3× toggle. The Japanese engine and diagnostic runs with forced engine stages keep the usual behavior.

## How it works

The [card trade rules](https://hobbitdur.github.io/FF8ModdingWiki/technical-reference/field/field-opcodes/13a-cardgame/#trade-rules) determine which cards change hands. The existing Triple Triad loop checks the temporary trade tasks only after a human win against the computer. Once FFVIII starts animating the first prize, [the helper](../src/quick_rewards.h) moves the incoming animations to their shared cleanup frame and marks the receipt as seen. The game finishes the transfer and handles inventory, including duplicates and rare cards. The helper never edits the chosen cards, ownership, game clock or save files. A missing page or unexpected task layout leaves the game in control.

## Verification

The [reward tests](../tests/quick_rewards.cpp) compare a full simulated page on both sides of the board for every nonempty subset of prizes, invalid states and repeat calls. The [menu tests](../tests/quick_reward_settings.cpp) cover the toggle, controller input, persistence and localization. Use the toolchain from [BUILD.md](BUILD.md) with the same native capture setting as the packaged renderer.

```powershell
$libs = '-lopengl32','-lgdi32','-luser32','-lcomctl32','-lshell32','-lwinhttp','-ladvapi32'
foreach ($test in 'quick_rewards','quick_reward_settings','card_transition') {
    & $Zig c++ -target x86-windows-gnu -std=c++17 -O2 -UNDEBUG -DGEO_NATIVE_CAPTURE -DGEO_DIRECT_RENDERER "-I$GlewInclude" "tests/$test.cpp" -o "dist/$test.exe" @libs
    if ($LASTEXITCODE) { throw "$test build failed" }
    & "./dist/$test.exe"
    if ($LASTEXITCODE) { throw "$test failed" }
}
```

For a live check, save in a separate slot first. Compare the inventory before and after winning One, Diff and All. Try Direct with both an incoming and an outgoing card, then check a loss and a draw. Turn the option off and verify the individual receipts return. With Reborn's optional engine statistics enabled, a successful batch adds one line containing `grouped incoming card animations` to `FF8_geometry.log`.
