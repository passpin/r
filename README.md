# FW174 Trial Runner

Experimental Android64 Geode add-on for Geometry Dash 2.2091. Starts only when the FW174 button on the main menu is pressed.

## Before starting

Enable Antic's Counter, select the one-click macro you want to test and enable Save On Finish. The runner uses the current macro and counting settings for the whole batch. It never changes the counter's physics, settings, timing or output.

Place queue.txt in the localcounter.fw174 mod save directory. Provide seven lines in the order FW174Free, FW174One, FW174F-1, FW174F1, FW174F-16, FW174F16, FW174Base. Each line contains the name, a space, then the compressed k4 level data. Supply only your own trusted local data. No levels or replays are bundled.

## Running

The runner opens temporary levels and looks for the Antics pause button and Count Macro control. It waits for a new matching Antics autosave before advancing. An autosave is not evidence of a successful click or a valid measurement. Check warnings, the replay name and each result independently. Timeouts, scene changes and unsupported menus can interrupt a batch. A missing save stops the run after two minutes.

Exit the test level to stop scheduling tests. A file named STOP next to queue.txt also stops the queue and must be removed before restarting. This does not cancel an Antics count already in progress. See run.log next to queue.txt for progress.

This is a test build. The host tests cover queue parsing and result identification only. Android gameplay compatibility needs device testing.

## Local physics diagnostics

Version 0.2 records a bounded trace when playing local editor levels named Unnamed 174 or beginning with FW174. No input or physics values are changed. physics.tsv in the mod save directory contains level, render number, event, event value, P1 position and vertical velocity, warp and the destruction object's ID and position. M marks an automated Antics run. S records the double-precision monotonic clock spacing in ps. E and O indicate the CBF settings allow or disable substeps. Q/q mark queued jump input timestamps, P/R button dispatch, B/A player step boundaries, X reset, D destruction call and C completion call. A destruction call alone is not proof of death. Measurements are buffered for 120 frames and limited to 65536 events per scene.

The regular seven-run sequence uses the Antics simulator and cannot prove native CBF compatibility. An enabled mod and a matching CBF measurement are separate claims. Inspect native play independently.
