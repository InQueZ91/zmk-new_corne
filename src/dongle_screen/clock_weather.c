/*
 * Time and weather, in the free corners beside the typing character:
 *
 *   14:32   (head)   [icon] 31°
 *   Wed                  25-33°
 *   30
 *
 * The dongle keeps time by itself between messages from the PC (pc_data.c). It has no battery,
 * so after a power cut it shows --:-- until the next one.
 * Weather turns dark when it is old and disappears when it is too old to be useful.
 */
#include <stdio.h>
#include <time.h>
#include <zephyr/kernel.h>
#include <zmk/display.h>

#include <dongle_screen/dongle_screen.h>

#define MINUTE_MS 60000
#define WEATHER_OLD_MS (3 * 60 * MINUTE_MS)
#define WEATHER_GONE_MS (6 * 60 * MINUTE_MS)

/* The head and shoulders (cat/base.png) leave x < 41 and x > 117 free, and more above y = 19. */
#define EDGE 3
#define LINE1_Y 0
#define LINE2_Y 19
#define LINE3_Y 32
#define ICON_Y 3
#define ICON_GAP 3

static lv_obj_t *time_label, *weekday_label, *day_label;
static lv_obj_t *weather_icon, *temp_label, *range_label;

static void draw_time(const struct dongle_pc_data *d, int64_t now) {
    static const char *const weekdays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    char text[24];

    if (!d->has_time) {
        dongle_label_set(time_label, "--:--");
        return;
    }
    time_t seconds = (time_t)(d->local_time + (now - d->time_uptime) / 1000);
    const struct tm *t = gmtime(&seconds); /* already local time */

    snprintf(text, sizeof(text), "%02d:%02d", t->tm_hour, t->tm_min);
    dongle_label_set(time_label, text);
    dongle_label_set(weekday_label, weekdays[t->tm_wday]);
    snprintf(text, sizeof(text), "%d", t->tm_mday);
    dongle_label_set(day_label, text);
}

static void draw_weather(const struct dongle_pc_data *d, int64_t now) {
    static uint8_t shown_icon = DONGLE_WEATHER_COUNT;
    static int shown_old = -1;
    int64_t age = now - d->weather_uptime;
    char text[16];

    if (!d->has_weather || age >= WEATHER_GONE_MS) {
        lv_obj_add_flag(weather_icon, LV_OBJ_FLAG_HIDDEN);
        dongle_label_set(temp_label, "");
        dongle_label_set(range_label, "");
        return;
    }

    bool old = age >= WEATHER_OLD_MS;
    if (old != shown_old) {
        shown_old = old;
        dongle_icon_color(weather_icon, old ? COLOR_DIM : COLOR_MUTED);
        lv_obj_set_style_text_color(temp_label, lv_color_hex(old ? COLOR_DIM : COLOR_TEXT),
                                    LV_PART_MAIN);
        lv_obj_set_style_text_color(range_label, lv_color_hex(old ? COLOR_DIM : COLOR_MUTED),
                                    LV_PART_MAIN);
    }

    snprintf(text, sizeof(text), "%d°", d->temp);
    lv_coord_t temp_x = SCREEN_W - EDGE - dongle_text_width(text, &lv_font_montserrat_18);
    dongle_label_set(temp_label, text);
    lv_obj_set_pos(temp_label, temp_x, LINE1_Y);

    if (d->weather != shown_icon) {
        shown_icon = d->weather;
        lv_img_set_src(weather_icon, &dongle_weather_icons[d->weather]);
    }
    lv_obj_set_pos(weather_icon, temp_x - ICON_GAP - DONGLE_WEATHER_ICON_W, ICON_Y);
    lv_obj_clear_flag(weather_icon, LV_OBJ_FLAG_HIDDEN);

    /* A dash next to a minus sign is hard to read. */
    snprintf(text, sizeof(text), d->low < 0 || d->high < 0 ? "%d/%d°" : "%d-%d°", d->low, d->high);
    dongle_label_set(range_label, text);
    lv_obj_set_pos(range_label,
                   SCREEN_W - EDGE - dongle_text_width(text, &lv_font_montserrat_12), LINE2_Y);
}

static void refresh_cb(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(refresh_work, refresh_cb);

/* Runs when a message arrives and when the minute changes. */
static void refresh_cb(struct k_work *work) {
    ARG_UNUSED(work);
    if (time_label == NULL) {
        return;
    }
    struct dongle_pc_data d = dongle_pc_data_get();
    int64_t now = k_uptime_get();

    draw_time(&d, now);
    draw_weather(&d, now);

    if (d.has_time) {
        int64_t into_minute = ((int64_t)(d.local_time % 60) * 1000 + now - d.time_uptime) % MINUTE_MS;
        k_work_reschedule_for_queue(zmk_display_work_q(), &refresh_work,
                                    K_MSEC(MINUTE_MS - into_minute));
    }
}

void dongle_clock_refresh(void) {
    /* Before that, dongle_clock_init() picks up what has arrived. */
    if (zmk_display_is_initialized()) {
        k_work_reschedule_for_queue(zmk_display_work_q(), &refresh_work, K_NO_WAIT);
    }
}

static lv_obj_t *create_label(lv_obj_t *page, const lv_font_t *font, uint32_t color, lv_coord_t y) {
    lv_obj_t *l = dongle_label(page, font, color);
    lv_label_set_text(l, "");
    lv_obj_set_pos(l, EDGE, y);
    return l;
}

void dongle_clock_init(lv_obj_t *page) {
    weekday_label = create_label(page, &lv_font_montserrat_12, COLOR_MUTED, LINE2_Y);
    day_label = create_label(page, &lv_font_montserrat_12, COLOR_MUTED, LINE3_Y);
    temp_label = create_label(page, &lv_font_montserrat_18, COLOR_TEXT, LINE1_Y);
    range_label = create_label(page, &lv_font_montserrat_12, COLOR_MUTED, LINE2_Y);
    weather_icon = lv_img_create(page);
    lv_obj_add_flag(weather_icon, LV_OBJ_FLAG_HIDDEN);
    time_label = create_label(page, &lv_font_montserrat_18, COLOR_TEXT, LINE1_Y);

    k_work_reschedule_for_queue(zmk_display_work_q(), &refresh_work, K_NO_WAIT);
}
