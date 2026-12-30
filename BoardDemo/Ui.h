#pragma once

#include <stdio.h>
#include <string.h>
#include <lvgl.h>

// LVGL screens for the round display. Value, brightness and timer share the gauge screen; menus share the menu screen; status screens share a text panel.
class Ui {
public:
  static constexpr int maxMenuItems = 6;
  static constexpr uint32_t white = 0xffffff;
  static constexpr uint32_t gray = 0x8a93a0;
  static constexpr uint32_t dim = 0x464d58;
  static constexpr uint32_t track = 0x262c36;
  static constexpr uint32_t cyan = 0x00c8ff;
  static constexpr uint32_t amber = 0xffb030;
  static constexpr uint32_t green = 0x40d070;
  static constexpr uint32_t red = 0xff4040;

  void begin() {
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
    menuTitle_ = createLabel(menuScreen_, "", &lv_font_montserrat_14, gray, -98);
    for (int i = 0; i < maxMenuItems; i++) {
      lv_obj_t *item = createLabel(menuScreen_, "", &lv_font_montserrat_20, white, 0);
      lv_obj_set_width(item, 150);
      lv_obj_set_style_pad_ver(item, 3, 0);
      lv_obj_set_style_radius(item, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_bg_color(item, lv_color_hex(cyan), LV_STATE_CHECKED);
      lv_obj_set_style_bg_opa(item, LV_OPA_COVER, LV_STATE_CHECKED);
      lv_obj_set_style_text_color(item, lv_color_black(), LV_STATE_CHECKED);
      lv_obj_set_style_text_color(item, lv_color_hex(dim), LV_STATE_DISABLED);
      menuItems_[i] = item;
    }
    menuHint_ = createLabel(menuScreen_, "", &lv_font_montserrat_14, gray, 92);

    panelScreen_ = createScreen();
    panelTitle_ = createLabel(panelScreen_, "", &lv_font_montserrat_14, gray, -82);
    panelText_ = createLabel(panelScreen_, "", &lv_font_montserrat_20, white, -2);
    lv_obj_set_width(panelText_, 210);
    panelHint_ = createLabel(panelScreen_, "", &lv_font_montserrat_14, gray, 86);

    // On the top layer, so that it covers whichever screen is shown.
    pairing_ = createLabel(lv_layer_top(), "", &lv_font_montserrat_20, white, 0);
    lv_obj_set_style_bg_color(pairing_, lv_color_hex(track), 0);
    lv_obj_set_style_bg_opa(pairing_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(pairing_, lv_color_hex(cyan), 0);
    lv_obj_set_style_border_width(pairing_, 2, 0);
    lv_obj_set_style_radius(pairing_, 16, 0);
    lv_obj_set_style_pad_all(pairing_, 16, 0);
    lv_obj_add_flag(pairing_, LV_OBJ_FLAG_HIDDEN);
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

  // Entries whose bit is set in disabled are dimmed. Unchanged entries are not redrawn, so callers can refresh the menu often.
  void showMenu(const char *title, const char *const *names, int count, int selected, uint32_t disabled, const char *hint) {
    setText(menuTitle_, title);
    setText(menuHint_, hint);
    if (count != menuCount_) {
      menuCount_ = count;
      for (int i = 0; i < maxMenuItems; i++) {
        if (i < count) {
          lv_obj_remove_flag(menuItems_[i], LV_OBJ_FLAG_HIDDEN);
          lv_obj_align(menuItems_[i], LV_ALIGN_CENTER, 0, 9 - (count - 1) * 15 + i * 30);
        } else {
          lv_obj_add_flag(menuItems_[i], LV_OBJ_FLAG_HIDDEN);
        }
      }
    }
    for (int i = 0; i < count; i++) {
      setText(menuItems_[i], names[i]);
      setState(menuItems_[i], LV_STATE_CHECKED, i == selected);
      setState(menuItems_[i], LV_STATE_DISABLED, (disabled & (1u << i)) != 0);
    }
    load(menuScreen_);
  }

  void showPanel(const char *title, const char *text, const char *hint, const lv_font_t *font = &lv_font_montserrat_20) {
    setText(panelTitle_, title);
    lv_obj_set_style_text_font(panelText_, font, 0);
    setText(panelText_, text);
    setText(panelHint_, hint);
    load(panelScreen_);
  }

  // Shows the Bluetooth pairing code over the current screen, or hides it when passkey is negative.
  void showPairing(int32_t passkey) {
    if (passkey == shownPasskey_) {
      return;
    }
    shownPasskey_ = passkey;
    if (passkey < 0) {
      lv_obj_add_flag(pairing_, LV_OBJ_FLAG_HIDDEN);
      return;
    }
    char text[32] = "";
    snprintf(text, sizeof(text), "PAIRING CODE\n%06ld", static_cast<long>(passkey));
    setText(pairing_, text);
    lv_obj_remove_flag(pairing_, LV_OBJ_FLAG_HIDDEN);
  }

private:
  static void setState(lv_obj_t *item, lv_state_t state, bool on) {
    if (on) {
      lv_obj_add_state(item, state);
    } else {
      lv_obj_remove_state(item, state);
    }
  }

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
  lv_obj_t *menuTitle_ = nullptr;
  lv_obj_t *menuItems_[maxMenuItems] = {};
  lv_obj_t *menuHint_ = nullptr;
  int menuCount_ = 0;
  lv_obj_t *panelScreen_ = nullptr;
  lv_obj_t *panelTitle_ = nullptr;
  lv_obj_t *panelText_ = nullptr;
  lv_obj_t *panelHint_ = nullptr;
  lv_obj_t *pairing_ = nullptr;
  int32_t shownPasskey_ = -1;
};
