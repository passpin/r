# FW174 Trial Runner

Experimental Android64 Geode add-on for Geometry Dash 2.2091. Starts only when the FW174 button on the main menu is pressed.

## Before starting

Enable Antic's Counter, select the one-click macro you want to test and enable Save On Finish. The runner uses the current macro and counting settings for the whole batch. It never changes the counter's physics, settings, timing or output.

Place queue.txt in the localcounter.fw174 mod save directory. Provide seven lines in the order FW174Free, FW174One, FW174F-1, FW174F1, FW174F-16, FW174F16, FW174Base. Each line contains the name, a space, then the compressed k4 level data. Supply only your own trusted local data. No levels or replays are bundled.

## Running

The runner opens temporary levels and looks for the Antics pause button and Count Macro control. It waits for a new matching Antics autosave before advancing. An autosave is not evidence of a successful click or a valid measurement. Check warnings, the replay name and each result independently. Timeouts, scene changes and unsupported menus can interrupt a batch. A missing save stops the run after two minutes.

Exit the test level to stop scheduling tests. A file named STOP next to queue.txt also stops the queue and must be removed before restarting. This does not cancel an Antics count already in progress. See run.log next to queue.txt for progress.

This is a test build. The host tests cover queue parsing and result identification only. Android gameplay compatibility needs device testing.
