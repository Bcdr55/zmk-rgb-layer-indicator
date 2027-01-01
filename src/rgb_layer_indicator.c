/*
 * Copyright (c) 2026 Engin Al
 *
 * SPDX-License-Identifier: MIT
 *
 * RGB layer indicator: while a configured layer is active, the underglow shows that layer's color
 * and effect. When no configured layer is active any more, the underglow goes back to exactly what
 * it was before (on/off, color, effect).
 *
 * The underglow saves its state to flash about a minute after each change, so a long indicator
 * could end up saved. To undo that after a restart (power loss, deep sleep), the previous state is
 * also saved here while an indicator is showing and put back at boot.
 *
 * With zmk-rgb-led-overlay, an indicator can name `leds` instead: then only those LEDs show its
 * color, drawn on top of the untouched underglow, and nothing needs saving or restoring.
 */

#define DT_DRV_COMPAT zmk_rgb_layer_indicator

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/rgb_underglow.h>

#if IS_ENABLED(CONFIG_ZMK_RGB_LED_OVERLAY)
#include <zmk_rgb_led_overlay/led_overlay.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1,
             "Only one zmk,rgb-layer-indicator node is supported");

struct layer_indicator {
    uint8_t layer;
    struct zmk_led_hsb color;
    uint8_t effect;
    // LEDs to paint through zmk-rgb-led-overlay; none means the whole underglow.
    const uint8_t *leds;
    uint8_t num_leds;
};

#define LEDS_NAME(node) _CONCAT(indicator_leds_, DT_DEP_ORD(node))

#define LEDS_ARRAY(node)                                                                           \
    COND_CODE_1(DT_NODE_HAS_PROP(node, leds),                                                      \
                (static const uint8_t LEDS_NAME(node)[] = DT_PROP(node, leds);), ())

DT_INST_FOREACH_CHILD(0, LEDS_ARRAY)

#define INDICATOR(node)                                                                            \
    {                                                                                              \
        .layer = DT_PROP(node, layer),                                                             \
        .color =                                                                                   \
            {                                                                                      \
                .h = DT_PROP_BY_IDX(node, color_hsb, 0),                                           \
                .s = DT_PROP_BY_IDX(node, color_hsb, 1),                                           \
                .b = DT_PROP_BY_IDX(node, color_hsb, 2),                                           \
            },                                                                                     \
        .effect = DT_PROP(node, effect),                                                           \
        .leds = COND_CODE_1(DT_NODE_HAS_PROP(node, leds), (LEDS_NAME(node)), (NULL)),              \
        .num_leds = DT_PROP_LEN_OR(node, leds, 0),                                                 \
    },

static const struct layer_indicator indicators[] = {DT_INST_FOREACH_CHILD(0, INDICATOR)};

static bool paints_leds(const struct layer_indicator *indicator) {
    return IS_ENABLED(CONFIG_ZMK_RGB_LED_OVERLAY) && indicator->num_leds > 0;
}

// The underglow state from before the indicator took over.
struct saved_underglow {
    struct zmk_led_hsb color;
    uint8_t effect;
    bool on;
};

static struct saved_underglow saved;
static const struct layer_indicator *showing;
static bool restore_at_boot;

#define SETTINGS_KEY "rgb_layer_ind/saved"

// The whole-underglow indicator to show: the highest active layer without `leds`.
static const struct layer_indicator *wanted_indicator(void) {
    const struct layer_indicator *best = NULL;

    for (size_t i = 0; i < ARRAY_SIZE(indicators); i++) {
        if (!paints_leds(&indicators[i]) && zmk_keymap_layer_active(indicators[i].layer) &&
            (best == NULL || indicators[i].layer > best->layer)) {
            best = &indicators[i];
        }
    }

    return best;
}

#if IS_ENABLED(CONFIG_ZMK_RGB_LED_OVERLAY)
// Repaint the overlay slot from the active layers that have `leds`; higher layers paint last.
static void update_led_indicators(void) {
    zmk_led_overlay_clear(CONFIG_ZMK_RGB_LAYER_INDICATOR_OVERLAY_SLOT);

    for (int layer = 0; layer < ZMK_KEYMAP_LAYERS_LEN; layer++) {
        if (!zmk_keymap_layer_active(layer)) {
            continue;
        }
        for (size_t i = 0; i < ARRAY_SIZE(indicators); i++) {
            const struct layer_indicator *indicator = &indicators[i];
            if (indicator->layer != layer || !paints_leds(indicator)) {
                continue;
            }
            struct led_rgb color = zmk_led_overlay_hsb(indicator->color.h, indicator->color.s,
                                                       indicator->color.b);
            for (uint8_t l = 0; l < indicator->num_leds; l++) {
                zmk_led_overlay_set(CONFIG_ZMK_RGB_LAYER_INDICATOR_OVERLAY_SLOT,
                                    indicator->leds[l], color);
            }
        }
    }

    zmk_led_overlay_commit();
}
#endif

static void restore_underglow(void) {
    zmk_rgb_underglow_set_hsb(saved.color);
    zmk_rgb_underglow_select_effect(saved.effect);
    if (saved.on) {
        zmk_rgb_underglow_on();
    } else {
        zmk_rgb_underglow_off();
    }
#if IS_ENABLED(CONFIG_SETTINGS)
    settings_delete(SETTINGS_KEY);
#endif
}

static void show_indicator(const struct layer_indicator *indicator) {
    if (showing == NULL) {
        // calc_*(0) return the current value unchanged.
        saved.color = zmk_rgb_underglow_calc_hue(0);
        saved.effect = zmk_rgb_underglow_calc_effect(0);
        zmk_rgb_underglow_get_state(&saved.on);
#if IS_ENABLED(CONFIG_SETTINGS)
        settings_save_one(SETTINGS_KEY, &saved, sizeof(saved));
#endif
    }

    zmk_rgb_underglow_set_hsb(indicator->color);
    zmk_rgb_underglow_select_effect(indicator->effect);
    zmk_rgb_underglow_on();
}

static int rgb_layer_indicator_listener(const zmk_event_t *eh) {
#if IS_ENABLED(CONFIG_ZMK_RGB_LED_OVERLAY)
    update_led_indicators();
#endif

    const struct layer_indicator *wanted = wanted_indicator();

    if (wanted == showing) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (wanted != NULL) {
        LOG_DBG("rgb layer indicator: showing layer %d", wanted->layer);
        show_indicator(wanted);
    } else {
        LOG_DBG("rgb layer indicator: restoring the underglow");
        restore_underglow();
    }
    showing = wanted;

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(rgb_layer_indicator, rgb_layer_indicator_listener);
ZMK_SUBSCRIPTION(rgb_layer_indicator, zmk_layer_state_changed);

#if IS_ENABLED(CONFIG_SETTINGS)

static int rgb_layer_indicator_settings_set(const char *name, size_t len,
                                            settings_read_cb read_cb, void *cb_arg) {
    if (!settings_name_steq(name, "saved", NULL)) {
        return -ENOENT;
    }
    if (len != sizeof(saved)) {
        return -EINVAL;
    }

    int rc = read_cb(cb_arg, &saved, sizeof(saved));
    if (rc >= 0) {
        // A restart happened while an indicator was showing.
        restore_at_boot = true;
    }

    return MIN(rc, 0);
}

// Runs after every setting is loaded, including the underglow's own state.
static int rgb_layer_indicator_settings_commit(void) {
    if (restore_at_boot && showing == NULL) {
        LOG_INF("rgb layer indicator: undoing an indicator left over from before the restart");
        restore_underglow();
    }
    restore_at_boot = false;

    return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(rgb_layer_indicator, "rgb_layer_ind", NULL,
                               rgb_layer_indicator_settings_set,
                               rgb_layer_indicator_settings_commit, NULL);

#endif /* IS_ENABLED(CONFIG_SETTINGS) */

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
