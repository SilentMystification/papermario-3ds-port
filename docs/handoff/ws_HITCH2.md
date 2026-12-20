# ws_HITCH2: scene transition hitch (open part)
Cause 1 (COINTEX2 warm replay: one flush per slice) is merged (7823b682e4, host test cointex2.sh with seeded fault).
Open, decided by the orchestrator: keep causes 2 and 4 unchanged until the console measures the transition.
- Cause 2 BTLPF: pf_wait (pm_prefetch.c:109-114) and bs_wait (:191) run an unclaimed job on the game thread; the comment at :107 says this was added because a starved core-1 job made the game thread spin 16 ms. Remove it only when a console frame-time capture of a battle end shows a spike at pf_wait.
- Cause 4 BTLLAG: map_prefetch at END_BATTLE (pm_map.c:461). A code read found no duplicate post. Fix only with a console capture that shows the second post.
Next step: CONSOLEQ1B then CONSOLEQ2 (console capture), then a coder with the capture as input. Delete this page when both causes are closed.
