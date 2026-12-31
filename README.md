# mqbar
(i actually wasted my time on this, its not vibecoded. it runs on minimal resources but might have some problems. there are probably a lot of things like this, but i decided i would write my own so i can easily customize it and it behaves exactly as i want it to)

Prerequisites:
- for building:
    - CMake and a C11 compiler
- runtime and compilation:
    - XCB library
    - (for optional audio support) ALSA library.
    there is a CMake build option `WITH_ALSA` (default `ON`) to choose whether you want to build with it

simple, kind of modular, lightweight status bar for dwm in C.
modify `inc/main.h` and the `#define`s in `inc/modules.h` for simple config, write your own modules in `src/modules.c` and define the prototypes in `inc/modules.h`. you're also of course free to patch wherever you like :)

most of the modules in here should run on every Linux system, using only mostly `proc` and `sysfs` along with standard include headers, but the volume is managed with `libalsa` which will work for most normal ALSA, PipeWire and PulseAudio setups but if your audio stack is really weird you might have to write your own module. i will happily accept sensible pull requests after adapting them to my liking.

if you use NetworkManager, i highly suggest adding a dispatcher script that sends a signal (by default RTMIN+2) to the program on connection change, otherwise set a positive interval for `mod_net` (I don't know about other managers, although they probably have similar functionality).

i suggest to steer away from spawning subprocesses in the loop, there's a reason why this is written in C and not a shell script; 99% of the time what you want to do can be done in code.

formatting changes are easily applicable in the `bar[]` array in `inc/main.h` and the `inc/module.h` header `#define`s