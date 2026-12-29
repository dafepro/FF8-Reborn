# Field animation and save compatibility

Four new saves, one per disc, reopened in the game with Reborn disabled. All eight input and output files decoded to 8,192 bytes each and passed both checksum checks. The tests reproduced two transient animation errors. We saw no evidence that either error corrupted a save. The sample only covers the checkpoints below.

## What changed

1. At 60 FPS a field actor can have a temporary half-step between script updates. A reload could reuse its slot, address, model and script. In the failing test a new native step of 8 inherited the old full step of 16. The engine now returns the full step on pause when it still owns the value. It discards stale state when the field clock restarts or the graphics context is destroyed. A normal resume still completes the correct signed step, including at frame counter wrap. The shared timing change applies with smoothing on or off.
2. A new party leader or script could inherit a blocked running pose from the preceding two ticks. The first pose after a discontinuity now keeps only contact measured on that tick. This preserves real contact while the new script takes control.

Neither change edits save files or changes their format. The focused regressions are in [field_pose.cpp](../tests/field_pose.cpp) and [field_handoff.cpp](../tests/field_handoff.cpp).

## Four round trips

We used the English Windows Steam version of FFVIII Remastered. Each input went into an isolated profile. We enabled smooth field animations, loaded the checkpoint, made a manual save in a different empty slot, closed the game and loaded that output with Reborn disabled. The control run retained the test profile redirect and input and capture tools. We checked that play resumed and menus worked.

| Disc and public source | Checkpoint | Mode and ID | Story value | Elapsed | Result |
| --- | --- | --- | ---: | ---: | --- |
| [1 · FF8 demaster issue 51](https://github.com/MaKiPL/FF8_demaster/issues/51#issuecomment-991967900) | Dollet communications tower, active countdown | Field 310 | 125 | 47 s | Reopened |
| [2 · FF8 demaster issue 18](https://github.com/MaKiPL/FF8_demaster/issues/18#issuecomment-1361251407) | D-District Prison, floor 6, Zell alone | Field 795 | 427 | 99 s | Reopened |
| [3 · Proton issue 3040](https://github.com/ValveSoftware/Proton/issues/3040#issuecomment-4597467849) | Esthar City, with Edea in the party | World 422 | 2000 | 46 s | Reopened |
| [4 · Aladore384 via FF8.fr](https://www.ff8.fr/telechargements/programmes) | Ultimecia Castle, before the final encounter | Field 596 | 4005 | 55 s | Reopened |

We validated 51 public fixtures with 50 distinct decoded blocks. The set included 24 PC files and 27 PS1 saves wrapped for the PC version without changing the decoded block. Disc 4 used a converted PS1 checkpoint. Only the four rows above received the full save and reload comparison. No save data is distributed here.

**All eight character records matched in every pair**, including magic and junctions. We also verified that the party, both wallets, inventory and item order, Triple Triad cards and history, current and previous field, main story progress and field variables 256–1023 stayed the same. GF experience, learned abilities and AP matched.

**Observed differences** included headers, save counters, elapsed time and position data. Dollet's countdown lost exactly 47 seconds. Current GF HP increased on discs 1 and 2. We also saw temporary variable changes on discs 1 and 2, a Garden orientation change on disc 3 and differences in undocumented Chocobo World bytes on discs 2 and 4. The control run reloaded the outputs. Identical movement and resaving from the same inputs without Reborn would be needed to attribute every difference.

## Ten scenarios

| Scenario | What we verified | Limits |
| --- | --- | --- |
| 1. Save with the feature enabled and load without Reborn | Four live round trips and decoded comparisons above | Four checkpoints |
| 2. Reload the same room | Returned to the castle in the same process and moved. Loaded the same prison floor at two story states. Automated tests reused actors before and after the first displayed frame, with smoothing enabled and disabled. | Exact stale-step failure reproduced in simulation |
| 3. Scripted control and timers | Dollet countdown, save point, tower exit from 310 to 308, X-ATM092 scene and battle entry. Simulated locked movement and dialogue. | Used assists during the session. Stopped before completing the escape. |
| 4. Diagonals, triggers and interactions | Keyboard diagonals in the castle and tower, prison stairs, save points and Lunar Base guard interaction | No dedicated ladder test |
| 5. Party changes | Solo Zell and a full party on the same prison floor, Edea near Esthar and the Lunar Base party. Simulated leader changes while blocked. | No live Laguna sequence |
| 6. Menus, battles, cards and world map | Completed a Bite Bug battle and rewards, returned to the world map, entered the Lunar Base guard's Triple Triad rules and backed out to field control | Stopped at the rules screen |
| 7. Timing and settings | Switched 60 to 30 to 60 and toggled 3× and normal speed in game. Covered Original, 30, 60 and speed changes in automated tests. | Windows game session |
| 8. Sustained NPC contact and extended play | Repeated blocked steps, redraws, follower movement, reloads and transitions in the long simulation below | No multi-hour live playthrough |
| 9. Controller and keyboard fallback | Automated stick headings, dead zone, conflicting directions, D-pad, disconnects and leader ownership. Keyboard movement tested in game. | No physical controller or Deck used in this pass |
| 10. Late and unusual scenes | Ultimecia Castle and Lunar Base in game. Automated special poses, scripted holds, unusual clip selectors and returning control. | Other late-game scripts remain untested |

## Builds and automated checks

- The Quick Triad fork passed 96 checks, 48 for each renderer configuration.
- The [upstream follow-up](https://github.com/dafepro/FF8-Reborn/commit/b3b439d290ad29bced855207003fdc7907e5a3c1) built on Reborn 1.7.9 and passed 74 checks. Two optional `texture_small` cases skipped because the game's shader dump was unavailable. All field tests ran.
- A local synthetic stress run passed separately for both renderer configurations on the follow-up. Each run covered 1,200,000 ticks, 1,600,000 pose draws, 430,000 blocked probes, 1,000 reloads, 1,000 leader changes and 6,091 simulated disconnects. All 639,000 script calls saw the expected full rates. Actor and keyframe bytes were restored after each draw and 400,000 redraws matched the original pose.

The automated runs used Windows with assertions enabled for both Windows and Steam Deck build configurations. Live play used an instrumented build of [the original animation change](https://github.com/Faga250885/FF8-Reborn/pull/46) with both fixes before the move to 1.7.9. The movement sources were unchanged by that move. The final branch received the build, regression and stress runs. Physical Deck, Japanese game builds and exhaustive story progression remain unverified.
