#include "sweden_public_transport.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace esphome::sweden_public_transport {

using tessera::Font;
namespace ui = tessera::ui;

// One departure as the add-on maps it (tessera-plugin.yaml, fetch "departures"): the line's public number, where it
// goes, and when it leaves (expected, and as planned), in seconds since 1970.
struct Departure {
  tessera::Text line, to;
  bool realtime = false;
  uint32_t at = 0, plan = 0;
};

struct Settings {
  tessera::Text stop;
  int walk_ = 0;
  bool has_stop_ = false, has_lines_ = false, late_ = true;
};

// A popup receives the tile's state directly from Tessera. Keep its own copy so it never borrows tile pointers.
class Board : protected Settings {
 protected:
  explicit Board(const tessera::Plugin *plugin, const Settings &settings = {}) : Settings(settings), plugin_(plugin) {}
  const tessera::Plugin *plugin_;
  tessera::List<Departure> departures_;
  tessera::Text wait_;
  bool stale_ = false;

  void load(JsonObjectConst data) {
    departures_.clear();
    for (JsonObjectConst item : data["items"].as<JsonArrayConst>()) {
      Departure d;
      d.line = item["line"] | "";
      d.to = item["to"] | "";
      d.at = item["at"] | 0u;
      d.realtime = (item["rt"] | 0) == 1;
      d.plan = item["plan"] | 0u;
      if (!d.at) { d.at = d.plan; d.realtime = false; }
      if (d.at && (item["cancel"] | 0) != 1) departures_.push_back(std::move(d));
    }
    std::sort(departures_.begin(), departures_.end(), [](const Departure &a, const Departure &b) { return a.at < b.at; });
    stale_ = data["stale"] | false;
    wait_ = data["wait"] | "";
  }

  std::vector<const Departure *> upcoming(uint32_t now) const {
    // The departures you can still make: not gone, and not leaving before you could walk there.
    std::vector<const Departure *> next;
    for (const auto &d : departures_)
      if (now && d.at >= now + static_cast<uint32_t>(walk_) * 60) next.push_back(&d);
    return next;
  }

  const char *status(uint32_t now, const std::vector<const Departure *> &next) const {
    return  !has_stop_ ? "choose_stop" : !has_lines_ ? "choose_lines" : !now ? "waiting" : !wait_.empty() ? (wait_ == "failed" ? "failed" : "waiting")
                                                        : next.empty() ? "none" : nullptr;
  }

  // Where it goes, and how late it runs when that is a minute or more (Trafiklab's expected time against the timetable's).
  std::string with_delay(const Departure &d) const {
    std::string result(d.to.c_str());
    if (!d.realtime) return result + " " + plugin_->text("scheduled");
    if (late_ && d.plan && d.at >= d.plan + 60)
      result += " " + tessera::format(plugin_->text("late"), static_cast<long>((d.at - d.plan) / 60));
    return result;
  }

  // How long until a departure leaves. The next one you can make counts down to the second (12:05, 0:42), so you know
  // exactly when to go; the ones after it in whole minutes, which is all a glance at them needs. An hour or more away is
  // a time of day.
  std::string when_text(uint32_t at, uint32_t now, bool exact = false) const {
    if (exact) {
      if (at <= now) return plugin_->text("now");
      const uint32_t left = at - now;
      if (left >= 3600) return tessera::clock_text(at);
      char text[8];
      snprintf(text, sizeof text, "%u:%02u", static_cast<unsigned>(left / 60), static_cast<unsigned>(left % 60));
      return text;
    }
    if (at <= now + 59) return plugin_->text("now");
    const uint32_t minutes = (at - now) / 60;
    if (minutes >= 60) return tessera::clock_text(at);
    return tessera::format(plugin_->text("minutes"), static_cast<long>(minutes));
  }

};

class Details : public tessera::Popup, private Board {
 public:
  Details(const tessera::Plugin *plugin, const Settings &settings) : Board(plugin, settings) {}

  void open(const tessera::PopupContext &c) override {
    const int h = ui::line_height(Font::BODY);
    const int gap = ui::px(5);
    const int top = std::max(c.key, ui::line_height(Font::TITLE)) + gap;
    const int stride = h + gap;
    const int count = std::min(12, std::max(1, (c.height - top - h) / stride));
    auto label = [&](int x, int y, int width, theme::Role role, Font font = Font::BODY) {
      auto *part = ui::label(c.parent, font, role);
      lv_obj_set_size(part, std::max(1, width), ui::line_height(font));
      lv_obj_set_pos(part, x, y);
      return part;
    };
    title_ = label(0, (top - gap - ui::line_height(Font::TITLE)) / 2, c.width - c.corner, theme::INK, Font::TITLE);
    ui::set_text(title_, stop.c_str());
    ui::marquee(title_);
    const int time_w = ui::text_width("00:00", Font::BODY) + gap;
    const int left_w = std::max(time_w, ui::text_width(tessera::format(plugin_->text("minutes"), 59L), Font::BODY) + gap);
    rows_.resize(count);
    for (int i = 0; i < count; ++i) {
      const int y = top + i * stride;
      auto &r = rows_[i];
      r.clock = label(0, y, time_w, theme::INK);
      r.route = label(time_w, y, c.width - time_w - left_w, theme::INK);
      if (i == 0) ui::marquee(r.route);
      r.left = label(c.width - left_w, y, left_w, theme::INK);
      lv_obj_set_style_text_align(r.left, LV_TEXT_ALIGN_RIGHT, 0);
    }
    message_ = label(0, top, c.width, theme::MUTED);
    footer_ = label(0, top, c.width, theme::MUTED);
    lv_obj_set_style_text_align(footer_, LV_TEXT_ALIGN_RIGHT, 0);
    width_ = c.width;
    top_ = top;
    stride_ = stride;
  }

  void on_state(JsonObjectConst data) override {
    load(data);
    on_tick(tessera::epoch());
  }

  void on_tap() override {
    page_ = (page_ + 1) % pages_;
    on_tick(tessera::epoch());
  }

  void on_tick(uint32_t now) override {
    const auto next = upcoming(now);
    const char *why = status(now, next);
    const size_t count = why ? 0 : next.size();
    pages_ = count ? (count + rows_.size() - 1) / rows_.size() : 1;
    page_ %= pages_;
    const size_t first = page_ * rows_.size();
    const size_t shown = std::min(rows_.size(), count - first);
    ui::set_text(message_, why ? plugin_->text(why) : "");
    for (size_t i = 0; i < rows_.size(); ++i) {
      auto &r = rows_[i];
      for (auto *part : {r.clock, r.route, r.left}) lv_obj_set_hidden(part, i >= shown);
      if (i >= shown) continue;
      const auto &d = *next[first + i];
      ui::set_text(r.clock, tessera::clock_text(d.at));
      ui::set_text(r.route, std::string(d.line.c_str()) + "  " + with_delay(d));
      ui::set_text(r.left, when_text(d.at, now, first + i == 0));
    }
    lv_obj_set_y(footer_, top_ + std::max(1, static_cast<int>(shown)) * stride_);
    std::string text;
    if (pages_ > 1) text = std::to_string(page_ + 1) + "/" + std::to_string(pages_) + "  " + plugin_->text("more") + "   ";
    text += plugin_->text(stale_ && (now / 5) % 2 ? "old" : "attribution");
    if (pages_ > 1 && ui::text_width(text, Font::BODY) > width_)
      text = std::to_string(page_ + 1) + "/" + std::to_string(pages_) + "  " + plugin_->text(stale_ && (now / 5) % 2 ? "old" : "attribution");
    ui::set_text(footer_, text);
  }

  void on_theme() override {
    ui::set_color(title_, theme::INK);
    for (auto &r : rows_)
      for (auto *part : {r.clock, r.route, r.left}) ui::set_color(part, theme::INK);
    ui::set_color(message_, theme::MUTED);
    ui::set_color(footer_, theme::MUTED);
  }

 private:
  struct DetailRow { lv_obj_t *clock{}, *route{}, *left{}; };
  tessera::List<DetailRow> rows_;
  lv_obj_t *title_{}, *message_{}, *footer_{};
  int width_ = 0, top_ = 0, stride_ = 0;
  size_t page_ = 0, pages_ = 1;
};

// The tile. A single cell: the next departure big, with its line and destination above it and the two after it below.
// Two columns or more: a row per departure, as many as fit. The add-on sends new times once a minute; the countdown
// runs every second on the screen's own clock, and only a text that changes is set again.
class NextTile : public tessera::Tile, private Board {
 public:
  explicit NextTile(const tessera::Plugin *plugin) : Board(plugin) {}

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    // Wide cards use a list even in a one-column screen grid.
    list_ = c.columns >= 2 || c.width >= ui::px(280);
    height_ = c.height - ui::line_height(Font::BODY) - ui::px(list_ ? 1 : 3);
    attribution_ = ui::label(c.parent, Font::BODY, theme::MUTED);
    // The source credit alternates with a translated warning; both get the full footer width.
    lv_obj_set_size(attribution_, c.width, ui::line_height(Font::BODY));
    lv_obj_set_style_text_align(attribution_, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(attribution_, 0, c.height - ui::line_height(Font::BODY));
    ui::set_text(attribution_, plugin_->text("attribution"));
    stop = c.options["stop"]["label"] | "";
    walk_ = c.options["walk"] | 0;
    has_stop_ = !std::string(c.options["stop"]["value"] | "").empty();
    has_lines_ = c.options["selected_lines"].as<JsonArrayConst>().size() > 0;
    late_ = c.options["late"] | true;
    head_ = std::max(ui::line_height(Font::TITLE), ui::line_height(Font::BODY)) + ui::px(4);
    gap_ = ui::px(ui::large() ? 8 : 5);
    if (list_) {
      // Tighten vertical spacing only when it preserves another departure above the separate source credit.
      const int compact_head = std::max(ui::line_height(Font::TITLE), ui::line_height(Font::BODY));
      const int compact_gap = ui::px(2);
      const int regular_rows = (height_ + gap_) / (head_ + gap_);
      const int compact_rows = (height_ + compact_gap) / (compact_head + compact_gap);
      if (regular_rows < 3 && compact_rows > regular_rows) {
        head_ = compact_head;
        gap_ = compact_gap;
      }
      const int row = head_ + gap_;
      rows_.resize(std::max(1, std::min(6, (height_ + gap_) / row)));
      for (size_t i = 0; i < rows_.size(); ++i) make_row(rows_[i], c.parent, static_cast<int>(i) * row);
      note_ = ui::label(c.parent, Font::BODY, theme::MUTED);
      // One line high: a label of LVGL's own height wraps what does not fit onto a second line under the card.
      lv_obj_set_size(note_, width_, ui::line_height(Font::BODY));
      lv_obj_set_pos(note_, 0, height_ - ui::line_height(Font::BODY));
    } else {
      rows_.resize(1);
      make_row(rows_[0], c.parent, 0);
      big_ = ui::label(c.parent, Font::VALUE, theme::INK);
      lv_obj_set_width(big_, width_);
      later_ = ui::label(c.parent, Font::BODY, theme::MUTED);
      lv_obj_set_size(later_, width_, ui::line_height(Font::BODY));   // one line, cut with dots (as note_)
      lv_obj_set_pos(later_, 0, height_ - ui::line_height(Font::BODY));
    }
  }

  void on_state(JsonObjectConst data) override { load(data); }

  void on_tap() override {
    if (!has_stop_ || !has_lines_) return;
    tessera::show_popup(plugin_, [plugin = plugin_, settings = Settings(*this)]() {
      return new Details(plugin, settings);
    }, tessera::PopupWidth::WIDE);
  }

  void on_tick(uint32_t now) override {
    const auto next = upcoming(now);
    const char *why = status(now, next);
    ui::set_text(attribution_, plugin_->text(stale_ && (now / 5) % 2 ? "old" : "attribution"));
    if (list_) paint_list(next, why, now);
    else paint_single(next, why, now);
  }

  void on_theme() override {
    ui::set_color(attribution_, theme::MUTED);
    for (auto &r : rows_) {
      lv_obj_set_style_bg_color(r.badge, ui::color(theme::ACCENT), 0);
      ui::set_color(r.number, theme::ON_ACCENT);
      ui::set_color(r.to, list_ ? theme::INK : theme::MUTED);
      if (r.when) ui::set_color(r.when, theme::INK);
    }
    if (big_) ui::set_color(big_, theme::INK);
    if (later_) ui::set_color(later_, theme::MUTED);
    if (note_) ui::set_color(note_, theme::MUTED);
  }

 private:
  struct Row {
    lv_obj_t *badge{}, *number{}, *to{}, *when{};
    int y = 0;
  };

  void make_row(Row &r, lv_obj_t *parent, int y) {
    r.y = y;
    r.badge = ui::block(parent, theme::ACCENT);
    r.number = ui::label(r.badge, Font::TITLE, theme::ON_ACCENT);
    lv_label_set_long_mode(r.number, LV_LABEL_LONG_CLIP);
    lv_obj_center(r.number);
    r.to = ui::label(parent, Font::BODY, list_ ? theme::INK : theme::MUTED);
    if (y < 2 * (head_ + gap_)) ui::marquee(r.to);
    if (list_) {
      r.when = ui::label(parent, Font::TITLE, theme::INK);
      lv_obj_set_style_text_align(r.when, LV_TEXT_ALIGN_RIGHT, 0);
    }
  }

  // The line's badge as wide as its number, and the rest of the row beside it.
  void place_row(Row &r, const std::string &line, const std::string &to, const std::string &when) {
    const bool shown = !line.empty();
    lv_obj_set_style_opa(r.badge, shown ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    ui::set_text(r.number, line);
    const int pad = ui::px(ui::large() ? 8 : 5);
    const int badge_w = shown ? std::min(width_ / 2, ui::text_width(line, Font::TITLE) + 2 * pad) : 0;
    lv_obj_set_size(r.badge, std::max(1, badge_w), head_);
    lv_obj_set_pos(r.badge, 0, r.y);
    lv_obj_center(r.number);
    const int x = shown ? badge_w + ui::px(6) : 0;
    int right = width_;
    if (r.when) {
      const int when_w = when.empty() ? 0 : ui::text_width(when, Font::TITLE) + ui::px(2);
      ui::set_text(r.when, when);
      lv_obj_set_size(r.when, std::max(1, when_w), ui::line_height(Font::TITLE));
      lv_obj_set_pos(r.when, width_ - when_w, r.y + (head_ - ui::line_height(Font::TITLE)) / 2);
      right = width_ - when_w - (when_w ? ui::px(6) : 0);
    }
    ui::set_text(r.to, to);
    lv_obj_set_size(r.to, std::max(1, right - x), ui::line_height(Font::BODY));
    lv_obj_set_pos(r.to, x, r.y + (head_ - ui::line_height(Font::BODY)) / 2);
  }

  void paint_single(const std::vector<const Departure *> &next, const char *why, uint32_t now) {
    Row &r = rows_[0];
    if (why) {
      place_row(r, "", "", "");
      big_text(plugin_->text(why), Font::BODY_LARGE, theme::MUTED);
      ui::set_text(later_, "");
      return;
    }
    const Departure &d = *next[0];
    place_row(r, std::string(d.line.c_str()), with_delay(d), "");
    // The time takes the largest face that fits the card. The line with the next times stays only where it costs the
    // time nothing: on a small cell (the CYD's) it goes, and the time is as large as the cell allows.
    const std::string when = when_text(d.at, now, true);
    // The face is chosen for the shape of the time, not its digits, so it never jumps a size as a second ticks by.
    const std::string shape = digits_as_zero(when);
    const Font alone = fitting(shape, height_ - head_);
    const bool with_later = fitting(shape, height_ - head_ - ui::line_height(Font::BODY)) == alone;
    const Font face = alone;
    big_text(when, face, theme::INK, with_later);
    std::string list;
    for (size_t i = 1; i < next.size() && i < 3; ++i) {
      if (!list.empty()) list += " \u00B7 ";
      list += when_text(next[i]->at, now);
    }
    if (!with_later) ui::set_text(later_, "");
    else if (stale_) ui::set_text(later_, plugin_->text("old"));
    else ui::set_text(later_, list.empty() ? std::string() : tessera::fill(plugin_->text("then"), "list", list));
  }

  static std::string digits_as_zero(std::string text) {
    for (char &c : text)
      if (c >= '1' && c <= '9') c = '0';
    return text;
  }

  // The largest of the big faces `text` fits in, `room` high and the card wide; BODY_LARGE when none does.
  Font fitting(const std::string &text, int room) const {
    for (Font f : {Font::VALUE, Font::HEADLINE, Font::TITLE})
      if (ui::text_width(text, f) <= width_ && ui::line_height(f) <= room) return f;
    return Font::BODY_LARGE;
  }

  void big_text(const std::string &text, Font face, theme::Role role, bool with_later = true) {
    ui::set_font(big_, face);
    ui::set_color(big_, role);
    ui::set_text(big_, text);
    const int h = ui::line_height(face);
    lv_obj_set_height(big_, h);
    // Between the head and the line under it (or the card's foot without that line), in the middle.
    const int top = head_, bottom = height_ - (with_later ? ui::line_height(Font::BODY) : 0);
    lv_obj_set_pos(big_, 0, top + std::max(0, (bottom - top - h) / 2));
  }

  void paint_list(const std::vector<const Departure *> &next, const char *why, uint32_t now) {
    for (size_t i = 0; i < rows_.size(); ++i) {
      if (i == 0 && why) {
        place_row(rows_[0], "", plugin_->text(why), "");
        continue;
      }
      if (why || i >= next.size()) {
        place_row(rows_[i], "", "", "");
        continue;
      }
      place_row(rows_[i], std::string(next[i]->line.c_str()), with_delay(*next[i]), when_text(next[i]->at, now, i == 0));
    }
    // The bottom row says when the times are old, if there is room below the rows.
    const int used = static_cast<int>(rows_.size()) * (head_ + gap_);
    ui::set_text(note_, stale_ && used + ui::line_height(Font::BODY) <= height_ ? plugin_->text("old") : "");
  }

  int width_ = 0, height_ = 0, head_ = 0, gap_ = 0;
  bool list_ = false;
  tessera::List<Row> rows_;
  lv_obj_t *big_{}, *later_{}, *note_{}, *attribution_{};
};

void SwedenPublicTransport::setup() {
  add_tile("next", [this]() { return new NextTile(this); });
}

}  // namespace esphome::sweden_public_transport
