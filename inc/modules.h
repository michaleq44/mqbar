#pragma once

#include <stddef.h>

#define TEMP_HWMON_NAME "k10temp"
#define BAT_CAPACITY_PATH "/sys/class/power_supply/BAT0/capacity"
#define AC_ONLINE_PATH "/sys/class/power_supply/AC/online"
#define TEMP_CRITICAL 95
#define BAT_LOW 20

// uint64_t(usage%)
#define CPU_USAGE_FMT "%lu%%"

// long(temp)
#define TEMP_CRITICAL_FMT "^c#ff1100^[%ld\u00B0C]^d^"
#define TEMP_NORMAL_FMT "[%ld\u00B0C]"

// double(usedG), double(availableG)
#define MEM_USAGE_FMT "%.1f/%.fG"

#ifdef WITH_ALSA
// long(volume%)
#define VOL_MUTED_FMT "^c#77aabb^%ld%%^d^"
#define VOL_NORMAL_FMT "%ld%%"
#endif

// char*(connection)
#define NET_CONNECTION_FMT "%s"

// void
#define NET_WIRELESS_PLACEHOLDER_FMT "wireless"
#define NET_WIRED_FMT "wired"
#define NET_DOWN_FMT "down"

// unsigned long(charge%)
#define BAT_CHARGING_FMT "^c#99ffaa^%lu%%^d^"
#define BAT_UNPLUGGED_FMT "^c#ff1100^%lu%%^d^"
#define BAT_LOW_FMT "^c#ff9999^%lu%%^d^"

#define TIME_FMT "%H:%M:%S %d.%m.%Y"

int mod_cpu(char* out, size_t len);
int mod_temp(char* out, size_t len);
int mod_mem(char* out, size_t len);
#ifdef WITH_ALSA
int mod_vol(char* out, size_t len);
#endif
int mod_net(char* out, size_t len);
int mod_bat(char* out, size_t len);
int mod_time(char* out, size_t len);

void close_fds();