#include "tfl_arrivals.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace esphome::tfl_arrivals {

using tessera::Font;
namespace ui = tessera::ui;

// The fetch sends six arrivals (limit: 6 in the manifest).
static constexpr int MAX_ARRIVALS = 6;

// One arrival as the app maps it (tessera-plugin.yaml, fetch "arrivals"). Fixed fields, so the whole list is one block
// of the tile's own memory, which the core puts in PSRAM (a Tile's operator new). Texts arrive cut at 48 bytes.
struct Arrival {
  char line[12];       // the route: "73", "N207", "Elizabeth line"
  char to[49];         // where it goes
  uint32_t at;         // when it is expected, seconds since 1970
};

static void copy(char *to, size_t size, const char *from) { snprintf(to, size, "%s", from ? from : ""); }

// TfL's stop names have double spaces in places ("Oxford Circus Station  / Great Titchfiel"): one is enough.
static void squeeze(char *text) {
  char *out = text;
  for (const char *in = text; *in; ++in)
    if (!(*in == ' ' && out > text && out[-1] == ' ')) *out++ = *in;
  *out = '\0';
}

// The tile. A single cell: the next arrival's route and destination at the top, the minutes until it comes big, and the
// two after it below. Two columns or more: a row per arrival (up to six) and the stop's name underneath. The app
// sends new times once a minute; the countdown runs every second on the screen's own clock, and only a text that
// changes is set again.
class NextTile : public tessera::Tile {
 public:
  explicit NextTile(const tessera::Plugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    walk_ = c.options["walk"] | 0;
    has_stop_ = (c.options["stop"] | "")[0] != '\0';
    list_ = c.columns >= 2;
    head_ = std::max(ui::line_height(Font::TITLE), ui::line_height(Font::BODY)) + ui::px(4);
    gap_ = ui::px(ui::large() ? 8 : 5);
    pad_ = ui::px(ui::large() ? 8 : 5);
    const int foot = ui::line_height(Font::BODY);
    if (list_) {
      // Up to six rows, as many as fit above the line with the stop's name.
      row_count_ = std::max(1, std::min(MAX_ARRIVALS, (height_ - foot + gap_) / (head_ + gap_)));
      for (int i = 0; i < row_count_; ++i) make_row(rows_[i], c.parent, i * (head_ + gap_));
    } else {
      row_count_ = 1;
      make_row(rows_[0], c.parent, 0);
      big_ = ui::label(c.parent, Font::VALUE, theme::INK);
      lv_obj_set_width(big_, width_);
    }
    // One line at the foot: the stop (list) or the arrivals after the next (single cell), or that the times are old.
    foot_ = ui::label(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_size(foot_, width_, foot);
    lv_obj_set_pos(foot_, 0, height_ - foot);
  }

  void on_state(JsonObjectConst data) override {
    count_ = 0;
    stop_[0] = '\0';
    for (JsonObjectConst item : data["items"].as<JsonArrayConst>()) {
      if (count_ >= MAX_ARRIVALS) break;
      const uint32_t at = item["at"] | 0u;
      if (!at) continue;
      Arrival &a = arrivals_[count_++];
      copy(a.line, sizeof a.line, item["line"] | "");
      copy(a.to, sizeof a.to, item["to"] | "");
      a.at = at;
      if (!stop_[0]) {
        // The stop's name and its letter ("OJ") from the first arrival: every arrival is at the same stop.
        const char *name = item["stop"] | "";
        const char *letter = item["letter"] | "";
        if (*name && *letter && strcmp(letter, "null") != 0)
          copy(stop_, sizeof stop_, tessera::fill(tessera::fill(plugin_->text("stop_line"), "stop", name).c_str(),
                                                  "letter", letter).c_str());
        else
          copy(stop_, sizeof stop_, name);
        squeeze(stop_);
      }
    }
    // The app sorts by `at` already; sort again so the tile never depends on it.
    std::sort(arrivals_, arrivals_ + count_, [](const Arrival &a, const Arrival &b) { return a.at < b.at; });
    stale_ = data["stale"] | false;
    copy(wait_, sizeof wait_, data["wait"] | "");
  }

  void on_tick(uint32_t now) override {
    // The arrivals you can still make: not gone, and not before you could walk to the stop.
    const Arrival *next[MAX_ARRIVALS];
    int shown = 0;
    if (now)
      for (int i = 0; i < count_; ++i)
        if (arrivals_[i].at + 30 >= now + static_cast<uint32_t>(walk_) * 60) next[shown++] = &arrivals_[i];
    const char *why = !has_stop_ ? "choose_stop"
                      : !now     ? "waiting"
                      : wait_[0] ? (strcmp(wait_, "asking") == 0 ? "waiting" : "failed")
                      : !shown   ? "none"
                                 : nullptr;
    if (list_) paint_list(next, shown, why, now);
    else paint_single(next, shown, why, now);
  }

  void on_theme() override {
    for (int i = 0; i < row_count_; ++i) {
      Row &r = rows_[i];
      lv_obj_set_style_bg_color(r.badge, ui::color(theme::ACCENT), 0);
      ui::set_color(r.number, theme::ON_ACCENT);
      ui::set_color(r.to, list_ ? theme::INK : theme::MUTED);
      if (r.when) ui::set_color(r.when, theme::INK);
    }
    if (big_) ui::set_color(big_, theme::INK);
    ui::set_color(foot_, theme::MUTED);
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
    if (list_) {
      r.when = ui::label(parent, Font::TITLE, theme::INK);
      lv_obj_set_style_text_align(r.when, LV_TEXT_ALIGN_RIGHT, 0);
    }
  }

  // The route in a badge as wide as its name, where it goes beside it, and (in the list) the minutes on the right.
  void place_row(Row &r, const char *line, const std::string &to, const std::string &when) {
    const bool shown = line && *line;
    lv_obj_set_style_opa(r.badge, shown ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    ui::set_text(r.number, shown ? line : "");
    const int badge_w = shown ? std::min(width_ / 2, ui::text_width(line, Font::TITLE) + 2 * pad_) : 0;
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

  // "Due" under a minute, as London's own countdown signs say it; then whole minutes.
  std::string when_text(uint32_t at, uint32_t now) const {
    if (at < now + 60) return plugin_->text("due");
    return tessera::format(plugin_->text("minutes"), static_cast<long>((at - now) / 60));
  }

  void paint_list(const Arrival *const *next, int shown, const char *why, uint32_t now) {
    for (int i = 0; i < row_count_; ++i) {
      if (why && i == 0) place_row(rows_[0], "", plugin_->text(why), "");
      else if (why || i >= shown) place_row(rows_[i], "", "", "");
      else place_row(rows_[i], next[i]->line, next[i]->to, when_text(next[i]->at, now));
    }
    ui::set_text(foot_, stale_ ? std::string(plugin_->text("old")) : std::string(why ? "" : stop_));
  }

  void paint_single(const Arrival *const *next, int shown, const char *why, uint32_t now) {
    Row &r = rows_[0];
    if (why) {
      place_row(r, "", "", "");
      big_text(plugin_->text(why), Font::BODY_LARGE, theme::MUTED);
      ui::set_text(foot_, "");
      return;
    }
    const Arrival &a = *next[0];
    place_row(r, a.line, a.to, "");
    // The largest face "00 min" fits in, chosen by the text's shape so it never jumps a size as the minutes change.
    const std::string when = when_text(a.at, now);
    std::string shape(when);
    for (char &ch : shape)
      if (ch >= '1' && ch <= '9') ch = '0';
    big_text(when, fitting(shape, height_ - head_ - ui::line_height(Font::BODY)), theme::INK);
    std::string list;
    for (int i = 1; i < shown && i < 3; ++i) {
      if (!list.empty()) list += " · ";
      list += when_text(next[i]->at, now);
    }
    if (stale_) ui::set_text(foot_, plugin_->text("old"));
    else ui::set_text(foot_, list.empty() ? std::string() : tessera::fill(plugin_->text("then"), "list", list));
  }

  // The largest of the big faces `text` fits in, `room` high and the cell wide; BODY_LARGE when none does.
  Font fitting(const std::string &text, int room) const {
    for (Font f : {Font::VALUE, Font::HEADLINE, Font::TITLE})
      if (ui::text_width(text, f) <= width_ && ui::line_height(f) <= room) return f;
    return Font::BODY_LARGE;
  }

  void big_text(const std::string &text, Font face, theme::Role role) {
    ui::set_font(big_, face);
    ui::set_color(big_, role);
    ui::set_text(big_, text);
    const int h = ui::line_height(face);
    lv_obj_set_height(big_, h);
    const int top = head_, bottom = height_ - ui::line_height(Font::BODY);
    lv_obj_set_pos(big_, 0, top + std::max(0, (bottom - top - h) / 2));
  }

  const tessera::Plugin *plugin_;
  int width_ = 0, height_ = 0, head_ = 0, gap_ = 0, pad_ = 0, walk_ = 0, row_count_ = 0, count_ = 0;
  bool list_ = false, has_stop_ = false, stale_ = false;
  char wait_[16] = "";
  char stop_[64] = "";
  Row rows_[MAX_ARRIVALS];
  lv_obj_t *big_{}, *foot_{};
  Arrival arrivals_[MAX_ARRIVALS];
};

void TflArrivals::setup() {
  add_tile("next", [this]() { return new NextTile(this); });
}

}  // namespace esphome::tfl_arrivals
