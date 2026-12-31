#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <linux/wireless.h>
#include <limits.h>

#include <modules.h>

static int cpu_fd = -1;
static int temp_fd = -1;
static int mem_fd = -1;
static int bat_fd = -1, ac_fd = -1;

void close_fds() {
    if (cpu_fd >= 0) close(cpu_fd);
    if (temp_fd >= 0) close(temp_fd);
    if (mem_fd >= 0) close(mem_fd);
    if (bat_fd >= 0) close(bat_fd);
    if (ac_fd >= 0) close(ac_fd);
}

static int open_k10temp_fd(void) {
    DIR *dir = opendir("/sys/class/hwmon");
    if (!dir) return -1;

    int target_fd = -1;
    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') continue;

        char path[PATH_MAX];
        snprintf(path, sizeof(path), "/sys/class/hwmon/%s/name", entry->d_name);

        FILE *f = fopen(path, "r");
        if (!f) continue;

        char name[64] = {0};
        if (fgets(name, sizeof(name), f)) {
            name[strcspn(name, "\n")] = '\0';
            if (strcmp(name, TEMP_HWMON_NAME) == 0) {
                snprintf(path, sizeof(path), "/sys/class/hwmon/%s/temp1_input", entry->d_name);
                target_fd = open(path, O_RDONLY | O_CLOEXEC);
            }
        }
        fclose(f);

        if (target_fd >= 0) break;
    }

    closedir(dir);
    return target_fd;
}

static bool is_iface_up(const char* iface) {
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "/sys/class/net/%s/operstate", iface);

    FILE *f = fopen(path, "r");
    if (!f) return false;

    char state[16] = {0};
    bool up = false;
    if (fgets(state, sizeof(state), f)) {
        state[strcspn(state, "\n")] = '\0';
        up = (strcmp(state, "up")) == 0;
    }
    fclose(f);
    return up;
}

static bool is_iface_wireless(const char* iface) {
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "/sys/class/net/%s/wireless", iface);

    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

static bool get_wifi_ssid(const char* iface, char* ssid, size_t ssid_len) {
    int sock = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (sock < 0) return false;

    struct iwreq wrq;
    memset(&wrq, 0, sizeof(wrq));
    snprintf(wrq.ifr_name, sizeof(wrq.ifr_name), "%s", iface);

    char buf[IW_ESSID_MAX_SIZE + 1] = {0};
    wrq.u.essid.pointer = buf;
    wrq.u.essid.length = IW_ESSID_MAX_SIZE;
    wrq.u.essid.flags = 0;

    bool ok = false;
    if (ioctl(sock, SIOCGIWESSID, &wrq) >= 0 && wrq.u.essid.length > 0) {
        buf[wrq.u.essid.length] = '\0';
        snprintf(ssid, ssid_len, "%s", buf);
        ok = true;
    }

    close(sock);
    return ok;
}

int mod_cpu(char* out, size_t len) {
    static uint64_t prev_idle = 0, prev_total = 0;

    if (cpu_fd < 0) {
        cpu_fd = open("/proc/stat", O_RDONLY | O_CLOEXEC);
        if (cpu_fd < 0) return -1;
    }

    char buf[256];
    ssize_t n = pread(cpu_fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) {
        close(cpu_fd);
        cpu_fd = -1;
        return -1;
    }
    buf[n] = '\0';

    uint64_t user, nice, system, idle, iowait, irq, softirq, steal;
    if (sscanf(buf, "cpu %lu %lu %lu %lu %lu %lu %lu %lu",
        &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal) < 8) {
        return -1;
    }

    uint64_t idle_all = idle + iowait;
    uint64_t non_idle = user + nice + system + irq + softirq + steal;
    uint64_t total = idle_all + non_idle;

    if (prev_total == 0) {
        prev_total = total;
        prev_idle = idle_all;
        return snprintf(out, len, CPU_USAGE_FMT, 0ul) < 0 ? -1 : 0;
    }

    uint64_t total_diff = total - prev_total;
    uint64_t idle_diff = idle_all - prev_idle;
    prev_total = total;
    prev_idle = idle_all;

    if (total_diff == 0) return snprintf(out, len, CPU_USAGE_FMT, 0ul) < 0 ? -1 : 0;

    uint64_t usage = ((total_diff - idle_diff) * 100 + total_diff / 2) / total_diff;
    return snprintf(out, len, CPU_USAGE_FMT, usage) < 0 ? -1 : 0;
}

int mod_temp(char* out, size_t len) {
    if (temp_fd < 0) {
        temp_fd = open_k10temp_fd();
        if (temp_fd < 0) return -1;
    }

    char buf[32];
    ssize_t n = pread(temp_fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) {
        close(temp_fd);
        temp_fd = -1;
        return -1;
    }
    buf[n] = '\0';

    long milideg = strtol(buf, NULL, 10);
    long celsius = milideg / 1000;

    if (celsius >= TEMP_CRITICAL) {
        return snprintf(out, len, TEMP_CRITICAL_FMT, celsius) < 0 ? -1 : 0;
    }
    return snprintf(out, len, TEMP_NORMAL_FMT, celsius) < 0 ? -1 : 0;
}

int mod_mem(char* out, size_t len) {
    if (mem_fd < 0) {
        mem_fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC);
        if (mem_fd < 0) return -1;
    }

    char buf[256];
    ssize_t n = pread(mem_fd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) {
        close(mem_fd);
        mem_fd = -1;
        return -1;
    }
    buf[n] = '\0';

    uint64_t mem_total = 0;
    uint64_t mem_free = 0;
    bool got_total = false, got_avail = false;

    char *line = buf;
    while (line && *line) {
        char *next = strchr(line, '\n');
        if (next) *next = '\0';

        if (!got_total && sscanf(line, "MemTotal: %lu kB", &mem_total) == 1) {
            got_total = true;
        } else if (!got_avail && sscanf(line, "MemAvailable: %lu kB", &mem_free) == 1) {
            got_avail = true;
        }

        if (got_total && got_avail) break;
        line = next ? next + 1 : NULL;
    }

    if (!got_total || !got_avail || mem_total == 0) {
        return -1;
    }

    uint64_t used_kb = mem_total - mem_free;

    double used_gib = (double)used_kb / 1048576.0;
    double avail_gib = (double)mem_total / 1048576.0;

    return snprintf(out, len, MEM_USAGE_FMT, used_gib, avail_gib) < 0 ? -1 : 0;
}

int mod_net(char* out, size_t len) {
    DIR *dir = opendir("/sys/class/net");
    if (!dir) return -1;

    bool eth_up = false;
    char wifi_iface[IFNAMSIZ] = {0};
    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL) {
        const char* name = entry->d_name;
        if (name[0] == '.') continue;
        if (strcmp(name, "lo") == 0) continue;

        if (strncmp(name, "en", 2) == 0 || strncmp(name, "eth", 3) == 0) {
            if (is_iface_up(name)) {
                eth_up = true;
                break;
            }
        } else if (wifi_iface[0] == '\0' && strlen(name) < sizeof(wifi_iface) && is_iface_wireless(name)) {
            if (is_iface_up(name)) {
                memcpy(wifi_iface, name, strlen(name) + 1);
            }
        }
    }

    closedir(dir);

    if (eth_up) {
        return snprintf(out, len, NET_WIRED_FMT) < 0 ? -1 : 0;
    }

    if (wifi_iface[0] != '\0') {
        char ssid[IW_ESSID_MAX_SIZE + 1];
        if (get_wifi_ssid(wifi_iface, ssid, sizeof(ssid))) {
            return snprintf(out, len, NET_CONNECTION_FMT, ssid) < 0 ? -1 : 0;
        }
        return snprintf(out, len, NET_WIRELESS_PLACEHOLDER_FMT) < 0 ? -1 : 0;
    }

    return snprintf(out, len, NET_DOWN_FMT) < 0 ? -1 : 0;
}

int mod_bat(char* out, size_t len) {
    if (bat_fd < 0) {
        bat_fd = open(BAT_CAPACITY_PATH, O_RDONLY | O_CLOEXEC);
        if (bat_fd < 0) return -1;
    }
    if (ac_fd < 0) {
        ac_fd = open(AC_ONLINE_PATH, O_RDONLY | O_CLOEXEC);
        if (ac_fd < 0) return -1;
    }

    char bat_buf[8];
    ssize_t n = pread(bat_fd, bat_buf, sizeof(bat_buf) - 1, 0);
    if (n <= 0) {
        close(bat_fd);
        bat_fd = -1;
        return -1;
    }
    bat_buf[n] = '\0';
    unsigned long bat = strtol(bat_buf, NULL, 10);

    char ac_buf;
    n = pread(ac_fd, &ac_buf, 1, 0);
    if (n <= 0) {
        close(ac_fd);
        ac_fd = -1;
        return -1;
    }

    if (ac_buf == '1') {
        return snprintf(out, len, BAT_CHARGING_FMT, bat) < 0 ? -1 : 0;
    }
    if (bat < BAT_LOW) {
        return snprintf(out, len, BAT_UNPLUGGED_FMT, bat) < 0 ? -1 : 0;
    }
    return snprintf(out, len, BAT_LOW_FMT, bat) < 0 ? -1 : 0;
}

int mod_time(char* out, size_t len) {
    time_t now = time(NULL);
    if (now == (time_t)-1) {
        return -1;
    }

    struct tm tm_info;
    if (!localtime_r(&now, &tm_info)) {
        return -1;
    }

    if (strftime(out, len, TIME_FMT, &tm_info) == 0) {
        return -1;
    }

    return 0;
}