# Achievements (Recomp Achievements)

Tag Force 3 Recomp supports **Recomp Achievements**, the achievement system of [RecompLauncher](https://recomplauncher.com).
They only work when the game is started from RecompLauncher: started any other way, the exe behaves exactly as before.

The set is our own, inspired by the categories of the RetroAchievements set for this game (story, Duelist Level, collection, special wins); no RetroAchievements logic or text is copied.

## How it works

This is an **events** list: the runtime fires short event names and RecompLauncher's hosted list maps each name to an
achievement (format: [`third_party/rl_achievements/SPEC.md`](../third_party/rl_achievements/SPEC.md)). The list (saved in the RecompLauncher developer hub; `console` is `psx` because the hub has no PSP entry yet, and an events list
reads no console memory) is [`tools/achievements/tf3_events.json`](../tools/achievements/tf3_events.json).

Code: [`runtime/mods/achievements.cpp`](../runtime/mods/achievements.cpp). Events come from two places:

| Source | Events |
|---|---|
| The save the game writes or loads (`DATA0`) | `wins_1/10/50/100/250`, `streak_5/10/20`, `cards_100/500/1000/2000`, `dp_100000/500000`, `level_10/20/30/40/50` |
| The movies the game opens | `credits` (`TF3_staffroll_a.pmf`), `credits_2` (`TF3_staffroll2_a.pmf`), `exodia_win` (`exodia_finish.pmf`), `destiny_board_win` (`ouijaboard_final.pmf`) |

Save layout used (Tag Force 3, ULES-01183), checked against the game's own Status, List of Duelists and Card Album screens:

| Offset | Meaning |
|---|---|
| `0x0FDF4` | u32 duelist level minus 1 (Status screen) |
| `0x0FDF8` | u32 duelist EXP |
| `0x0FDFC` | u32 current DP |
| `0x0FE00` | u32 DP earned in total |
| `0x10F10` | u32 wins, losses, draws, current win streak, best win streak, current losing streak |
| `0x10F3C + (No. - 1) * 8` | u16 wins, losses, draws against each duelist (List of Duelists number) |
| `0x11BA8 + card * 4` | 3627 entries: byte 0 flags (4 = in the album), byte 1 copies owned, byte 2 deck limit |

The Exodia and Destiny Board movies also play when the CPU wins that way, so `exodia_win` and `destiny_board_win` are
fired at the next save only when it has one more win than the save before the movie.

## Fair play

Following the Recomp Achievements rules, unlocks count as **Casual** (not Ranked) after loading a save state (F12),
turning fast-forward on, or using "Unlock everything". Achievements reached by an existing save fire when it loads,
also as Casual.

## Testing

Start the exe with `RL_SESSION` pointing at a named pipe that plays RecompLauncher's side and prints what arrives
(any line-based JSON reader works; RecompLauncher's dev tools show the same log). With the save of a finished run you
should see `hello`, `save_loaded`, then the events the save already earns.

## License

The SDK in `third_party/rl_achievements` is under the **Recomp Achievements License 1.0** (free for games; the license
and copyright notice must stay with it). It bundles rcheevos and cJSON (MIT). See [`THIRD_PARTY.md`](../THIRD_PARTY.md).
