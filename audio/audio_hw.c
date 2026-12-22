/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * OceanM primary audio HAL — tinyalsa to card mt6885-mt6359.
 *
 * Headset (3.5mm): mt6359 HPL/HPR analog.
 *
 * Speaker / earpiece: digital I2S3 → Huawei smartpakit (RT55xx). Stock ODM
 * MTK_AUDIO_SPEAKER_PATH=smartpa_smartpakit, RCV_PATH_NO_ANA=yes — LOL /
 * Ext_Speaker_Amp alone stays silent. Power via libsmartpakit
 * (dev_open / dev_power_on / dev_power_off); AFE needs
 * I2S3_Out_Mux=Output_Widget (SPK_OUT_DEVICE_CTRL_PRE_PMU).
 *
 * All output mixPorts share one PCM (card0/dev0). Refcount standby so a
 * FAST stream going idle does not power-off SmartPA under MEDIA/deep_buffer.
 *
 * FM listen: soft-render Capture_3 → AudioRecord → AudioTrack (48 kHz).
 * HW device→device (CONNSYS→GAIN1→I2S3/ADDA) needs Hostless_FM (pcmC0D23);
 * hostless open still fails → soft path is the working listen path.
 *
 * Mic: Capture_1 (pcmC0D10) + ADDA_UL; builtin AIN0 / headset AIN1 (DCC).
 */

#define LOG_TAG "audio_hw_oceanm"

#include <dlfcn.h>
#include <errno.h>
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <cutils/str_parms.h>
#include <hardware/audio.h>
#include <hardware/hardware.h>
#include <log/log.h>
#include <system/audio.h>
#include <tinyalsa/asoundlib.h>

#define CARD 0
#define DEVICE_OUT 0
/* Capture_1 (pcmC0D10c) — ADDA_UL mic. */
#define DEVICE_IN_MIC 10
/* Capture_3 (pcmC0D12c) — OEM CONNSYS_TO_CAPTURE3 / UL3. */
#define DEVICE_IN_FM 12
/* Hostless_FM (pcmC0D23) — powers CONNSYS→GAIN1→ADDA/I2S3 DAPM. */
#define DEVICE_FM_HOSTLESS 23
#define PERIOD_SIZE 960
#define PERIOD_COUNT 4
#define DEFAULT_RATE 48000

/* Soc-controller vtable expected by libsmartpakit (matches stock HAL layout). */
struct smartpa_soc_ctl {
    char *(*get_product_name)(void *);
    char *(*get_mmi_output)(void *);
    int (*get_output_device)(void *);
    int (*get_input_device)(void *);
    int (*get_audio_mode)(void *);
    int (*get_input_source)(void *);
    void (*set_i2s_clk)(void *);
    int (*get_temperature_status)(void *, char *);
    char pad[112 - 8 * sizeof(void *)];
};

struct oceanm_audio_device {
    struct audio_hw_device device;
    pthread_mutex_t lock;
    audio_mode_t mode;
    struct mixer *mixer; /* kept open — mt6359 reclamps volume asynchronously */

    /* SmartPA (libsmartpakit) */
    void *smartpa_dl;
    int (*smartpa_open)(struct smartpa_soc_ctl *ctl, void *ctx);
    int (*smartpa_close)(void *unused);
    int (*smartpa_power_on)(void *unused, int out_device, int on_flag);
    int (*smartpa_power_off)(void *unused, int out_device);
    struct smartpa_soc_ctl smartpa_ctl;
    int smartpa_ready;
    int smartpa_powered;
    audio_devices_t smartpa_device;
    audio_devices_t out_device_cb; /* returned by GetOutputDevice */

    /* Shared PCM for primary/deep/fast (OEM multi-out or AF dual-open). */
    struct pcm *shared_pcm;
    struct pcm_config shared_config;
    int active_outs;
    audio_devices_t route_devices;
    audio_devices_t applied_route; /* last apply_output_route; skip no-op reentry */

    int fm_capture_refs;
    int mic_capture_refs;
    audio_devices_t mic_route_devices;
    /* FM hardware patch (CONNSYS → I2S3/ADDA); 0 = none. */
    audio_patch_handle_t fm_patch;
    audio_devices_t fm_patch_sink;
    /* Hostless_FM DL+UL — required for GAIN1 DAPM (not DL1 silence). */
    struct pcm *fm_hostless_dl;
    struct pcm *fm_hostless_ul;

    audio_patch_handle_t next_patch_handle;
};

struct oceanm_stream_out {
    struct audio_stream_out stream;
    struct oceanm_audio_device *dev;
    struct pcm *pcm; /* alias of adev->shared_pcm while active */
    struct pcm_config config;
    int standby;
    /* Re-apply HeadsetL/PGA every N writes; codec zeros volume after DAPM. */
    unsigned write_count;
    audio_devices_t devices;
    uint32_t sample_rate;
    audio_channel_mask_t channel_mask;
    audio_format_t format;
    size_t frame_count;
};

struct oceanm_stream_in {
    struct audio_stream_in stream;
    struct oceanm_audio_device *dev;
    struct pcm *pcm;
    struct pcm_config config;
    int standby;
    int is_fm;
    /* Capture_1 often needs stereo; client may be mono → left-only downmix. */
    int hw_channels;
    audio_devices_t devices;
    audio_source_t source;
    uint32_t sample_rate;
    audio_channel_mask_t channel_mask;
    audio_format_t format;
    size_t frame_count;
    int64_t last_read_time_us;
};

static int apply_fm_hw_route(struct oceanm_audio_device *adev, audio_devices_t sink);
static int fm_hostless_start_locked(struct oceanm_audio_device *adev);
static void fm_hostless_stop_locked(struct oceanm_audio_device *adev);
static int is_headset(audio_devices_t devices);

/* libsmartpakit callbacks resolve through this (stock uses AudioSmartPaController singleton). */
static struct oceanm_audio_device *g_adev;

static char *smartpa_cb_product_name(void *ctx) {
    static char name[128];
    (void)ctx;
    /* Matches /proc/device-tree/audio_hw_config/product_name on oceanm. */
    strncpy(name, "mt6885", sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    return name;
}

static char *smartpa_cb_mmi_output(void *ctx) {
    (void)ctx;
    return NULL;
}

static int smartpa_cb_output_device(void *ctx) {
    (void)ctx;
    return g_adev ? (int)g_adev->out_device_cb : (int)AUDIO_DEVICE_OUT_SPEAKER;
}

static int smartpa_cb_input_device(void *ctx) {
    (void)ctx;
    return 0;
}

static int smartpa_cb_audio_mode(void *ctx) {
    (void)ctx;
    return g_adev ? (int)g_adev->mode : (int)AUDIO_MODE_NORMAL;
}

static int smartpa_cb_input_source(void *ctx) {
    (void)ctx;
    return 0;
}

static void smartpa_cb_set_i2s_clk(void *ctx) {
    (void)ctx;
}

static int smartpa_cb_temperature(void *ctx, char *buf) {
    (void)ctx;
    (void)buf;
    return 0;
}

static void smartpa_init(struct oceanm_audio_device *adev) {
    void *dl;

    memset(&adev->smartpa_ctl, 0, sizeof(adev->smartpa_ctl));
    adev->smartpa_ctl.get_product_name = smartpa_cb_product_name;
    adev->smartpa_ctl.get_mmi_output = smartpa_cb_mmi_output;
    adev->smartpa_ctl.get_output_device = smartpa_cb_output_device;
    adev->smartpa_ctl.get_input_device = smartpa_cb_input_device;
    adev->smartpa_ctl.get_audio_mode = smartpa_cb_audio_mode;
    adev->smartpa_ctl.get_input_source = smartpa_cb_input_source;
    adev->smartpa_ctl.set_i2s_clk = smartpa_cb_set_i2s_clk;
    adev->smartpa_ctl.get_temperature_status = smartpa_cb_temperature;

    dl = dlopen("libsmartpakit.so", RTLD_NOW);
    if (!dl) {
        ALOGE("dlopen libsmartpakit.so failed: %s", dlerror());
        return;
    }
    adev->smartpa_open = (int (*)(struct smartpa_soc_ctl *, void *))dlsym(dl, "dev_open");
    adev->smartpa_close = (int (*)(void *))dlsym(dl, "dev_close");
    adev->smartpa_power_on =
            (int (*)(void *, int, int))dlsym(dl, "dev_power_on");
    adev->smartpa_power_off = (int (*)(void *, int))dlsym(dl, "dev_power_off");
    if (!adev->smartpa_open || !adev->smartpa_power_on || !adev->smartpa_power_off) {
        ALOGE("libsmartpakit missing symbols open=%p on=%p off=%p", adev->smartpa_open,
              adev->smartpa_power_on, adev->smartpa_power_off);
        dlclose(dl);
        return;
    }
    adev->smartpa_dl = dl;
    if (adev->smartpa_open(&adev->smartpa_ctl, adev) != 0) {
        ALOGE("smartpakit dev_open failed");
        dlclose(dl);
        adev->smartpa_dl = NULL;
        adev->smartpa_open = NULL;
        return;
    }
    adev->smartpa_ready = 1;
    ALOGI("smartpakit ready");
}

static void smartpa_deinit(struct oceanm_audio_device *adev) {
    if (adev->smartpa_ready && adev->smartpa_powered && adev->smartpa_power_off)
        adev->smartpa_power_off(NULL, (int)adev->smartpa_device);
    if (adev->smartpa_ready && adev->smartpa_close)
        adev->smartpa_close(NULL);
    if (adev->smartpa_dl) {
        dlclose(adev->smartpa_dl);
        adev->smartpa_dl = NULL;
    }
    adev->smartpa_ready = 0;
    adev->smartpa_powered = 0;
}

/*
 * Map Android out devices → stock smartpakit DEVICE ID (NOT audio_devices_t bits).
 * From odm .../smartpa_single_i2s_rcv_route_configs.xml:
 *   0 none, 1 earpiece, 2 speaker, 3 spk+ear, 4 spk+headphone, 5 spk+bt.
 * Passing raw bits (e.g. SPEAKER|HP=0xa) misses ID 4 → wrong/skip power path.
 * SPEAKER=0x2 / EARPIECE=0x1 accidentally equal IDs 2/1 — dual HS was the bug.
 */
static int smartpa_map_device(audio_devices_t devices) {
    int spk = !!(devices & AUDIO_DEVICE_OUT_SPEAKER);
    int ear = !!(devices & AUDIO_DEVICE_OUT_EARPIECE);
    int hs = !!(devices & (AUDIO_DEVICE_OUT_WIRED_HEADSET | AUDIO_DEVICE_OUT_WIRED_HEADPHONE));
    int bt = !!(devices & AUDIO_DEVICE_OUT_ALL_SCO);
    if (spk && hs)
        return 4;
    if (spk && bt)
        return 5;
    if (spk && ear)
        return 3;
    if (ear)
        return 1;
    if (spk)
        return 2;
    return 0;
}

static void smartpa_power(struct oceanm_audio_device *adev, audio_devices_t devices, int on) {
    int mapped;
    int prev;

    if (!adev || !adev->smartpa_ready || !adev->smartpa_power_on)
        return;

    mapped = smartpa_map_device(devices);
    if (!mapped || !on) {
        if (!adev->smartpa_powered)
            return;
        prev = adev->smartpa_device ? (int)adev->smartpa_device : 2; /* stock ID speaker */
        /* Clear callback device first so libsmartpakit sees a real change. */
        adev->out_device_cb = 0;
        if (adev->smartpa_power_off)
            adev->smartpa_power_off(NULL, prev);
        adev->smartpa_powered = 0;
        ALOGI("smartpa power_off id=%d", prev);
        return;
    }

    /*
     * Always cycle off→on. After standby, libsmartpakit often still thinks the
     * amp is on (same device/mode) and "status not changed, skip" — media that
     * first-powered OK then leaves ringtone/notif/alarm silent. Never early-out
     * on smartpa_powered; force GetOutputDevice to 0 so off is not skipped.
     */
    prev = adev->smartpa_device ? (int)adev->smartpa_device : mapped;
    adev->out_device_cb = 0;
    if (adev->smartpa_power_off)
        adev->smartpa_power_off(NULL, prev);
    adev->smartpa_powered = 0;

    adev->out_device_cb = (audio_devices_t)mapped;
    adev->smartpa_power_on(NULL, mapped, 1);
    adev->smartpa_device = (audio_devices_t)mapped;
    adev->smartpa_powered = 1;
    ALOGI("smartpa power_on id=%d mode=%d (cycled)", mapped, adev->mode);
}

static struct mixer *adev_mixer(struct oceanm_audio_device *adev) {
    if (!adev) return mixer_open(CARD);
    if (!adev->mixer) adev->mixer = mixer_open(CARD);
    return adev->mixer;
}

static void set_bool_ctl(struct mixer *mixer, const char *name, int on) {
    struct mixer_ctl *ctl = mixer_get_ctl_by_name(mixer, name);
    if (ctl) mixer_ctl_set_value(ctl, 0, on ? 1 : 0);
}

static void set_enum_ctl(struct mixer *mixer, const char *name, const char *value) {
    struct mixer_ctl *ctl = mixer_get_ctl_by_name(mixer, name);
    if (!ctl) return;
    if (mixer_ctl_set_enum_by_string(ctl, value) != 0)
        ALOGW("enum %s=%s failed", name, value);
}

/* mt6359 PGA enums: index 0 = "8Db" (loudest). Default after mux power-up
 * is often -22Db / -10Db → silent to the ear even when PCM/mux look OK. */
static void set_pga_max(struct mixer *mixer, const char *name) {
    struct mixer_ctl *ctl = mixer_get_ctl_by_name(mixer, name);
    if (ctl) mixer_ctl_set_value(ctl, 0, 0);
}

static int is_headset(audio_devices_t devices) {
    return !!(devices & (AUDIO_DEVICE_OUT_WIRED_HEADSET | AUDIO_DEVICE_OUT_WIRED_HEADPHONE));
}

/* IN devices all share AUDIO_DEVICE_BIT_IN (0x80000000). `(dev & TYPE) != 0`
 * is true for every input — must require the full type bits. */
static int is_in_type(audio_devices_t devices, audio_devices_t type) {
    return (devices & type) == type;
}

static int is_earpiece(audio_devices_t devices) {
    return !!(devices & AUDIO_DEVICE_OUT_EARPIECE);
}

/* DL1 → codec DAC (wired headset / headphone). */
static void enable_dl1_adda(struct mixer *mixer) {
    set_enum_ctl(mixer, "DAC In Mux", "Normal Path");
    set_bool_ctl(mixer, "ADDA_DL_CH1 DL1_CH1", 1);
    set_bool_ctl(mixer, "ADDA_DL_CH2 DL1_CH2", 1);
    set_bool_ctl(mixer, "ADDA_DL_CH3 DL1_CH1", 1);
    set_bool_ctl(mixer, "ADDA_DL_CH4 DL1_CH2", 1);
    set_bool_ctl(mixer, "primary_play_scenario", 1);
}

/* DL1 → I2S3 (SmartPA speaker / earpiece). */
static void enable_dl1_i2s3(struct mixer *mixer) {
    set_enum_ctl(mixer, "DAC In Mux", "Normal Path");
    set_bool_ctl(mixer, "I2S3_CH1 DL1_CH1", 1);
    set_bool_ctl(mixer, "I2S3_CH2 DL1_CH2", 1);
    set_bool_ctl(mixer, "primary_play_scenario", 1);
}

/* Stock SPK/RCV_OUT_DEVICE_CTRL_PRE_PMU — digital out to SmartPA. */
static void enable_i2s3_smartpa_afe(struct mixer *mixer) {
    set_enum_ctl(mixer, "I2S3_Out_Mux", "Output_Widget");
    set_enum_ctl(mixer, "I2S0_In_Mux", "Output_Widget");
}

static void disable_i2s3_smartpa_afe(struct mixer *mixer) {
    set_enum_ctl(mixer, "I2S3_Out_Mux", "Normal");
}

static void disable_all_outputs(struct mixer *mixer) {
    set_bool_ctl(mixer, "Ext_Speaker_Amp Switch", 0);
    set_enum_ctl(mixer, "LOL Mux", "Open");
    set_enum_ctl(mixer, "HPL Mux", "Open");
    set_enum_ctl(mixer, "HPR Mux", "Open");
    set_enum_ctl(mixer, "RCV Mux", "Open");
    set_bool_ctl(mixer, "Headphone Plugged In", 0);
    disable_i2s3_smartpa_afe(mixer);
    set_bool_ctl(mixer, "primary_play_scenario", 0);
}

static void enable_speaker_path(struct oceanm_audio_device *adev) {
    struct mixer *mixer = mixer_open(CARD);
    if (!mixer) {
        ALOGE("mixer_open(%d) failed", CARD);
        return;
    }
    disable_all_outputs(mixer);
    enable_dl1_i2s3(mixer);
    enable_i2s3_smartpa_afe(mixer);
    mixer_close(mixer);
    smartpa_power(adev, AUDIO_DEVICE_OUT_SPEAKER, 1);
    ALOGI("route=speaker (I2S3+smartpa)");
}

static void enable_headset_path(struct oceanm_audio_device *adev) {
    struct mixer *mixer = mixer_open(CARD);
    if (!mixer) {
        ALOGE("mixer_open(%d) failed", CARD);
        return;
    }
    disable_all_outputs(mixer);
    smartpa_power(adev, 0, 0);
    /* Headset only — do not fan DL1 into I2S3/SmartPA (was bleeding to speaker). */
    enable_dl1_adda(mixer);
    /* HPL/HPR enum names contain spaces: "Audio Playback". */
    set_enum_ctl(mixer, "HPL Mux", "Audio Playback");
    set_enum_ctl(mixer, "HPR Mux", "Audio Playback");
    set_bool_ctl(mixer, "Headphone Plugged In", 1);
    /*
     * mt6359 ZCD: HeadsetL Volume and Headset_PGA are coupled — setting
     * Volume forces PGA to -20dB; setting PGA forces Volume to 0. Clicks
     * worked with PGA=8Db + Volume=0. Only drive PGA (do not touch Volume).
     */
    set_pga_max(mixer, "Headset_PGAL_GAIN");
    set_pga_max(mixer, "Headset_PGAR_GAIN");
    mixer_close(mixer);
    ALOGI("route=headset");
}

static void enable_earpiece_path(struct oceanm_audio_device *adev) {
    struct mixer *mixer = mixer_open(CARD);
    if (!mixer) {
        ALOGE("mixer_open(%d) failed", CARD);
        return;
    }
    disable_all_outputs(mixer);
    enable_dl1_i2s3(mixer);
    enable_i2s3_smartpa_afe(mixer);
    mixer_close(mixer);
    /* Earpiece / 上喇叭 → SmartPA R (VOICE_POWER_ON_R) via device id 1. */
    smartpa_power(adev, AUDIO_DEVICE_OUT_EARPIECE, 1);
    ALOGI("route=earpiece (I2S3+smartpa R)");
}

/*
 * AOSP STRATEGY_SONIFICATION (ring/notif/alarm) deliberately ORs SPEAKER onto
 * the wired headset so you "don't miss" the tone — AF then asks for
 * SPEAKER|HEADPHONE and stock SmartPA even has DEVICE ID 4 /
 * SMARTPA_RINGTONE_HS_SPK for that. On OceanM that means ear + loudspeaker
 * together, which is worse than either alone. Prefer headset-only whenever
 * a wired HS/HP bit is present; speaker-only remains the no-jack path.
 */
static void apply_output_route_ex(struct oceanm_audio_device *adev, audio_devices_t devices,
                                  int force) {
    int hs = is_headset(devices);
    /* Re-entry while PCM is running (AF patch spam) causes xrun / stutter.
     * force=1 after pcm_open: open resets DAPM/SmartPA so we must re-assert. */
    if (!force && devices && devices == adev->applied_route)
        return;
    if (hs) {
        if (devices & AUDIO_DEVICE_OUT_SPEAKER)
            ALOGI("route: drop SPEAKER from 0x%x (HS-only, no dual)", devices);
        enable_headset_path(adev);
    } else if (is_earpiece(devices))
        enable_earpiece_path(adev);
    else
        enable_speaker_path(adev);
    adev->applied_route = devices;
}

static void apply_output_route(struct oceanm_audio_device *adev, audio_devices_t devices) {
    apply_output_route_ex(adev, devices, 0);
}

static void disable_output_path(struct oceanm_audio_device *adev) {
    struct mixer *mixer = mixer_open(CARD);
    if (mixer) {
        disable_all_outputs(mixer);
        mixer_close(mixer);
    }
    smartpa_power(adev, 0, 0);
    adev->applied_route = 0;
}

static uint32_t out_get_sample_rate(const struct audio_stream *stream) {
    return ((const struct oceanm_stream_out *)stream)->sample_rate;
}

static int out_set_sample_rate(struct audio_stream *stream, uint32_t rate) {
    (void)stream;
    (void)rate;
    return 0;
}

static size_t out_get_buffer_size(const struct audio_stream *stream) {
    const struct oceanm_stream_out *out = (const struct oceanm_stream_out *)stream;
    return out->frame_count * audio_stream_out_frame_size(&out->stream);
}

static audio_channel_mask_t out_get_channels(const struct audio_stream *stream) {
    return ((const struct oceanm_stream_out *)stream)->channel_mask;
}

static audio_format_t out_get_format(const struct audio_stream *stream) {
    return ((const struct oceanm_stream_out *)stream)->format;
}

static int out_set_format(struct audio_stream *stream, audio_format_t format) {
    (void)stream;
    (void)format;
    return 0;
}

static int out_standby(struct audio_stream *stream) {
    struct oceanm_stream_out *out = (struct oceanm_stream_out *)stream;
    struct oceanm_audio_device *adev = out->dev;

    pthread_mutex_lock(&adev->lock);
    if (!out->standby) {
        out->pcm = NULL;
        out->standby = 1;
        out->write_count = 0;
        if (adev->active_outs > 0)
            adev->active_outs--;
        if (adev->active_outs == 0) {
            /*
             * FM HW patch owns the sink — do not pcm_close / disable_all or
             * CONNSYS→I2S3/ADDA (and SmartPA) die; soft-loop then "works" but
             * sounds bad and stutters on lock/unlock.
             */
            if (adev->fm_patch) {
                if (apply_fm_hw_route(adev, adev->fm_patch_sink) != 0)
                    ALOGW("fm re-route after standby failed");
            } else {
                if (adev->shared_pcm) {
                    pcm_close(adev->shared_pcm);
                    adev->shared_pcm = NULL;
                }
                disable_output_path(adev);
            }
        }
    }
    pthread_mutex_unlock(&adev->lock);
    return 0;
}

static int out_dump(const struct audio_stream *stream, int fd) {
    (void)stream;
    (void)fd;
    return 0;
}

static int out_set_parameters(struct audio_stream *stream, const char *kvpairs) {
    struct oceanm_stream_out *out = (struct oceanm_stream_out *)stream;
    struct str_parms *parms = str_parms_create_str(kvpairs);
    char value[64];
    int ret = str_parms_get_str(parms, AUDIO_PARAMETER_STREAM_ROUTING, value, sizeof(value));
    if (ret >= 0) {
        audio_devices_t devices = (audio_devices_t)atoi(value);
        pthread_mutex_lock(&out->dev->lock);
        out->devices = devices;
        out->dev->route_devices = devices;
        if (!out->standby) apply_output_route(out->dev, devices);
        pthread_mutex_unlock(&out->dev->lock);
        ALOGI("routing=0x%x", devices);
    }
    str_parms_destroy(parms);
    return 0;
}

static char *out_get_parameters(const struct audio_stream *stream, const char *keys) {
    (void)stream;
    (void)keys;
    return strdup("");
}

static uint32_t out_get_latency(const struct audio_stream_out *stream) {
    const struct oceanm_stream_out *out = (const struct oceanm_stream_out *)stream;
    uint32_t period = out->config.period_size ? out->config.period_size : PERIOD_SIZE;
    uint32_t count = out->config.period_count ? out->config.period_count : PERIOD_COUNT;
    uint32_t rate = out->sample_rate ? out->sample_rate : DEFAULT_RATE;
    /* Must be non-zero — AF rejects tracks when get_latency returns 0. */
    return (period * count * 1000) / rate;
}

static int out_set_volume(struct audio_stream_out *stream, float left, float right) {
    /* Must return -ENOSYS so AudioFlinger applies software gain. Analog
     * gain is via Headset/Lineout PGA only (Volume ctl fights PGA on ZCD). */
    (void)stream;
    (void)left;
    (void)right;
    return -ENOSYS;
}

/* Headset: re-apply PGA (Volume ctl fights PGA). Speaker gain is in SmartPA. */
static void boost_gains_for_device(struct oceanm_audio_device *adev, audio_devices_t devices) {
    struct mixer *mixer = adev_mixer(adev);
    if (!mixer) return;
    if (is_headset(devices)) {
        set_pga_max(mixer, "Headset_PGAL_GAIN");
        set_pga_max(mixer, "Headset_PGAR_GAIN");
    }
}

static audio_devices_t effective_out_devices(struct oceanm_stream_out *out) {
    struct oceanm_audio_device *adev = out->dev;
    /* A17 AF routes via create_audio_patch; keep patch sink in route_devices. */
    if (adev->route_devices)
        return adev->route_devices;
    return out->devices ? out->devices : AUDIO_DEVICE_OUT_SPEAKER;
}

static int start_output(struct oceanm_stream_out *out) {
    struct oceanm_audio_device *adev = out->dev;
    audio_devices_t devices;

    if (out->pcm) return 0;

    devices = effective_out_devices(out);
    out->devices = devices;

    memset(&out->config, 0, sizeof(out->config));
    out->config.channels = audio_channel_count_from_out_mask(out->channel_mask);
    out->config.rate = out->sample_rate;
    out->config.period_size = PERIOD_SIZE;
    out->config.period_count = PERIOD_COUNT;
    out->config.format = PCM_FORMAT_S16_LE;
    /* Lower start threshold: OEM multi-out + high threshold made first ring wait. */
    out->config.start_threshold = PERIOD_SIZE;
    out->config.stop_threshold = PERIOD_SIZE * PERIOD_COUNT;
    out->config.avail_min = PERIOD_SIZE;

    /* Reuse shared PCM if another mixPort (fast/deep/primary) is already up. */
    if (adev->shared_pcm) {
        out->pcm = adev->shared_pcm;
        out->config = adev->shared_config;
        adev->active_outs++;
        adev->route_devices = devices;
        apply_output_route_ex(adev, devices, 1);
        boost_gains_for_device(adev, devices);
        out->standby = 0;
        out->write_count = 0;
        ALOGI("pcm share ok outs=%d route=0x%x (forced)", adev->active_outs, devices);
        return 0;
    }

    /*
     * Open PCM first, then force route. Applying before open is pointless:
     * pcm_open resets DAPM/SmartPA, and the old post-open apply_output_route
     * early-out (same applied_route) skipped re-assert → first ring/notif
     * stuttered until a second play warmed the path.
     */
    adev->applied_route = 0;
    adev->shared_pcm =
            pcm_open(CARD, DEVICE_OUT, PCM_OUT | PCM_NORESTART | PCM_MONOTONIC, &out->config);
    if (!adev->shared_pcm || !pcm_is_ready(adev->shared_pcm)) {
        ALOGE("pcm_open(%d,%d) failed: %s", CARD, DEVICE_OUT,
              adev->shared_pcm ? pcm_get_error(adev->shared_pcm) : "null");
        if (adev->shared_pcm) {
            pcm_close(adev->shared_pcm);
            adev->shared_pcm = NULL;
        }
        disable_output_path(adev);
        return -ENODEV;
    }
    adev->shared_config = out->config;
    adev->active_outs = 1;
    adev->route_devices = devices;
    out->pcm = adev->shared_pcm;
    apply_output_route_ex(adev, devices, 1 /* force after pcm_open */);
    boost_gains_for_device(adev, devices);
    /* Prime SmartPA / AFE with silence so the first audible write is clean. */
    {
        size_t ch = out->config.channels ? out->config.channels : 2;
        size_t bytes = (size_t)PERIOD_SIZE * ch * sizeof(int16_t);
        void *zero = calloc(1, bytes);
        if (zero) {
            int i;
            for (i = 0; i < 8; i++)
                pcm_write(adev->shared_pcm, zero, bytes);
            free(zero);
        }
    }
    out->standby = 0;
    out->write_count = 0;
    ALOGI("pcm_open ok card=%d device=%d rate=%u ch=%u route=0x%x (forced+prime)", CARD,
          DEVICE_OUT, out->config.rate, out->config.channels, devices);
    return 0;
}

static ssize_t out_write(struct audio_stream_out *stream, const void *buffer, size_t bytes) {
    struct oceanm_stream_out *out = (struct oceanm_stream_out *)stream;
    int ret;

    pthread_mutex_lock(&out->dev->lock);
    if (out->standby) {
        ret = start_output(out);
        if (ret != 0) {
            pthread_mutex_unlock(&out->dev->lock);
            usleep((int64_t)bytes * 1000000LL /
                   (audio_stream_out_frame_size(stream) * out->sample_rate));
            return bytes;
        }
    }
    /* Re-apply if AF patched to a new sink while PCM stayed open. */
    if (out->dev->route_devices && out->dev->route_devices != out->devices) {
        out->devices = out->dev->route_devices;
        apply_output_route_ex(out->dev, out->devices, 1);
        boost_gains_for_device(out->dev, out->devices);
    }
    ret = pcm_write(out->pcm, buffer, bytes);
    if (ret != 0 && out->pcm) {
        /* Recover xrun without tearing down SmartPA / whole stream. */
        pcm_stop(out->pcm);
        pcm_prepare(out->pcm);
        ret = pcm_write(out->pcm, buffer, bytes);
    }
    /* DAPM/ZCD may drop gains after power-up — keep refreshing while playing. */
    if (ret == 0) {
        out->write_count++;
        if (out->write_count <= 16 || (out->write_count % 10) == 0)
            boost_gains_for_device(out->dev, out->devices);
    }
    pthread_mutex_unlock(&out->dev->lock);

    if (ret != 0) {
        ALOGW("pcm_write failed: %s", out->pcm ? pcm_get_error(out->pcm) : "null");
        usleep((int64_t)bytes * 1000000LL /
               (audio_stream_out_frame_size(stream) * out->sample_rate));
        return bytes;
    }
    return bytes;
}

static int out_get_render_position(const struct audio_stream_out *stream, uint32_t *dsp_frames) {
    (void)stream;
    *dsp_frames = 0;
    return -EINVAL;
}

static int out_add_audio_effect(const struct audio_stream *stream, effect_handle_t effect) {
    (void)stream;
    (void)effect;
    return 0;
}

static int out_remove_audio_effect(const struct audio_stream *stream, effect_handle_t effect) {
    (void)stream;
    (void)effect;
    return 0;
}

static int out_get_next_write_timestamp(const struct audio_stream_out *stream, int64_t *timestamp) {
    (void)stream;
    *timestamp = 0;
    return -EINVAL;
}

/** Soft-render capture (Capture_3) — fallback / record only. */
static void fm_connsys_to_capture3(struct mixer *mixer, int on) {
    set_bool_ctl(mixer, "UL3_CH1 CONNSYS_I2S_CH1", on);
    set_bool_ctl(mixer, "UL3_CH2 CONNSYS_I2S_CH2", on);
}

/* Stock audio_device.xml CONNSYS_TO_I2S3 — FM → SmartPA digital. */
static void fm_connsys_to_i2s3(struct mixer *mixer, int on) {
    set_bool_ctl(mixer, "HW_GAIN1_IN_CH1 CONNSYS_I2S_CH1", on);
    set_bool_ctl(mixer, "HW_GAIN1_IN_CH2 CONNSYS_I2S_CH2", on);
    set_bool_ctl(mixer, "I2S3_CH1 GAIN1_OUT_CH1", on);
    set_bool_ctl(mixer, "I2S3_CH2 GAIN1_OUT_CH2", on);
}

/* Stock CONNSYS_TO_ADDA_DL — FM → mt6359 HPL/HPR. */
static void fm_connsys_to_adda_dl(struct mixer *mixer, int on) {
    set_bool_ctl(mixer, "HW_GAIN1_IN_CH1 CONNSYS_I2S_CH1", on);
    set_bool_ctl(mixer, "HW_GAIN1_IN_CH2 CONNSYS_I2S_CH2", on);
    set_bool_ctl(mixer, "ADDA_DL_CH1 GAIN1_OUT_CH1", on);
    set_bool_ctl(mixer, "ADDA_DL_CH2 GAIN1_OUT_CH2", on);
    set_bool_ctl(mixer, "ADDA_DL_CH3 GAIN1_OUT_CH1", on);
    set_bool_ctl(mixer, "ADDA_DL_CH4 GAIN1_OUT_CH2", on);
}

/* Drop DL1→ADDA leftovers (keepalive / enable_headset_path). Those bools are
 * exclusive with GAIN1 on this codec — silence DL1 wins → FM “patch ok” but mute. */
static void fm_clear_adda_dl1(struct mixer *mixer) {
    set_bool_ctl(mixer, "ADDA_DL_CH1 DL1_CH1", 0);
    set_bool_ctl(mixer, "ADDA_DL_CH2 DL1_CH2", 0);
    set_bool_ctl(mixer, "ADDA_DL_CH3 DL1_CH1", 0);
    set_bool_ctl(mixer, "ADDA_DL_CH4 DL1_CH2", 0);
    set_bool_ctl(mixer, "primary_play_scenario", 0);
}

static void fm_hw_clear_conn(struct mixer *mixer) {
    fm_connsys_to_i2s3(mixer, 0);
    fm_connsys_to_adda_dl(mixer, 0);
}

/*
 * Open Hostless_FM DL+UL (pcmC0D23). DAPM powers CONNSYS I2S / HW Gain1 /
 * ADDA|I2S3 connects only while this DAI is running — tinymix alone is mute.
 * No pcm_write: hostless is a clock/DAPM holder, not a data path.
 */
static void fm_hostless_stop_locked(struct oceanm_audio_device *adev) {
    if (adev->fm_hostless_dl) {
        pcm_stop(adev->fm_hostless_dl);
        pcm_close(adev->fm_hostless_dl);
        adev->fm_hostless_dl = NULL;
    }
    if (adev->fm_hostless_ul) {
        pcm_stop(adev->fm_hostless_ul);
        pcm_close(adev->fm_hostless_ul);
        adev->fm_hostless_ul = NULL;
    }
}

static int fm_hostless_start_locked(struct oceanm_audio_device *adev) {
    struct pcm_config cfg;

    if (adev->fm_hostless_dl && adev->fm_hostless_ul &&
        pcm_is_ready(adev->fm_hostless_dl) && pcm_is_ready(adev->fm_hostless_ul))
        return 0;

    fm_hostless_stop_locked(adev);
    memset(&cfg, 0, sizeof(cfg));
    cfg.channels = 2;
    cfg.rate = DEFAULT_RATE;
    cfg.period_size = 256;
    cfg.period_count = 4;
    cfg.format = PCM_FORMAT_S16_LE;
    cfg.start_threshold = 0;
    cfg.stop_threshold = 0;
    cfg.silence_threshold = 0;
    cfg.avail_min = 0;

    /* UL first (Connsys I2S → graph), then DL (GAIN1/ADDA widgets). */
    adev->fm_hostless_ul =
            pcm_open(CARD, DEVICE_FM_HOSTLESS, PCM_IN | PCM_NORESTART, &cfg);
    if (!adev->fm_hostless_ul || !pcm_is_ready(adev->fm_hostless_ul)) {
        ALOGW("fm hostless UL open failed: %s",
              adev->fm_hostless_ul ? pcm_get_error(adev->fm_hostless_ul) : "null");
        fm_hostless_stop_locked(adev);
        return -ENODEV;
    }
    adev->fm_hostless_dl =
            pcm_open(CARD, DEVICE_FM_HOSTLESS, PCM_OUT | PCM_NORESTART, &cfg);
    if (!adev->fm_hostless_dl || !pcm_is_ready(adev->fm_hostless_dl)) {
        ALOGW("fm hostless DL open failed: %s",
              adev->fm_hostless_dl ? pcm_get_error(adev->fm_hostless_dl) : "null");
        fm_hostless_stop_locked(adev);
        return -ENODEV;
    }
    if (pcm_start(adev->fm_hostless_ul) != 0 || pcm_start(adev->fm_hostless_dl) != 0) {
        ALOGW("fm hostless pcm_start failed ul=%s dl=%s",
              pcm_get_error(adev->fm_hostless_ul), pcm_get_error(adev->fm_hostless_dl));
        fm_hostless_stop_locked(adev);
        return -EIO;
    }
    ALOGI("fm hostless FM DL+UL started (pcmC0D%d)", DEVICE_FM_HOSTLESS);
    return 0;
}

/* Apply stock FM HW route for sink. Prefer HS-only if SPEAKER|HS both set.
 * Returns 0 only if Hostless_FM is running (otherwise path is mute). */
static int apply_fm_hw_route(struct oceanm_audio_device *adev, audio_devices_t sink) {
    struct mixer *mixer;
    int hs = is_headset(sink);
    int spk = !!(sink & (AUDIO_DEVICE_OUT_SPEAKER | AUDIO_DEVICE_OUT_EARPIECE));
    int ret;

    mixer = adev_mixer(adev);
    if (!mixer)
        return -ENODEV;

    adev->applied_route = 0; /* force mix apply_output_route after FM ends */
    /* Tear previous FM connects; keep SmartPA cycle via helpers below. */
    fm_hw_clear_conn(mixer);

    if (hs) {
        /* Headset: CONNSYS → GAIN1 → ADDA_DL → HPL/HPR; no SmartPA / no DL1. */
        smartpa_power(adev, 0, 0);
        /* Drop any mix DL1→ADDA leftovers — exclusive with GAIN1 on mt6359. */
        if (adev->active_outs == 0 && adev->shared_pcm) {
            pcm_close(adev->shared_pcm);
            adev->shared_pcm = NULL;
        }
        fm_clear_adda_dl1(mixer);
        set_enum_ctl(mixer, "HPL Mux", "Audio Playback");
        set_enum_ctl(mixer, "HPR Mux", "Audio Playback");
        set_bool_ctl(mixer, "Headphone Plugged In", 1);
        set_pga_max(mixer, "Headset_PGAL_GAIN");
        set_pga_max(mixer, "Headset_PGAR_GAIN");
        set_enum_ctl(mixer, "DAC In Mux", "Normal Path");
        fm_connsys_to_adda_dl(mixer, 1);
        disable_i2s3_smartpa_afe(mixer);
        ret = fm_hostless_start_locked(adev);
        if (ret != 0) {
            ALOGW("fm HW route=headset hostless failed → caller should soft-fallback");
            fm_hw_clear_conn(mixer);
            return ret;
        }
        ALOGI("fm HW route=headset sink=0x%x (GAIN1+hostless)", sink);
        return 0;
    }

    if (spk) {
        /* Speaker/earpiece: CONNSYS → GAIN1 → I2S3 → SmartPA (not DL1). */
        set_enum_ctl(mixer, "HPL Mux", "Open");
        set_enum_ctl(mixer, "HPR Mux", "Open");
        set_bool_ctl(mixer, "Headphone Plugged In", 0);
        set_bool_ctl(mixer, "I2S3_CH1 DL1_CH1", 0);
        set_bool_ctl(mixer, "I2S3_CH2 DL1_CH2", 0);
        enable_i2s3_smartpa_afe(mixer);
        fm_connsys_to_i2s3(mixer, 1);
        if (sink & AUDIO_DEVICE_OUT_EARPIECE)
            smartpa_power(adev, AUDIO_DEVICE_OUT_EARPIECE, 1);
        else
            smartpa_power(adev, AUDIO_DEVICE_OUT_SPEAKER, 1);
        ret = fm_hostless_start_locked(adev);
        if (ret != 0) {
            ALOGW("fm HW route=speaker hostless failed → caller should soft-fallback");
            fm_hw_clear_conn(mixer);
            return ret;
        }
        ALOGI("fm HW route=speaker/ear sink=0x%x (GAIN1+hostless)", sink);
        return 0;
    }

    ALOGW("fm HW route: unsupported sink=0x%x", sink);
    return -EINVAL;
}

static uint32_t in_get_sample_rate(const struct audio_stream *stream) {
    return ((const struct oceanm_stream_in *)stream)->sample_rate;
}
static int in_set_sample_rate(struct audio_stream *stream, uint32_t rate) {
    ((struct oceanm_stream_in *)stream)->sample_rate = rate;
    return 0;
}
static size_t in_get_buffer_size(const struct audio_stream *stream) {
    const struct oceanm_stream_in *in = (const struct oceanm_stream_in *)stream;
    return in->frame_count * audio_stream_in_frame_size(&in->stream);
}
static audio_channel_mask_t in_get_channels(const struct audio_stream *stream) {
    return ((const struct oceanm_stream_in *)stream)->channel_mask;
}
static audio_format_t in_get_format(const struct audio_stream *stream) {
    return ((const struct oceanm_stream_in *)stream)->format;
}
static int in_set_format(struct audio_stream *stream, audio_format_t format) {
    ((struct oceanm_stream_in *)stream)->format = format;
    return 0;
}

static void fm_capture_enable(struct oceanm_audio_device *adev, int on) {
    struct mixer *mixer = adev_mixer(adev);
    if (!mixer) return;
    if (on) {
        if (adev->fm_capture_refs == 0)
            fm_connsys_to_capture3(mixer, 1);
        adev->fm_capture_refs++;
    } else if (adev->fm_capture_refs > 0) {
        adev->fm_capture_refs--;
        if (adev->fm_capture_refs == 0)
            fm_connsys_to_capture3(mixer, 0);
    }
}

/* Stock audio_device.xml: builtin_Mic_Mic1 / headset_mic_input + ADDA_TO_CAPTURE1. */
static void mic_route_apply(struct mixer *mixer, audio_devices_t devices, int on) {
    int hs = is_in_type(devices, AUDIO_DEVICE_IN_WIRED_HEADSET);

    if (!mixer) return;
    if (on) {
        set_enum_ctl(mixer, "UL_SRC_MUX", "AMIC");
        set_enum_ctl(mixer, "UL2_SRC_MUX", "AMIC");
        set_enum_ctl(mixer, "MISO0_MUX", "UL1_CH1");
        set_enum_ctl(mixer, "MISO1_MUX", "UL1_CH1");
        set_enum_ctl(mixer, "ADC_L_Mux", "Left Preamplifier");
        /* OceanM mt6359 analog mics are DCC; ACC opens Capture_1 but reads silence. */
        if (hs) {
            set_enum_ctl(mixer, "Mic_Type_Mux_0", "Idle");
            set_enum_ctl(mixer, "Mic_Type_Mux_1", "DCC");
            set_enum_ctl(mixer, "PGA_L_Mux", "AIN1");
        } else {
            set_enum_ctl(mixer, "Mic_Type_Mux_1", "Idle");
            set_enum_ctl(mixer, "Mic_Type_Mux_0", "DCC");
            set_enum_ctl(mixer, "PGA_L_Mux", "AIN0");
        }
        set_enum_ctl(mixer, "Audio_PGA1_Setting", "18Db");
        set_bool_ctl(mixer, "UL1_CH1 ADDA_UL_CH1", 1);
        set_bool_ctl(mixer, "UL1_CH2 ADDA_UL_CH2", 1);
    } else {
        set_bool_ctl(mixer, "UL1_CH1 ADDA_UL_CH1", 0);
        set_bool_ctl(mixer, "UL1_CH2 ADDA_UL_CH2", 0);
        set_enum_ctl(mixer, "Mic_Type_Mux_0", "Idle");
        set_enum_ctl(mixer, "Mic_Type_Mux_1", "Idle");
        set_enum_ctl(mixer, "ADC_L_Mux", "Idle");
        set_enum_ctl(mixer, "PGA_L_Mux", "None");
        set_enum_ctl(mixer, "MISO1_MUX", "UL1_CH2");
    }
}

static void mic_capture_enable(struct oceanm_audio_device *adev, audio_devices_t devices, int on) {
    struct mixer *mixer = adev_mixer(adev);
    if (!mixer) return;
    if (on) {
        mic_route_apply(mixer, devices, 1);
        adev->mic_route_devices = devices;
        adev->mic_capture_refs++;
    } else if (adev->mic_capture_refs > 0) {
        adev->mic_capture_refs--;
        if (adev->mic_capture_refs == 0)
            mic_route_apply(mixer, adev->mic_route_devices, 0);
    }
}

static int start_input(struct oceanm_stream_in *in) {
    struct oceanm_audio_device *adev = in->dev;
    unsigned int client_ch;
    int device;

    if (in->pcm) return 0;

    memset(&in->config, 0, sizeof(in->config));
    client_ch = audio_channel_count_from_in_mask(in->channel_mask);
    if (client_ch == 0) client_ch = in->is_fm ? 2 : 1;

    /* PERIOD_SIZE(960) is 20ms @48k; at 8k VoIP that is 120ms and blows
     * ImsMedia AAudio framesPerBurst past PCM_BUFFER. Keep ~20ms. */
    {
        uint32_t rate = in->sample_rate ? in->sample_rate : DEFAULT_RATE;
        uint32_t period = (uint32_t)((uint64_t)PERIOD_SIZE * rate / DEFAULT_RATE);
        if (period < 160) period = 160;
        if (period > PERIOD_SIZE) period = PERIOD_SIZE;
        in->config.period_size = period;
        in->config.period_count = PERIOD_COUNT * 2; /* 8 × ~20 ms */
        in->config.format = PCM_FORMAT_S16_LE;
        in->config.start_threshold = 1;
        in->config.stop_threshold = period * in->config.period_count;
        in->config.avail_min = period / 4;
    }

    if (in->is_fm) {
        /* Capture_3 / CONNSYS fixed at 48k stereo. */
        in->sample_rate = DEFAULT_RATE;
        in->channel_mask = AUDIO_CHANNEL_IN_STEREO;
        in->config.rate = DEFAULT_RATE;
        in->config.channels = 2;
        in->hw_channels = 2;
        device = DEVICE_IN_FM;
        fm_capture_enable(adev, 1);
    } else {
        /* Capture_1: open stereo HW; downmix to mono client in in_read. */
        if (in->sample_rate == 0) in->sample_rate = DEFAULT_RATE;
        in->config.rate = in->sample_rate;
        in->config.channels = 2;
        in->hw_channels = 2;
        device = DEVICE_IN_MIC;
        mic_capture_enable(adev, in->devices, 1);
    }

    in->pcm = pcm_open(CARD, device, PCM_IN | PCM_NORESTART | PCM_MONOTONIC, &in->config);
    if ((!in->pcm || !pcm_is_ready(in->pcm)) && !in->is_fm && in->config.rate != DEFAULT_RATE) {
        ALOGW("mic pcm_open rate=%u failed (%s); retry %u", in->config.rate,
              in->pcm ? pcm_get_error(in->pcm) : "null", DEFAULT_RATE);
        if (in->pcm) {
            pcm_close(in->pcm);
            in->pcm = NULL;
        }
        in->sample_rate = DEFAULT_RATE;
        in->config.rate = DEFAULT_RATE;
        in->pcm = pcm_open(CARD, device, PCM_IN | PCM_NORESTART | PCM_MONOTONIC, &in->config);
    }
    if (!in->pcm || !pcm_is_ready(in->pcm)) {
        ALOGE("%s pcm_open(%d,%d) failed: %s", in->is_fm ? "fm" : "mic", CARD, device,
              in->pcm ? pcm_get_error(in->pcm) : "null");
        if (in->pcm) {
            pcm_close(in->pcm);
            in->pcm = NULL;
        }
        if (in->is_fm)
            fm_capture_enable(adev, 0);
        else
            mic_capture_enable(adev, in->devices, 0);
        return -ENODEV;
    }
    /* DAPM on pcm_open can clobber Mic_Type; re-apply after ready. */
    if (!in->is_fm)
        mic_route_apply(adev_mixer(adev), in->devices, 1);
    in->standby = 0;
    ALOGI("%s capture open card=%d device=%d rate=%u hw_ch=%u client_ch=%u dev=0x%x",
          in->is_fm ? "fm" : "mic", CARD, device, in->config.rate, in->hw_channels, client_ch,
          in->devices);
    return 0;
}

static int in_standby(struct audio_stream *stream) {
    struct oceanm_stream_in *in = (struct oceanm_stream_in *)stream;
    struct oceanm_audio_device *adev = in->dev;

    if (adev) pthread_mutex_lock(&adev->lock);
    if (!in->standby) {
        if (in->pcm) {
            pcm_close(in->pcm);
            in->pcm = NULL;
        }
        if (adev) {
            if (in->is_fm)
                fm_capture_enable(adev, 0);
            else
                mic_capture_enable(adev, in->devices, 0);
        }
        in->standby = 1;
        in->last_read_time_us = 0;
    }
    if (adev) pthread_mutex_unlock(&adev->lock);
    return 0;
}
static int in_dump(const struct audio_stream *stream, int fd) {
    (void)stream;
    (void)fd;
    return 0;
}
static int in_set_parameters(struct audio_stream *stream, const char *kvpairs) {
    struct oceanm_stream_in *in = (struct oceanm_stream_in *)stream;
    struct oceanm_audio_device *adev = in->dev;
    struct str_parms *parms;
    char value[64];
    int err;

    if (!kvpairs || !adev || in->is_fm) return 0;
    parms = str_parms_create_str(kvpairs);
    if (!parms) return 0;
    err = str_parms_get_str(parms, "routing", value, sizeof(value));
    if (err >= 0) {
        audio_devices_t devices = (audio_devices_t)strtoul(value, NULL, 0);
        pthread_mutex_lock(&adev->lock);
        in->devices = devices;
        if (!in->standby)
            mic_route_apply(adev_mixer(adev), devices, 1);
        adev->mic_route_devices = devices;
        ALOGI("mic routing → 0x%x", devices);
        pthread_mutex_unlock(&adev->lock);
    }
    str_parms_destroy(parms);
    return 0;
}
static char *in_get_parameters(const struct audio_stream *stream, const char *keys) {
    (void)stream;
    (void)keys;
    return strdup("");
}
static int in_set_gain(struct audio_stream_in *stream, float gain) {
    (void)stream;
    (void)gain;
    return 0;
}

/* AF may call start() before the first read(); without this soft FM gets -ENOSYS. */
static int in_start(const struct audio_stream_in *stream) {
    struct oceanm_stream_in *in = (struct oceanm_stream_in *)stream;
    struct oceanm_audio_device *adev = in->dev;
    int ret = 0;

    if (!adev)
        return -ENODEV;
    pthread_mutex_lock(&adev->lock);
    if (in->standby)
        ret = start_input(in);
    pthread_mutex_unlock(&adev->lock);
    return ret;
}

static int in_stop(const struct audio_stream_in *stream) {
    return in_standby(&((struct oceanm_stream_in *)stream)->stream.common);
}
static ssize_t in_read(struct audio_stream_in *stream, void *buffer, size_t bytes) {
    struct oceanm_stream_in *in = (struct oceanm_stream_in *)stream;
    struct oceanm_audio_device *adev = in->dev;
    struct pcm *pcm;
    unsigned int client_ch;
    size_t frame_size, frames, hw_bytes;
    int16_t *dst, *src;
    void *hw_buf = NULL;
    int ret;
    size_t i;

    if (!adev) {
        memset(buffer, 0, bytes);
        return bytes;
    }

    /*
     * Soft FM / mic capture share adev lock with out_write. Holding it across
     * pcm_read starves playback. Only lock for open/standby bookkeeping.
     */
    pthread_mutex_lock(&adev->lock);
    if (in->standby) {
        ret = start_input(in);
        if (ret != 0) {
            pthread_mutex_unlock(&adev->lock);
            memset(buffer, 0, bytes);
            usleep((int64_t)bytes * 1000000LL /
                   (audio_stream_in_frame_size(stream) * (in->sample_rate ? in->sample_rate : DEFAULT_RATE)));
            return bytes;
        }
    }
    pcm = in->pcm;
    client_ch = audio_channel_count_from_in_mask(in->channel_mask);
    if (client_ch == 0) client_ch = 1;
    pthread_mutex_unlock(&adev->lock);

    frame_size = audio_stream_in_frame_size(stream);
    frames = frame_size ? bytes / frame_size : 0;

    if (!in->is_fm && in->hw_channels == 2 && client_ch == 1 && frames > 0) {
        hw_bytes = frames * in->hw_channels * sizeof(int16_t);
        hw_buf = malloc(hw_bytes);
        if (!hw_buf) {
            memset(buffer, 0, bytes);
            return bytes;
        }
        ret = pcm ? pcm_read(pcm, hw_buf, hw_bytes) : -ENODEV;
        if (ret == 0) {
            dst = (int16_t *)buffer;
            src = (int16_t *)hw_buf;
            for (i = 0; i < frames; i++)
                dst[i] = src[i * 2]; /* left = builtin/HS mic */
        }
        free(hw_buf);
    } else {
        ret = pcm ? pcm_read(pcm, buffer, bytes) : -ENODEV;
    }

    if (ret != 0) {
        ALOGW("%s pcm_read failed: %s", in->is_fm ? "fm" : "mic",
              pcm ? pcm_get_error(pcm) : "null");
        in_standby(&stream->common);
        memset(buffer, 0, bytes);
        usleep((int64_t)bytes * 1000000LL /
               (frame_size * (in->sample_rate ? in->sample_rate : DEFAULT_RATE)));
    }
    return bytes;
}
static uint32_t in_get_input_frames_lost(struct audio_stream_in *stream) {
    (void)stream;
    return 0;
}
static int in_add_audio_effect(const struct audio_stream *stream, effect_handle_t effect) {
    (void)stream;
    (void)effect;
    return 0;
}
static int in_remove_audio_effect(const struct audio_stream *stream, effect_handle_t effect) {
    (void)stream;
    (void)effect;
    return 0;
}

static size_t samples_per_ms(uint32_t ms, uint32_t rate, uint32_t channels) {
    return (size_t)((uint64_t)ms * rate * channels / 1000);
}

static int adev_open_output_stream(struct audio_hw_device *dev, audio_io_handle_t handle,
                                   audio_devices_t devices, audio_output_flags_t flags,
                                   struct audio_config *config,
                                   struct audio_stream_out **stream_out, const char *address) {
    struct oceanm_audio_device *adev = (struct oceanm_audio_device *)dev;
    struct oceanm_stream_out *out;
    (void)handle;
    (void)flags;
    (void)address;

    *stream_out = NULL;
    out = calloc(1, sizeof(*out));
    if (!out) return -ENOMEM;

    out->dev = adev;
    out->standby = 1;
    out->devices = devices ? devices : AUDIO_DEVICE_OUT_SPEAKER;
    out->stream.common.get_sample_rate = out_get_sample_rate;
    out->stream.common.set_sample_rate = out_set_sample_rate;
    out->stream.common.get_buffer_size = out_get_buffer_size;
    out->stream.common.get_channels = out_get_channels;
    out->stream.common.get_format = out_get_format;
    out->stream.common.set_format = out_set_format;
    out->stream.common.standby = out_standby;
    out->stream.common.dump = out_dump;
    out->stream.common.set_parameters = out_set_parameters;
    out->stream.common.get_parameters = out_get_parameters;
    out->stream.common.add_audio_effect = out_add_audio_effect;
    out->stream.common.remove_audio_effect = out_remove_audio_effect;
    out->stream.get_latency = out_get_latency;
    out->stream.set_volume = out_set_volume;
    out->stream.write = out_write;
    out->stream.get_render_position = out_get_render_position;
    out->stream.get_next_write_timestamp = out_get_next_write_timestamp;

    out->sample_rate = config->sample_rate ? config->sample_rate : DEFAULT_RATE;
    out->channel_mask =
            config->channel_mask ? config->channel_mask : AUDIO_CHANNEL_OUT_STEREO;
    out->format = config->format != AUDIO_FORMAT_DEFAULT ? config->format : AUDIO_FORMAT_PCM_16_BIT;
    /* Force formats the card accepts for bring-up. */
    out->sample_rate = DEFAULT_RATE;
    out->channel_mask = AUDIO_CHANNEL_OUT_STEREO;
    out->format = AUDIO_FORMAT_PCM_16_BIT;
    config->sample_rate = out->sample_rate;
    config->channel_mask = out->channel_mask;
    config->format = out->format;
    out->frame_count = PERIOD_SIZE;

    *stream_out = &out->stream;
    return 0;
}

static void adev_close_output_stream(struct audio_hw_device *dev, struct audio_stream_out *stream) {
    (void)dev;
    out_standby(&stream->common);
    free(stream);
}

static int adev_set_parameters(struct audio_hw_device *dev, const char *kvpairs) {
    (void)dev;
    (void)kvpairs;
    return 0;
}
static char *adev_get_parameters(const struct audio_hw_device *dev, const char *keys) {
    (void)dev;
    (void)keys;
    return strdup("");
}
static int adev_init_check(const struct audio_hw_device *dev) {
    (void)dev;
    return 0;
}
static int adev_set_voice_volume(struct audio_hw_device *dev, float volume) {
    (void)dev;
    (void)volume;
    return 0;
}
static int adev_set_master_volume(struct audio_hw_device *dev, float volume) {
    (void)dev;
    (void)volume;
    return -ENOSYS;
}
static int adev_get_master_volume(struct audio_hw_device *dev, float *volume) {
    (void)dev;
    (void)volume;
    return -ENOSYS;
}
static int adev_set_master_mute(struct audio_hw_device *dev, bool muted) {
    (void)dev;
    (void)muted;
    return -ENOSYS;
}
static int adev_get_master_mute(struct audio_hw_device *dev, bool *muted) {
    (void)dev;
    (void)muted;
    return -ENOSYS;
}
static int adev_set_mode(struct audio_hw_device *dev, audio_mode_t mode) {
    ((struct oceanm_audio_device *)dev)->mode = mode;
    return 0;
}
static int adev_set_mic_mute(struct audio_hw_device *dev, bool state) {
    (void)dev;
    (void)state;
    return 0;
}
static int adev_get_mic_mute(const struct audio_hw_device *dev, bool *state) {
    (void)dev;
    *state = false;
    return 0;
}
static size_t adev_get_input_buffer_size(const struct audio_hw_device *dev,
                                         const struct audio_config *config) {
    (void)dev;
    return samples_per_ms(20, config->sample_rate ? config->sample_rate : DEFAULT_RATE,
                          audio_channel_count_from_in_mask(config->channel_mask
                                                                   ? config->channel_mask
                                                                   : AUDIO_CHANNEL_IN_STEREO)) *
           audio_bytes_per_sample(config->format ? config->format : AUDIO_FORMAT_PCM_16_BIT);
}

static int adev_open_input_stream(struct audio_hw_device *dev, audio_io_handle_t handle,
                                  audio_devices_t devices, struct audio_config *config,
                                  struct audio_stream_in **stream_in, audio_input_flags_t flags,
                                  const char *address, audio_source_t source) {
    struct oceanm_audio_device *adev = (struct oceanm_audio_device *)dev;
    struct oceanm_stream_in *in;
    (void)handle;
    (void)flags;
    (void)address;
    *stream_in = NULL;
    in = calloc(1, sizeof(*in));
    if (!in) return -ENOMEM;
    in->dev = adev;
    in->devices = devices;
    in->source = source;
    in->standby = 1;
    /* Do NOT use `!!(devices & FM_TUNER)` — BIT_IN alone matches every mic. */
    in->is_fm = (source == AUDIO_SOURCE_FM_TUNER) ||
                is_in_type(devices, AUDIO_DEVICE_IN_FM_TUNER);
    in->stream.common.get_sample_rate = in_get_sample_rate;
    in->stream.common.set_sample_rate = in_set_sample_rate;
    in->stream.common.get_buffer_size = in_get_buffer_size;
    in->stream.common.get_channels = in_get_channels;
    in->stream.common.get_format = in_get_format;
    in->stream.common.set_format = in_set_format;
    in->stream.common.standby = in_standby;
    in->stream.common.dump = in_dump;
    in->stream.common.set_parameters = in_set_parameters;
    in->stream.common.get_parameters = in_get_parameters;
    in->stream.common.add_audio_effect = in_add_audio_effect;
    in->stream.common.remove_audio_effect = in_remove_audio_effect;
    in->stream.set_gain = in_set_gain;
    in->stream.read = in_read;
    in->stream.get_input_frames_lost = in_get_input_frames_lost;
    in->stream.start = in_start;
    in->stream.stop = in_stop;
    in->sample_rate = config->sample_rate ? config->sample_rate : DEFAULT_RATE;
    in->channel_mask = config->channel_mask ? config->channel_mask : AUDIO_CHANNEL_IN_STEREO;
    /*
     * FMRadio asks 44100 stereo, but MTK Capture_3/CONNSYS is 48 kHz. Opening
     * at 44.1k causes RecordThread buffer overflow + pcm_write xruns (巨卡).
     * Force 48k/stereo; AF resamples to the AudioRecord client rate.
     */
    if (in->is_fm) {
        in->sample_rate = DEFAULT_RATE;
        in->channel_mask = AUDIO_CHANNEL_IN_STEREO;
    }
    in->format = config->format != AUDIO_FORMAT_DEFAULT ? config->format : AUDIO_FORMAT_PCM_16_BIT;
    in->frame_count = PERIOD_SIZE;
    config->sample_rate = in->sample_rate;
    config->channel_mask = in->channel_mask;
    config->format = in->format;
    ALOGI("open_input fm=%d source=%d devices=0x%x rate=%u", in->is_fm, source, devices,
          in->sample_rate);
    *stream_in = &in->stream;
    return 0;
}

static void adev_close_input_stream(struct audio_hw_device *dev, struct audio_stream_in *stream) {
    (void)dev;
    in_standby(&stream->common);
    free(stream);
}

static int adev_create_audio_patch(struct audio_hw_device *dev, unsigned int num_sources,
                                   const struct audio_port_config *sources,
                                   unsigned int num_sinks, const struct audio_port_config *sinks,
                                   audio_patch_handle_t *handle) {
    struct oceanm_audio_device *adev = (struct oceanm_audio_device *)dev;
    audio_devices_t src_dev = 0, sink_dev = 0;
    int mix_src = 0;
    unsigned int i;

    if (!handle || !sources || !sinks || num_sources == 0 || num_sinks == 0)
        return -EINVAL;

    for (i = 0; i < num_sources; i++) {
        if (sources[i].type == AUDIO_PORT_TYPE_DEVICE)
            src_dev |= sources[i].ext.device.type;
        else if (sources[i].type == AUDIO_PORT_TYPE_MIX)
            mix_src = 1;
    }
    for (i = 0; i < num_sinks; i++) {
        if (sinks[i].type == AUDIO_PORT_TYPE_DEVICE)
            sink_dev |= sinks[i].ext.device.type;
    }

    adev->next_patch_handle++;
    if (adev->next_patch_handle == 0) adev->next_patch_handle = 1;
    *handle = adev->next_patch_handle;

    /* mix→device: A17 primary routing (replaces legacy STREAM_ROUTING). */
    if (mix_src && sink_dev) {
        pthread_mutex_lock(&adev->lock);
        adev->route_devices = sink_dev;
        if (adev->fm_patch) {
            /* Keep FM HW path; don't let a mix patch wipe CONNSYS→GAIN1. */
            if (apply_fm_hw_route(adev, adev->fm_patch_sink) != 0)
                ALOGW("fm re-route on mix patch failed");
        } else if (adev->active_outs > 0) {
            apply_output_route(adev, sink_dev);
        }
        ALOGI("out patch handle=%d sink=0x%x active_outs=%d fm=%d", *handle, sink_dev,
              adev->active_outs, adev->fm_patch != 0);
        pthread_mutex_unlock(&adev->lock);
        return 0;
    }

    /* device→device: AOSP FMRadio AudioPatch FM_TUNER → Speaker/Headset. */
    if (is_in_type(src_dev, AUDIO_DEVICE_IN_FM_TUNER) && sink_dev) {
        audio_devices_t sink = sink_dev;
        int route_ok;
        pthread_mutex_lock(&adev->lock);
        /* Prefer wired HS alone when policy ORs SPEAKER|HP. */
        if (is_headset(sink) && (sink & AUDIO_DEVICE_OUT_SPEAKER))
            sink &= ~(AUDIO_DEVICE_OUT_SPEAKER | AUDIO_DEVICE_OUT_EARPIECE);
        /* Do not set fm_patch until hostless succeeds — else soft fallback never runs. */
        route_ok = apply_fm_hw_route(adev, sink);
        if (route_ok != 0) {
            ALOGW("fm HW patch refused sink=0x%x err=%d (soft fallback)", sink, route_ok);
            pthread_mutex_unlock(&adev->lock);
            return route_ok;
        }
        adev->fm_patch = *handle;
        adev->fm_patch_sink = sink;
        ALOGI("fm HW patch handle=%d sink=0x%x (req 0x%x)", *handle, sink, sink_dev);
        pthread_mutex_unlock(&adev->lock);
        return 0;
    }

    /* device→mix: FM Capture_3 / mic Capture_1 (APM SW bridge / AudioRecord). */
    if (src_dev && !sink_dev && !mix_src) {
        ALOGI("in soft patch handle=%d src=0x%x (device→mix)", *handle, src_dev);
        return 0;
    }

    ALOGW("create_audio_patch ENOSYS src=0x%x sink=0x%x mix_src=%d", src_dev, sink_dev, mix_src);
    return -ENOSYS;
}

static int adev_release_audio_patch(struct audio_hw_device *dev, audio_patch_handle_t handle) {
    struct oceanm_audio_device *adev = (struct oceanm_audio_device *)dev;
    struct mixer *mixer;

    pthread_mutex_lock(&adev->lock);
    if (adev->fm_patch && adev->fm_patch == handle) {
        ALOGI("fm HW patch release handle=%d", handle);
        fm_hostless_stop_locked(adev);
        mixer = adev_mixer(adev);
        if (mixer)
            fm_hw_clear_conn(mixer);
        adev->fm_patch = 0;
        adev->fm_patch_sink = 0;
        if (adev->active_outs == 0)
            disable_output_path(adev);
        else if (adev->route_devices)
            apply_output_route(adev, adev->route_devices);
    }
    pthread_mutex_unlock(&adev->lock);
    return 0;
}

/* API 3.0: HIDL calls these without NULL checks; stubs avoid audio.service SEGV. */
static int adev_get_audio_port(struct audio_hw_device *dev, struct audio_port *port) {
    (void)dev;
    (void)port;
    return -ENOSYS;
}

static int adev_set_audio_port_config(struct audio_hw_device *dev,
                                      const struct audio_port_config *config) {
    (void)dev;
    (void)config;
    return 0;
}

static int adev_dump(const audio_hw_device_t *device, int fd) {
    (void)device;
    (void)fd;
    return 0;
}

static int adev_close(hw_device_t *device) {
    struct oceanm_audio_device *adev = (struct oceanm_audio_device *)device;
    pthread_mutex_lock(&adev->lock);
    if (adev->fm_patch) {
        fm_hostless_stop_locked(adev);
        adev->fm_patch = 0;
        adev->fm_patch_sink = 0;
    }
    pthread_mutex_unlock(&adev->lock);
    smartpa_deinit(adev);
    if (g_adev == adev) g_adev = NULL;
    if (adev->mixer) {
        mixer_close(adev->mixer);
        adev->mixer = NULL;
    }
    free(device);
    return 0;
}

static int adev_open(const hw_module_t *module, const char *name, hw_device_t **device) {
    struct oceanm_audio_device *adev;
    if (strcmp(name, AUDIO_HARDWARE_INTERFACE) != 0) return -EINVAL;
    adev = calloc(1, sizeof(*adev));
    if (!adev) return -ENOMEM;
    pthread_mutex_init(&adev->lock, NULL);
    adev->device.common.tag = HARDWARE_DEVICE_TAG;
    adev->device.common.version = AUDIO_DEVICE_API_VERSION_3_0;
    adev->device.common.module = (struct hw_module_t *)module;
    adev->device.common.close = adev_close;
    adev->device.init_check = adev_init_check;
    adev->device.set_voice_volume = adev_set_voice_volume;
    adev->device.set_master_volume = adev_set_master_volume;
    adev->device.get_master_volume = adev_get_master_volume;
    adev->device.set_master_mute = adev_set_master_mute;
    adev->device.get_master_mute = adev_get_master_mute;
    adev->device.set_mode = adev_set_mode;
    adev->device.set_mic_mute = adev_set_mic_mute;
    adev->device.get_mic_mute = adev_get_mic_mute;
    adev->device.set_parameters = adev_set_parameters;
    adev->device.get_parameters = adev_get_parameters;
    adev->device.get_input_buffer_size = adev_get_input_buffer_size;
    adev->device.open_output_stream = adev_open_output_stream;
    adev->device.close_output_stream = adev_close_output_stream;
    adev->device.open_input_stream = adev_open_input_stream;
    adev->device.close_input_stream = adev_close_input_stream;
    adev->device.create_audio_patch = adev_create_audio_patch;
    adev->device.release_audio_patch = adev_release_audio_patch;
    adev->device.get_audio_port = adev_get_audio_port;
    adev->device.set_audio_port_config = adev_set_audio_port_config;
    adev->device.dump = adev_dump;
    g_adev = adev;
    smartpa_init(adev);
    *device = &adev->device.common;
    ALOGI("OceanM tinyalsa primary open (smartpa=%d)", adev->smartpa_ready);
    return 0;
}

static struct hw_module_methods_t hal_module_methods = {
        .open = adev_open,
};

struct audio_module HAL_MODULE_INFO_SYM = {
        .common =
                {
                        .tag = HARDWARE_MODULE_TAG,
                        .module_api_version = AUDIO_MODULE_API_VERSION_0_1,
                        .hal_api_version = HARDWARE_HAL_API_VERSION,
                        .id = AUDIO_HARDWARE_MODULE_ID,
                        .name = "OceanM mt6885-mt6359 tinyalsa HAL",
                        .author = "OceanM bringup",
                        .methods = &hal_module_methods,
                },
};
