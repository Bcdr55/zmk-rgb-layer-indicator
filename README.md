# zmk-rgb-layer-indicator

A [ZMK](https://zmk.dev) module that shows a color on the RGB underglow while a layer is active,
and puts your own underglow back when the layer turns off.

- When a configured layer turns on, the underglow switches to that layer's color and effect (and
  turns on if it was off).
- When no configured layer is active any more, the underglow returns to exactly what it was
  before: on/off, color and effect.
- If several configured layers are active, the highest one wins.

ZMK saves the underglow state to flash about a minute after a change, so a long indicator could get
saved. While an indicator is showing, this module also saves the previous state, and puts it back
at boot if the keyboard restarted (power loss, deep sleep) in the middle of an indicator.

**Only some LEDs:** with [zmk-rgb-led-overlay](https://github.com/casab/zmk-rgb-led-overlay)
installed, give an indicator `leds = <...>` and only those LEDs show its color (solid), drawn on
top of your untouched underglow. Nothing is changed, saved or restored then.

## Add it to your zmk-config

1. `config/west.yml`:

   ```yaml
   manifest:
     remotes:
       - name: zmkfirmware
         url-base: https://github.com/zmkfirmware
       - name: casab
         url-base: https://github.com/casab
     projects:
       - name: zmk
         remote: zmkfirmware
         revision: main
         import: app/west.yml
       - name: zmk-rgb-layer-indicator
         remote: casab
         revision: main
     self:
       path: config
   ```

2. RGB underglow must be enabled (`CONFIG_ZMK_RGB_UNDERGLOW=y`).

3. In your keymap, add one node with a child per layer:

   ```dts
   / {
       rgb_layer_indicator {
           compatible = "zmk,rgb-layer-indicator";
           gaming {
               layer = <1>;
               color-hsb = <270 100 50>;   // hue 0-360, saturation 0-100, brightness 0-100
               leds = <4 5>;               // optional, needs zmk-rgb-led-overlay
           };
           numpad {
               layer = <5>;
               color-hsb = <120 100 40>;
               effect = <1>;               // breathe
           };
       };
   };
   ```

## Child properties

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `layer` | int | required | Layer number. |
| `color-hsb` | array | required | `<hue saturation brightness>`. |
| `effect` | int | 0 | 0 solid, 1 breathe, 2 spectrum, 3 swirl (whole-underglow indicators only). |
| `leds` | array | none | Only paint these LEDs, through zmk-rgb-led-overlay. |

## Kconfig

| Option | Default | Meaning |
| --- | --- | --- |
| `CONFIG_ZMK_RGB_LAYER_INDICATOR_OVERLAY_SLOT` | 0 | zmk-rgb-led-overlay slot for indicators with `leds`. |

## Notes

- RGB changes made while a whole-underglow indicator is showing (brightness, hue, ...) apply to
  the indicator and are undone when it ends. Indicators with `leds` don't have this problem.
- Works with `CONFIG_ZMK_RGB_UNDERGLOW_AUTO_OFF_IDLE`: the LEDs still turn off when idle.
- Momentary layers work too, but the LEDs will change every time you hold the key.

## License

MIT
