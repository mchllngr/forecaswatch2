#include "battery_layer.h"
#include "c/appendix/persist.h"
#include "c/appendix/memory_log.h"
#include "c/services/watch_services.h"

#define BATTERY_NUB_W 2
#define BATTERY_NUB_H 6
#define BATTERY_STROKE 1
#define FILL_PADDING 1
#define ICON_SPACING 3
#define BATTERY_POWER_ICON_W 7


static Layer *s_battery_layer;
static GBitmap *s_battery_power_bitmap;
static GColor s_battery_palette[2];
static bool s_battery_subscribed;

static void battery_state_handler(BatteryChargeState charge) {
    battery_layer_refresh();
}

#ifdef PBL_COLOR
static GColor get_battery_color(int level) {
    if (level >= 50)
        return GColorGreen;
    else if (level >= 30)
        return GColorYellow;
    else
        return GColorRed;
}
#endif

static void ensure_battery_power_bitmap_loaded(void) {
    if (!s_battery_power_bitmap) {
        s_battery_power_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BATTERY_CHARGING);
        s_battery_palette[0] = GColorWhite;
        s_battery_palette[1] = GColorClear;
        gbitmap_set_palette(s_battery_power_bitmap, s_battery_palette, false);
    }
}

static void maybe_unload_battery_power_bitmap(bool show_power_icon) {
    if (!show_power_icon && s_battery_power_bitmap) {
        gbitmap_destroy(s_battery_power_bitmap);
        s_battery_power_bitmap = NULL;
    }
}

static void draw_power_icon(GContext *ctx, GBitmap *icon_bitmap, GRect frame) {
    graphics_context_set_compositing_mode(ctx, GCompOpSet);
    graphics_draw_bitmap_in_rect(ctx, icon_bitmap, frame);
    graphics_context_set_compositing_mode(ctx, GCompOpAssign);
}

#ifdef PBL_ROUND
static void draw_battery_arc(GContext *ctx, GRect dial, int battery_level) {
    const GRect arc = grect_inset(dial, GEdgeInsets(6));
    const int32_t start = DEG_TO_TRIGANGLE(81);
    const int32_t end = DEG_TO_TRIGANGLE(99);
    const int32_t filled_start = end - (end - start) * battery_level / 100;

    graphics_context_set_stroke_width(ctx, 3);
    graphics_context_set_stroke_color(ctx, GColorLightGray);
    graphics_draw_arc(ctx, arc, GOvalScaleModeFitCircle, start, end);

    if (battery_level > 0) {
        graphics_context_set_stroke_color(ctx, get_battery_color(battery_level));
        graphics_draw_arc(ctx, arc, GOvalScaleModeFitCircle, filled_start, end);
    }
}
#endif

static void battery_update_proc(Layer *layer, GContext *ctx) {
    GRect bounds = layer_get_bounds(layer);
    int w = bounds.size.w;
    int h = bounds.size.h;
    BatteryChargeState battery_state = watch_services_battery_state();
    int battery_level = battery_state.charge_percent;
    bool show_power_icon = battery_state.is_charging || battery_state.is_plugged;

    maybe_unload_battery_power_bitmap(show_power_icon);

#ifdef PBL_ROUND
    // This layer covers only the right edge, so the dial's center is outside its bounds.
    const GRect dial = GRect(w - h, 0, h, h);
    draw_battery_arc(ctx, dial, battery_level);

    if (show_power_icon) {
        ensure_battery_power_bitmap_loaded();
        const GRect icon_ring = grect_inset(dial, GEdgeInsets(16));
        const GSize icon_size = gbitmap_get_bounds(s_battery_power_bitmap).size;
        const GRect frame = grect_centered_from_polar(icon_ring, GOvalScaleModeFitCircle,
                                                    DEG_TO_TRIGANGLE(90), icon_size);
        draw_power_icon(ctx, s_battery_power_bitmap, frame);
    }
#else
    int battery_x = BATTERY_POWER_ICON_W + ICON_SPACING;
    int battery_total_w = w - battery_x;
    int battery_w = battery_total_w - BATTERY_NUB_W;

    // Fill the battery level
    GRect color_bounds = GRect(
        battery_x + BATTERY_STROKE + FILL_PADDING, BATTERY_STROKE + FILL_PADDING,
        battery_w - (BATTERY_STROKE + FILL_PADDING) * 2, h - (BATTERY_STROKE + FILL_PADDING) * 2);
    GRect color_area = GRect(
        color_bounds.origin.x, color_bounds.origin.y,
        color_bounds.size.w * (battery_level + 10) / 110, color_bounds.size.h);
#ifdef PBL_COLOR
    graphics_context_set_fill_color(ctx, get_battery_color(battery_level));
#else
    graphics_context_set_fill_color(ctx, GColorWhite);
#endif
    graphics_fill_rect(ctx, color_area, 0, GCornerNone);

    if (show_power_icon) {
        ensure_battery_power_bitmap_loaded();
        const GSize icon_size = gbitmap_get_bounds(s_battery_power_bitmap).size;
        draw_power_icon(ctx, s_battery_power_bitmap,
                        GRect(0, (h - icon_size.h) / 2, icon_size.w, icon_size.h));
    }

    // Draw the white battery outline
    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_context_set_stroke_width(ctx, BATTERY_STROKE);
    graphics_draw_rect(ctx, GRect(battery_x, 0, battery_w, h));

    // Draw the battery nub on the right
    graphics_draw_rect(
        ctx,
        GRect(battery_x + battery_w - 1, h / 2 - BATTERY_NUB_H / 2, BATTERY_NUB_W + 1, BATTERY_NUB_H));
#endif
}

void battery_layer_create(Layer* parent_layer, GRect frame) {
    MemoryHeapProbe probe = MEMORY_HEAP_PROBE_START("battery_layer_create");

    s_battery_layer = layer_create(frame);
    MEMORY_HEAP_PROBE_SAMPLE("after_layer_create", &probe);

    layer_set_update_proc(s_battery_layer, battery_update_proc);
    if (!watch_services_battery_is_fixture()) {
        battery_state_service_subscribe(battery_state_handler);
        s_battery_subscribed = true;
    } else {
        s_battery_subscribed = false;
    }
    MEMORY_HEAP_PROBE_SAMPLE("after_battery_subscribe", &probe);
    layer_add_child(parent_layer, s_battery_layer);
    MEMORY_HEAP_PROBE_SAMPLE("after_layer_add_child", &probe);
    MEMORY_LOG_HEAP("after_battery_layer_create");
    MEMORY_HEAP_PROBE_LOG_MIN(&probe);
}

void battery_layer_refresh() {
    layer_mark_dirty(s_battery_layer);
}

void battery_layer_destroy() {
    MEMORY_LOG_HEAP("battery_layer_destroy:before");
    if (s_battery_subscribed) {
        battery_state_service_unsubscribe();
        s_battery_subscribed = false;
    }
    if (s_battery_power_bitmap) {
        gbitmap_destroy(s_battery_power_bitmap);
        s_battery_power_bitmap = NULL;
    }
    layer_destroy(s_battery_layer);
    MEMORY_LOG_HEAP("battery_layer_destroy:after");
}
