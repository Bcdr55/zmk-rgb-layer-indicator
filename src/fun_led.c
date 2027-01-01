/*
 * Lights one LED on the right half while the FUN layer is active.
 * The left half watches the layer and sends on/off to the right half,
 * which draws the LED through zmk-rgb-led-overlay.
 */
#define DT_DRV_COMPAT zmk_behavior_fun_led

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk_rgb_led_overlay/led_overlay.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#define FUN_LAYER 4 /* your FUN layer number, counting from 0 */
#define FUN_LED 21  /* LED index on the right half */
#define SLOT 1      /* overlay slot not used by your other indicators */

static int pressed(struct zmk_behavior_binding *binding,
                   struct zmk_behavior_binding_event event) {
    zmk_led_overlay_set(SLOT, FUN_LED, zmk_led_overlay_hsb(330, 100, 100));
    zmk_led_overlay_commit();
    return ZMK_BEHAVIOR_OPAQUE;
}

static int released(struct zmk_behavior_binding *binding,
                    struct zmk_behavior_binding_event event) {
    zmk_led_overlay_clear(SLOT);
    zmk_led_overlay_commit();
    return ZMK_BEHAVIOR_OPAQUE;
}

/* Here "pressed" means FUN is on, "released" means FUN is off. */
static const struct behavior_driver_api fun_led_api = {
    .binding_pressed = pressed,
    .binding_released = released,
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &fun_led_api);

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/split/central.h>

static int fun_led_listener(const zmk_event_t *eh) {
    static bool was_on;
    bool on = zmk_keymap_layer_active(FUN_LAYER);

    if (on != was_on) {
        struct zmk_behavior_binding binding = {
            .behavior_dev = DEVICE_DT_NAME(DT_DRV_INST(0)),
        };
        struct zmk_behavior_binding_event event = {
            .timestamp = k_uptime_get(),
        };

        /* 0 = first (only) peripheral: the right half */
        if (zmk_split_central_invoke_behavior(0, &binding, event, on) >= 0) {
            was_on = on;
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(fun_led, fun_led_listener);
ZMK_SUBSCRIPTION(fun_led, zmk_layer_state_changed);

#endif /* central */
#endif /* DT_HAS_COMPAT_STATUS_OKAY */
