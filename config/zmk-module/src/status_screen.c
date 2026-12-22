/*
 * SPDX-License-Identifier: MIT
 *
 * ZMK's built-in 128x32 status screen plus the keyboard name under the battery.
 */
#include <lvgl.h>

#include <zmk/display/status_screen.h>
#include <zmk/display/widgets/battery_status.h>
#include <zmk/display/widgets/layer_status.h>
#include <zmk/display/widgets/output_status.h>

#include "pipar_logo.h"

static struct zmk_widget_battery_status battery_status_widget;
static struct zmk_widget_output_status output_status_widget;
static struct zmk_widget_layer_status layer_status_widget;

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);

    zmk_widget_battery_status_init(&battery_status_widget, screen);
    lv_obj_align(zmk_widget_battery_status_obj(&battery_status_widget), LV_ALIGN_TOP_RIGHT, 0, 0);

#if IS_ENABLED(CONFIG_ZMK_WIDGET_OUTPUT_STATUS)
    zmk_widget_output_status_init(&output_status_widget, screen);
    lv_obj_align(zmk_widget_output_status_obj(&output_status_widget), LV_ALIGN_TOP_LEFT, 0, 0);
#endif

    lv_obj_t *logo = lv_img_create(screen);
    lv_img_set_src(logo, &pipar_logo);
    /* Alpha-only image: draw it in the same colour as the other text */
    lv_obj_set_style_img_recolor(logo, lv_obj_get_style_text_color(screen, LV_PART_MAIN),
                                 LV_PART_MAIN);
    lv_obj_align(logo, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

    zmk_widget_layer_status_init(&layer_status_widget, screen);
    lv_obj_t *layer = zmk_widget_layer_status_obj(&layer_status_widget);
    lv_obj_set_style_text_font(layer, lv_theme_get_font_small(screen), LV_PART_MAIN);
    /* Keep long layer names from running into the keyboard name image */
    lv_label_set_long_mode(layer, LV_LABEL_LONG_CLIP);
    lv_obj_set_size(layer, 128 - PIPAR_LOGO_WIDTH - 2, lv_font_get_line_height(lv_theme_get_font_small(screen)));
    lv_obj_align(layer, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    return screen;
}
