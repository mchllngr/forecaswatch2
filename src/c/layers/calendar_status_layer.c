#include "calendar_status_layer.h"
#include "battery_layer.h"
#include "c/appendix/config.h"
#include "c/appendix/memory_log.h"
#include "c/services/watch_services.h"

#define BATTERY_W 29
#define BATTERY_H 10
#define PADDING 4
#define MONTH_FONT_OFFSET 7
#define ICON_SLOT_1 GRect(PADDING, 0, 10, 10)
#define ICON_SLOT_2 GRect(PADDING * 2 + 10, 0, 10, 10)
// emery: center the icons within the taller status row.
#ifdef PBL_PLATFORM_EMERY
#define STATUS_ICON_Y(bounds_h, icon_h) (((bounds_h) - (icon_h)) / 2)
#define BATTERY_Y(bounds_h) (((bounds_h) - BATTERY_H) / 2)
#else
#define STATUS_ICON_Y(bounds_h, icon_h) ((void)(bounds_h), (void)(icon_h), 0)
#define BATTERY_Y(bounds_h) ((void)(bounds_h), 1)
#endif

#if defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_GABBRO)
#define MONTH_FONT_KEY FONT_KEY_GOTHIC_24
#elif defined(PBL_PLATFORM_CHALK)
#define MONTH_FONT_KEY FONT_KEY_GOTHIC_14
#else
#define MONTH_FONT_KEY FONT_KEY_GOTHIC_18
#endif

static Layer *s_calendar_status_layer;
#ifdef PBL_ROUND
static GRect s_month_frame;
#endif
static char s_calendar_month_text[10];
static GBitmap *s_mute_bitmap;
static GBitmap *s_bt_bitmap;
static GBitmap *s_bt_disconnect_bitmap;
static GColor s_bt_palette[2];
static GColor s_bt_disconnect_palette[2];
static GColor s_mute_palette[2];

static GRect month_text_rect(GRect bounds, GFont font) {
#if defined(PBL_PLATFORM_EMERY) || defined(PBL_ROUND)
    // Measure the month text to align it with the icons.
    const GRect measure_box = GRect(0, 0, bounds.size.w, bounds.size.h);
    const GSize text_size = graphics_text_layout_get_content_size(
        s_calendar_month_text, font, measure_box, GTextOverflowModeFill, GTextAlignmentCenter);
    const int text_y = bounds.origin.y + (bounds.size.h - text_size.h) / 2 - 5;
    return GRect(bounds.origin.x, text_y, bounds.size.w, text_size.h + 3);
#else
    (void)font;
    return GRect(0, -MONTH_FONT_OFFSET, bounds.size.w, 25);
#endif
}

static void draw_month_text(GContext *ctx, GRect bounds) {
    const GFont month_font = fonts_get_system_font(MONTH_FONT_KEY);
    graphics_context_set_text_color(ctx, GColorWhite);
    graphics_draw_text(
        ctx,
        s_calendar_month_text,
        month_font,
        month_text_rect(bounds, month_font),
        GTextOverflowModeFill,
        GTextAlignmentCenter,
        NULL);
}

static void draw_bitmap(GContext *ctx, GBitmap *bitmap, GRect frame) {
    graphics_context_set_compositing_mode(ctx, GCompOpSet);
    graphics_draw_bitmap_in_rect(ctx, bitmap, frame);
    graphics_context_set_compositing_mode(ctx, GCompOpAssign);
}

static void ensure_mute_bitmap_loaded(void) {
    if (!s_mute_bitmap) {
        s_mute_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_MUTE);
        s_mute_palette[0] = GColorWhite;
        s_mute_palette[1] = GColorClear;
        gbitmap_set_palette(s_mute_bitmap, s_mute_palette, false);
    }
}

static void ensure_bt_bitmap_loaded(void) {
    if (!s_bt_bitmap) {
        s_bt_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BT_CONNECT);
        s_bt_palette[0] = PBL_IF_COLOR_ELSE(GColorPictonBlue, GColorWhite);
        s_bt_palette[1] = GColorClear;
        gbitmap_set_palette(s_bt_bitmap, s_bt_palette, false);
    }
}

static void ensure_bt_disconnect_bitmap_loaded(void) {
    if (!s_bt_disconnect_bitmap) {
        s_bt_disconnect_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BT_DISCONNECT);
        s_bt_disconnect_palette[0] = PBL_IF_COLOR_ELSE(GColorRed, GColorWhite);
        s_bt_disconnect_palette[1] = GColorClear;
        gbitmap_set_palette(s_bt_disconnect_bitmap, s_bt_disconnect_palette, false);
    }
}

static void maybe_unload_calendar_status_bitmaps(bool show_qt, bool connected) {
    bool show_bt = connected && g_config->show_bt;
    bool show_bt_disconnect = !connected && g_config->show_bt_disconnect;

    if (!show_qt && s_mute_bitmap) {
        gbitmap_destroy(s_mute_bitmap);
        s_mute_bitmap = NULL;
    }

    if (!show_bt && s_bt_bitmap) {
        gbitmap_destroy(s_bt_bitmap);
        s_bt_bitmap = NULL;
    }

    if (!show_bt_disconnect && s_bt_disconnect_bitmap) {
        gbitmap_destroy(s_bt_disconnect_bitmap);
        s_bt_disconnect_bitmap = NULL;
    }
}

static void calendar_status_update_proc(Layer *layer, GContext *ctx) {
    GRect bounds = layer_get_bounds(layer);
    bool show_qt = show_qt_icon();
    bool connected = connection_service_peek_pebble_app_connection();
    bool show_bt = connected && g_config->show_bt;
    bool show_bt_disconnect = !connected && g_config->show_bt_disconnect;

#ifdef PBL_ROUND
    // Keep connection and quiet-time icons in the left margin, along the curve.
    const GRect icon_ring = grect_inset(bounds, GEdgeInsets(11));
    const int32_t mute_angle = DEG_TO_TRIGANGLE(show_bt || show_bt_disconnect ? 262 : 270);
    const int32_t connection_angle = DEG_TO_TRIGANGLE(show_qt ? 278 : 270);
    const GRect mute_frame = grect_centered_from_polar(icon_ring, GOvalScaleModeFitCircle, mute_angle, GSize(10, 10));
    const GRect connection_frame = grect_centered_from_polar(icon_ring, GOvalScaleModeFitCircle,
                                                           connection_angle, GSize(10, 10));
    const GRect month_frame = s_month_frame;
#else
    const int icon_x = show_qt ? ICON_SLOT_2.origin.x : ICON_SLOT_1.origin.x;
    const GRect mute_frame = GRect(ICON_SLOT_1.origin.x, STATUS_ICON_Y(bounds.size.h, ICON_SLOT_1.size.h),
                                  ICON_SLOT_1.size.w, ICON_SLOT_1.size.h);
    const GRect connection_frame = GRect(icon_x, STATUS_ICON_Y(bounds.size.h, 10), 10, 10);
    const GRect month_frame = bounds;
#endif

    maybe_unload_calendar_status_bitmaps(show_qt, connected);

    if (show_qt) {
        ensure_mute_bitmap_loaded();
        draw_bitmap(ctx, s_mute_bitmap, mute_frame);
    }

    if (show_bt) {
        ensure_bt_bitmap_loaded();
        draw_bitmap(ctx, s_bt_bitmap, connection_frame);
    } else if (show_bt_disconnect) {
        ensure_bt_disconnect_bitmap_loaded();
        draw_bitmap(ctx, s_bt_disconnect_bitmap, connection_frame);
    }

    draw_month_text(ctx, month_frame);
}

void calendar_status_layer_create(Layer* parent_layer, GRect frame) {
    MemoryHeapProbe probe = MEMORY_HEAP_PROBE_START("calendar_status_layer_create");

#ifdef PBL_ROUND
    s_month_frame = frame;
    s_calendar_status_layer = layer_create(layer_get_bounds(parent_layer));
#else
    s_calendar_status_layer = layer_create(frame);
#endif
    MEMORY_HEAP_PROBE_SAMPLE("after_layer_create", &probe);

    GRect bounds = layer_get_bounds(s_calendar_status_layer);

    // Set up bluetooth handler
    connection_service_subscribe((ConnectionHandlers) {
        .pebble_app_connection_handler = bluetooth_callback
    });
    MEMORY_HEAP_PROBE_SAMPLE("after_connection_subscribe", &probe);

    calendar_status_layer_refresh();

    layer_set_update_proc(s_calendar_status_layer, calendar_status_update_proc);
    MEMORY_HEAP_PROBE_SAMPLE("after_update_proc_set", &probe);

#ifdef PBL_ROUND
    const int battery_band_width = 24;
    battery_layer_create(s_calendar_status_layer,
                         GRect(bounds.size.w - battery_band_width, 0, battery_band_width, bounds.size.h));
#else
    battery_layer_create(s_calendar_status_layer, GRect(bounds.size.w - BATTERY_W - PADDING,
                         BATTERY_Y(bounds.size.h), BATTERY_W, BATTERY_H));
#endif
    MEMORY_HEAP_PROBE_SAMPLE("after_battery_layer_create", &probe);

    layer_add_child(parent_layer, s_calendar_status_layer);
    MEMORY_HEAP_PROBE_SAMPLE("after_parent_child_added", &probe);

    MEMORY_LOG_HEAP("after_calendar_status_layer_create");
    MEMORY_HEAP_PROBE_LOG_MIN(&probe);
}

void bluetooth_icons_refresh(bool connected) {
    (void)connected;
    layer_mark_dirty(s_calendar_status_layer);
}

void bluetooth_callback(bool connected) {
    bluetooth_icons_refresh(connected);
    if (!connected && g_config->vibe)
        vibes_double_pulse();
}

bool show_qt_icon() {
    return g_config->show_qt && quiet_time_is_active();
}

void status_icons_refresh() {
    layer_mark_dirty(s_calendar_status_layer);

    // Ensure bt icons are correct at start
    bluetooth_icons_refresh(connection_service_peek_pebble_app_connection());
}

void calendar_status_layer_refresh() {
    struct tm tm_now = watch_services_localtime();
    strftime(s_calendar_month_text, sizeof(s_calendar_month_text), "%b %Y", &tm_now);
    status_icons_refresh();
}

void calendar_status_layer_destroy() {
    MEMORY_LOG_HEAP("calendar_status_layer_destroy:before");
    battery_layer_destroy();
    if (s_mute_bitmap) {
        gbitmap_destroy(s_mute_bitmap);
        s_mute_bitmap = NULL;
    }
    if (s_bt_bitmap) {
        gbitmap_destroy(s_bt_bitmap);
        s_bt_bitmap = NULL;
    }
    if (s_bt_disconnect_bitmap) {
        gbitmap_destroy(s_bt_disconnect_bitmap);
        s_bt_disconnect_bitmap = NULL;
    }
    layer_destroy(s_calendar_status_layer);
    MEMORY_LOG_HEAP("calendar_status_layer_destroy:after");
}
