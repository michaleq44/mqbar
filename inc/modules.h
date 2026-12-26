#pragma once

#include <stddef.h>

#define TEMP_HWMON_NAME "k10temp"
#define BAT_CAPACITY_PATH "/sys/class/power_supply/BAT0/capacity"
#define AC_ONLINE_PATH "/sys/class/power_supply/AC/online"
#define TEMP_CRITICAL 95
#define TIME_FORMAT "%H:%M:%S %d.%m.%Y"
#define BAT_LOW 20

int mod_cpu(char* out, size_t len);
int mod_temp(char* out, size_t len);
int mod_mem(char* out, size_t len);
int mod_vol(char* out, size_t len);
int mod_net(char* out, size_t len);
int mod_bat(char* out, size_t len);
int mod_time(char* out, size_t len);