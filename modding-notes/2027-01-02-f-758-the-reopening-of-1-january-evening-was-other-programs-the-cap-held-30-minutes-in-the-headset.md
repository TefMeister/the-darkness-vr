# 2027-01-02: F-758, the reopening of 1 January evening read again: the hot part was OTHER PROGRAMS in the first seven minutes; with the cap on, the game alone ran 30 minutes in the headset under 95

Row DRK-099, fault F-758. Build PC, no game started, Fable, 2027-01-02 ~16:00. Read only: the collector's files of the run of
2027-01-01 20:59 to 21:36 (b158, real headset, 37 minutes, started from the Desktop icon), on the Gold Digger shelf
(`performance/2027-01-01_21-36-07_PC1_temperature.csv`, `..._21-36-06_PC1_samples.tsv`, `..._events.tsv`).

## What the run holds `[measured 2027-01-01, the collector's files, 1100 samples of 2 s, read 2027-01-02]`

| part of the run | hottest core, average / highest | time at 95 or more | whole chip | the whole PC's processor busy | the game's own share (of 20 threads) |
| --- | --- | --- | --- | --- | --- |
| minutes 0 to 3.7 | 98 / 100 | 95 % | 118 W | 87 % (samples: 73 to 95 %) | about 17 % (333 to 371 % of one thread) |
| minutes 3.7 to 7.3 | 93 / 100 | 44 % | 97 W | 58 % | about 15 to 17 % |
| minutes 7.3 to 37 (eight parts) | 77 to 82 / 92 at most | **0 %** | 60 to 74 W | 24 to 32 % | about 10 % (202 to 208 %) |

- **The cap was on for the whole run:** the six fast cores read 4,692 MHz on average in every part (a few samples higher at the very start
  and the very end, when the limit goes on and off).
- **The 14 % at the heat limit is all in the first seven minutes, and in those minutes most of the processor was used by something that is
  not the game:** the PC 73 to 95 % busy, the game 17 %. Which program it was is not in these files (the collector keeps the game's own
  numbers and the PC's total) and was not found. `[hypothesis]` a build or another session's heavy job that was still running when Tefa put
  the headset on; the heat watch named the same thing for the Silent Hill 2 run of that day (other programs 38 %).
- **From minute 7 to the end, 30 minutes in the real headset with the cap on: 77 to 82 degrees on average, 92 at the highest, not one
  sample at 95 or more, 60 to 74 W.** That is the run note 2027-01-01e asked for ("ten minutes in the street with the limit on, under 95
  throughout"), three times as long and worn. Which places of the game Tefa was in is not in the files.
- The game's own share was higher in the hot minutes (17 % against 10 %). Not explained: loading and the first scenes, or the game
  waiting worse when the processor is crowded.

## What this changes

- The reopening of 2027-01-01 (run 20:59) was not the game's own heat. The stopgap (the cap from the Desktop icon's start file) holds in
  the headset `[measured, n=1 run of 30 minutes]`.
- F-758 is NOT marked fixed: Tefa's words of 2027-01-01 stand ("for this mod to actually be released, this has to be dealt with"): the cap
  changes a setting of the player's PC and is this PC's stopgap. The fix inside the mod (threads told which cores to use, the waits that
  still wake too often, the drawing thread's share) is still to do and is the release blocker.
- For the priority rule (short runs, the game closed in between): with the cap on and nothing heavy running beside the game, a long run is
  safe on this PC by this run's numbers.
- A hint for the fix inside the mod: the run shows the game is content with about two threads' worth of work at 4.7 GHz and 60 to 70 W.
  The aim of the in-mod fix is that picture WITHOUT the PC-wide setting.
