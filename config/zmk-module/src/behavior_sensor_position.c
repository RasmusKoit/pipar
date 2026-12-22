/*
 * SPDX-License-Identifier: MIT
 *
 * Encoder rotation -> tap of a (virtual) key position.
 */
#define DT_DRV_COMPAT zmk_behavior_sensor_position

#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>

#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include <zmk/sensors.h>
#include <zmk/virtual_key_position.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>

struct sensor_position_config {
    uint32_t cw_position;
    uint32_t ccw_position;
    uint32_t tap_ms;
};

struct sensor_position_data {
    struct sensor_value remainder[ZMK_KEYMAP_SENSORS_LEN][ZMK_KEYMAP_LAYERS_LEN];
    int triggers[ZMK_KEYMAP_SENSORS_LEN][ZMK_KEYMAP_LAYERS_LEN];
};

struct tap {
    uint32_t position;
    uint32_t tap_ms;
};

/* Taps are replayed one at a time so that press/release pairs never overlap. */
K_MSGQ_DEFINE(tap_queue, sizeof(struct tap), 32, 4);

static struct tap current;
static bool pressed;

static void tap_work_cb(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(tap_work, tap_work_cb);

static void raise_position(uint32_t position, bool state) {
    raise_zmk_position_state_changed(
        (struct zmk_position_state_changed){.source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL,
                                            .position = position,
                                            .state = state,
                                            .timestamp = k_uptime_get()});
}

static void tap_work_cb(struct k_work *work) {
    if (pressed) {
        pressed = false;
        raise_position(current.position, false);
        if (k_msgq_num_used_get(&tap_queue) > 0) {
            k_work_schedule(&tap_work, K_MSEC(current.tap_ms));
        }
    } else if (k_msgq_get(&tap_queue, &current, K_NO_WAIT) == 0) {
        pressed = true;
        raise_position(current.position, true);
        k_work_schedule(&tap_work, K_MSEC(current.tap_ms));
    }
}

static int accept_data(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event,
                       const struct zmk_sensor_config *sensor_config, size_t channel_data_size,
                       const struct zmk_sensor_channel_data *channel_data) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct sensor_position_data *data = dev->data;
    const int sensor = ZMK_SENSOR_POSITION_FROM_VIRTUAL_KEY_POSITION(event.position);
    const struct sensor_value value = channel_data[0].value;
    int triggers;

    /* Same accumulation as ZMK's built-in sensor-rotate behavior */
    if (value.val1 == 0) {
        triggers = value.val2;
    } else {
        struct sensor_value remainder = data->remainder[sensor][event.layer];

        remainder.val1 += value.val1;
        remainder.val2 += value.val2;

        if (remainder.val2 >= 1000000 || remainder.val2 <= -1000000) {
            remainder.val1 += remainder.val2 / 1000000;
            remainder.val2 %= 1000000;
        }

        int trigger_degrees = 360 / sensor_config->triggers_per_rotation;
        triggers = remainder.val1 / trigger_degrees;
        remainder.val1 %= trigger_degrees;

        data->remainder[sensor][event.layer] = remainder;
    }

    data->triggers[sensor][event.layer] = triggers;
    return 0;
}

static int process(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event,
                   enum behavior_sensor_binding_process_mode mode) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct sensor_position_config *config = dev->config;
    struct sensor_position_data *data = dev->data;
    const int sensor = ZMK_SENSOR_POSITION_FROM_VIRTUAL_KEY_POSITION(event.position);

    int triggers = data->triggers[sensor][event.layer];
    data->triggers[sensor][event.layer] = 0;

    if (mode != BEHAVIOR_SENSOR_BINDING_PROCESS_MODE_TRIGGER || triggers == 0) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }

    struct tap tap = {.position = triggers > 0 ? config->cw_position : config->ccw_position,
                      .tap_ms = config->tap_ms};

    for (int i = 0; i < (triggers > 0 ? triggers : -triggers); i++) {
        if (k_msgq_put(&tap_queue, &tap, K_NO_WAIT) != 0) {
            break;
        }
    }
    /* No-op if already scheduled, so a running tap keeps its timing */
    k_work_schedule(&tap_work, K_NO_WAIT);

    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api sensor_position_api = {
    .sensor_binding_accept_data = accept_data,
    .sensor_binding_process = process,
};

#define SENSOR_POSITION_INST(n)                                                                    \
    static const struct sensor_position_config config_##n = {                                      \
        .cw_position = DT_INST_PROP(n, cw_position),                                               \
        .ccw_position = DT_INST_PROP(n, ccw_position),                                             \
        .tap_ms = DT_INST_PROP(n, tap_ms),                                                         \
    };                                                                                             \
    static struct sensor_position_data data_##n;                                                   \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, &data_##n, &config_##n, POST_KERNEL,                    \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &sensor_position_api);

DT_INST_FOREACH_STATUS_OKAY(SENSOR_POSITION_INST)
