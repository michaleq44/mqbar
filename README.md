# mqbar
simple, kind of modular, lightweight status bar for dwm in C.
modify `inc/main.h` for simple config, write your own modules in `src/modules.c` and `inc/modules.h`. you're also of course free to patch wherever you like :)


the code by default spawns a pulseaudio ctl subprocess to listen for volume change signals. it will work on any modern installation with PipeWire or PulseAudio. i recommend using it but if you dont want to you're free to write your own alsa listener and submit a pull request. or just set a positive interval but that feels weird with volume switches. though if you exclusively use keybinds and dont mind a small delay whenever you actually use pavucontrol or something you can just add the signal to this program (by default RTMIN+1) on keypress.


if you use NetworkManager, i highly suggest adding a dispatcher script that sends a signal (by default RTMIN+2) to the program, otherwise set a positive interval (I dont know about other managers, probably have similar functionality).