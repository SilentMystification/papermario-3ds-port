# ws_JINGLE: HOME banner jingle = the next chapter song (Haiku)
Worktree build3ds/wt/JINGLE, branch JINGLE. Read CLAUDE.md. The user's wish: the jingle on the HOME menu is the song that plays between chapters.
## Facts
- Banner audio today: the kit placeholder chime ${PM_ART}/banner.wav (3ds/CMakeLists.txt:580-581, bannertool makebanner -a). A banner wav must be 16-bit PCM, at most 3 s (read bannertool usage in /home/andrew/Documents/GitHub/ctr-devkit/ to confirm the limit).
- Songs: include/enums.h:346-347: SONG_CHAPTER_END 0x40, SONG_CHAPTER_START 0x41. First read src/effects/gfx/chapter_change.c and the code that plays the card between chapters to find which song plays there (GUESS: 0x41).
- The BGM files are in /home/andrew/Documents/GitHub/papermario-3ds-port/assets/us/audio (git-ignored, never commit).
## Task
1. Find out whether a tool exists to render a BGM (midi-like seq + instrument bank) to wav on this PC: grep 3ds/tools, tools/, /home/andrew/Documents/GitHub/ttyd-3ds (build/audio_title.wav shows the TTYD port made one), ctr-devkit. If one exists, make 3ds/tools/make_jingle.py (local only, output build3ds/out/disc_art/banner.wav, first 3 s, with a short fade out) and wire it like the banner in build.sh and CMakeLists.txt (generated wav when it exists, else the kit chime).
2. If NO tool exists: do not write a synth. Hand back the list of options with file:line facts (for example: the port's own audio path can play the song in Azahar and a dump tool can capture it: read how audiostat or the audio output can be captured). The orchestrator then decides.
3. Build, read the last 20 lines, commit changed files. No console. Max 2 Azahar runs.
