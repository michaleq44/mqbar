#include <alsa/asoundlib.h>
#include <stdbool.h>
#include <stdio.h>

#include <vol.h>
#include <modules.h>

typedef struct {
    snd_mixer_t *handle;
    snd_mixer_elem_t *elem;
    snd_mixer_selem_channel_id_t chan;
    bool initialized;
} AlsaState;

static AlsaState alsa = {0};

static int on_alsa_event(snd_mixer_elem_t *elem, unsigned int mask) {
    (void)elem;
    (void)mask;
    return 0;
}

static void alsa_on_poll(void *ctx) {
    (void)ctx;
    if (alsa.handle) {
        snd_mixer_handle_events(alsa.handle);
    }
}

static bool alsa_init(void) {
    if (snd_mixer_open(&alsa.handle, 0) < 0) return false;
    if (snd_mixer_attach(alsa.handle, "default") < 0) goto err;
    if (snd_mixer_selem_register(alsa.handle, NULL, NULL) < 0) goto err;
    if (snd_mixer_load(alsa.handle) < 0) goto err;

    static const char *names[] = { "Master", "PCM", "Speaker", "Headphone", "Digital" };
    snd_mixer_selem_id_t *sid;
    snd_mixer_selem_id_alloca(&sid);
    snd_mixer_selem_id_set_index(sid, 0);

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        snd_mixer_selem_id_set_name(sid, names[i]);
        snd_mixer_elem_t *cand = snd_mixer_find_selem(alsa.handle, sid);
        if (cand && snd_mixer_selem_has_playback_volume(cand)) {
            alsa.elem = cand;
            break;
        }
    }
    if (!alsa.elem) goto err;

    static const snd_mixer_selem_channel_id_t chans[] = {
        SND_MIXER_SCHN_FRONT_LEFT,
        SND_MIXER_SCHN_MONO,
        SND_MIXER_SCHN_FRONT_CENTER,
    };

    long dummy = 0;
    bool got_chan = false;
    for (size_t i = 0; i < sizeof(chans) / sizeof(chans[0]); i++) {
        if (snd_mixer_selem_get_playback_volume(alsa.elem, chans[i], &dummy) == 0) {
            alsa.chan = chans[i];
            got_chan = true;
            break;
        }
    }
    if (!got_chan) goto err;

    snd_mixer_elem_set_callback(alsa.elem, on_alsa_event);

    int count = snd_mixer_poll_descriptors_count(alsa.handle);
    if (count > 0 && count <= 8) {
        struct pollfd pfds[8];
        if (snd_mixer_poll_descriptors(alsa.handle, pfds, (unsigned int)count) > 0) {
            for (int i = 0; i < count; i++) {
                bar_watch_fd(pfds[i].fd, pfds[i].events, mod_vol, alsa_on_poll, NULL);
            }
        }
    }

    alsa.initialized = true;
    return true;

err:
    alsa_vol_close();
    return false;
}

int mod_vol(char* out, size_t len) {
    if (!alsa.initialized && !alsa_init()) {
        return -1;
    }

    long min = 0, max = 0, vol = 0;
    if (snd_mixer_selem_get_playback_volume_range(alsa.elem, &min, &max) < 0 || max <= min) {
        return -1;
    }
    if (snd_mixer_selem_get_playback_volume(alsa.elem, alsa.chan, &vol) < 0) {
        return -1;
    }

    int unmuted = 1;
    if (snd_mixer_selem_has_playback_switch(alsa.elem)) {
        if (snd_mixer_selem_get_playback_switch(alsa.elem, alsa.chan, &unmuted) < 0) {
            unmuted = 1;
        }
    }

    long pct = ((vol - min) * 100 + (max - min) / 2) / (max - min);

    if (!unmuted)
        return snprintf(out, len, VOL_MUTED_FMT, pct) < 0 ? -1 : 0;
    return snprintf(out, len, VOL_NORMAL_FMT, pct) < 0 ? -1 : 0;
}

void alsa_vol_close(void) {
    if (alsa.handle) {
        snd_mixer_close(alsa.handle);
        alsa.handle = NULL;
        alsa.elem = NULL;
        alsa.initialized = false;
    }
    snd_config_update_free_global();
}