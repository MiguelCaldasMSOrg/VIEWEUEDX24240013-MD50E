#pragma once

#include <string.h>
#include <lvgl.h>

// LVGL screens for the round display. Value, brightness and timer share the gauge screen.
class Ui {
public:
  static constexpr int menuItemCount = 4;
  static constexpr uint32_t white = 0xffffff;
  static constexpr uint32_t gray = 0x8a93a0;
  static constexpr uint32_t track = 0x262c36;
  static constexpr uint32_t cyan = 0x00c8ff;
  static constexpr uint32_t amber = 0xffb030;
  static constexpr uint32_t green = 0x40d070;
  static constexpr uint32_t red = 0xff4040;

  void begin() {
    static const char *const menuNames[menuItemCount] = {"Value", "Brightness", "Timer", "Info"};

    gaugeScreen_ = createScreen();
    arc_ = lv_arc_create(gaugeScreen_);
    lv_obj_set_size(arc_, 224, 224);
    lv_obj_center(arc_);
    lv_arc_set_rotation(arc_, 135);
    lv_arc_set_bg_angles(arc_, 0, 270);
    lv_obj_remove_style(arc_, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(arc_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc_, 14, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc_, 14, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_, lv_color_hex(track), LV_PART_MAIN);
    createLabel(gaugeScreen_, "VIEWE", &lv_font_montserrat_14, gray, -55);
    number_ = createLabel(gaugeScreen_, "", &lv_font_montserrat_48, white, -12);
    caption_ = createLabel(gaugeScreen_, "", &lv_font_montserrat_20, white, 32);
    hint_ = createLabel(gaugeScreen_, "", &lv_font_montserrat_14, gray, 82);

    menuScreen_ = createScreen();
    createLabel(menuScreen_, "MENU", &lv_font_montserrat_14, gray, -88);
    for (int i = 0; i < menuItemCount; i++) {
      lv_obj_t *item = createLabel(menuScreen_, menuNames[i], &lv_font_montserrat_20, white, -50 + i * 36);
      lv_obj_set_width(item, 150);
      lv_obj_set_style_pad_ver(item, 4, 0);
      lv_obj_set_style_radius(item, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_bg_color(item, lv_color_hex(cyan), LV_STATE_CHECKED);
      lv_obj_set_style_bg_opa(item, LV_OPA_COVER, LV_STATE_CHECKED);
      lv_obj_set_style_text_color(item, lv_color_black(), LV_STATE_CHECKED);
      menuItems_[i] = item;
    }

    infoScreen_ = createScreen();
    createLabel(infoScreen_, "DEVICE", &lv_font_montserrat_14, gray, -82);
    info_ = createLabel(infoScreen_, "", &lv_font_montserrat_20, white, -2);
    createLabel(infoScreen_, "HOLD: MENU", &lv_font_montserrat_14, gray, 86);
  }

  void showGauge(const char *caption, uint32_t color, const char *hint) {
    setText(caption_, caption);
    setText(hint_, hint);
    lv_obj_set_style_text_color(caption_, lv_color_hex(color), 0);
    lv_obj_set_style_arc_color(arc_, lv_color_hex(color), LV_PART_INDICATOR);
    load(gaugeScreen_);
  }

  void setGauge(int32_t value, int32_t maximum, const char *text) {
    lv_arc_set_range(arc_, 0, maximum);
    lv_arc_set_value(arc_, value);
    setText(number_, text);
  }

  void showMenu(int selected) {
    for (int i = 0; i < menuItemCount; i++) {
      if (i == selected) {
        lv_obj_add_state(menuItems_[i], LV_STATE_CHECKED);
      } else {
        lv_obj_remove_state(menuItems_[i], LV_STATE_CHECKED);
      }
    }
    load(menuScreen_);
  }

  void showInfo(const char *text) {
    setText(info_, text);
    load(infoScreen_);
  }

private:
  static lv_obj_t *createScreen() {
    lv_obj_t *screen = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    return screen;
  }

  static lv_obj_t *createLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color, int32_t offsetY) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, offsetY);
    return label;
  }

  // Unchanged text is not redrawn, so callers can update on every loop.
  static void setText(lv_obj_t *label, const char *text) {
    if (strcmp(lv_label_get_text(label), text) != 0) {
      lv_label_set_text(label, text);
    }
  }

  static void load(lv_obj_t *screen) {
    if (lv_screen_active() != screen) {
      lv_screen_load(screen);
    }
  }

  lv_obj_t *gaugeScreen_ = nullptr;
  lv_obj_t *arc_ = nullptr;
  lv_obj_t *number_ = nullptr;
  lv_obj_t *caption_ = nullptr;
  lv_obj_t *hint_ = nullptr;
  lv_obj_t *menuScreen_ = nullptr;
  lv_obj_t *menuItems_[menuItemCount] = {};
  lv_obj_t *infoScreen_ = nullptr;
  lv_obj_t *info_ = nullptr;
};
