# LiveSplit

Expanded can time an Any% Adventure run and drive [LiveSplit](https://livesplit.org/)
on the same computer.

## Setup

1. For a standard Adventure, use **Edit Splits** in LiveSplit to create 21 segments for the 16 trophy races, the
   four hub bosses and N. Oxide.
2. Right-click LiveSplit and choose **Control > Start TCP Server**. Keep the
   default port, `16834`.
3. From Expanded's main menu, turn on **LiveSplit** under **Options > Game > Adventure**, or set
   `live_split = true` under `[Adventure]` in `config.ini`.

Start the LiveSplit server before the run. Expanded looks for it every two
seconds. The timer can only start while connected. Splits missed during a
disconnection are not sent later.

## What it does

- **Start:** on gaining control in N. Sanity Beach with a new one-player Adventure.
  A save with progress does not start a run.
- **Split:** on crossing the line first in a trophy or boss race, once per race.
  The order does not matter to Expanded, so put your segments in the order you
  race. A lost race does not split.
- **Finish:** on winning the race from N. Oxide's garage.
- **Reset:** on returning to the main menu before the end, or on loading a save or
  a quick state.

In custom Adventures, prepare your segments for the route you plan to take.
Splits follow the trophy portals and boss garages even when they share a track
or the boss characters change. LiveSplit stops after the last configured segment.

Expanded sends real time without loading as LiveSplit's **Game Time**. LiveSplit's own
**Real Time** includes loading. Choose which one to show with **Compare Against** in
LiveSplit. Time in the pause menu and driving between hubs count in both.

The game log records each split.
