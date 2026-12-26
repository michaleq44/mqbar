# mqbar
(i actually wasted my time on this, its not vibecoded. it runs on minimal resources but might have some problems. there are probably a lot of things like this (notably `dwmblocks`) but i decided i would write my own so i can easily customize it and it behaves exactly as i want it to)


simple, kind of modular, lightweight status bar for dwm in C.
modify `inc/main.h` and the `#define`s in `inc/modules.h` for simple config, write your own modules in `src/modules.c` and `inc/modules.h`. you're also of course free to patch wherever you like :)


the code by default spawns a pulseaudio ctl subprocess to listen for volume change signals. it will work on any modern installation with PipeWire or PulseAudio. i recommend using it but if you dont want to you're free to write your own alsa listener and submit a pull request. or just set a positive interval but that feels weird with volume switches. though if you exclusively use keybinds and dont mind a small delay whenever you actually use pavucontrol or something you can just add the signal to this program (by default RTMIN+1) on keypress.


if you use NetworkManager, i highly suggest adding a dispatcher script that sends a signal (by default RTMIN+2) to the program, otherwise set a positive interval (I dont know about other managers, probably have similar functionality).

i suggest to steer away from spawning subprocesses in the loop (the `pactl` persistent subprocess is not the best either but i really dont want to write any more ALSA boilerplate), 99% of the time what you want to do can be done in code.

formatting changes are easily applicable in the `fmt` constant and the `mod_*` functions' `return` clauses