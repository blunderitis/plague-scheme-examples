#include "sdl3.h"
#include "embed/compiled.h"
#include <SDL3/SDL_opengl.h>
#include <bitgui/hud_control.hpp>
#include <bitgui/color_picker.hpp>
#include <bitgui/console.hpp>
#include <bitgui/tree_navigator.hpp>
#include <bitgui/timeline.hpp>
#include <type_traits>
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <stdexcept>

namespace {
struct Host {
    plague_sdl3 sdl{};
    std::unique_ptr<bitgui::Canvas> canvas;
    bitgui::ColorPalette swatches{};
    std::optional<bitgui::ColorPicker> picker;
    pscm_vm *vm = nullptr;
    bitgui::Console console;
    bitgui::TreeNavigator tree;
    std::vector<std::pair<std::string,int>> nodes;
    bool drawing = false;
    ~Host() {
        canvas.reset();
        plague_sdl3_close(&sdl);
    }
};

int integer(scm_val value, int lo, int hi) {
    if (!scm_is_fixnum(value) || scm_to_fixnum(value) < lo || scm_to_fixnum(value) > hi)
        throw std::invalid_argument("BitGUI: integer outside the supported range");
    return static_cast<int>(scm_to_fixnum(value));
}

std::string_view text(scm_val value) {
    if (!scm_is_string(value)) throw std::invalid_argument("BitGUI: expected a string");
    auto *s = static_cast<const scm_string_t *>(scm_to_ptr(value));
    return {s->data, s->length};
}

bitgui::CalloutRow bounds(const scm_val *a) {
    return {integer(a[0], -32768, 32767), integer(a[1], -32768, 32767),
            integer(a[2], 1, 32767), integer(a[3], 1, 32767)};
}

void begin(Host &host, const scm_val *) {
    if (!host.sdl.context) throw std::logic_error("ui-begin!: open an SDL GL window first");
    if (host.drawing) throw std::logic_error("ui-begin!: frame already open");
    if (!host.canvas) {
        const char *base = SDL_GetBasePath();
        if (!base) throw std::runtime_error(SDL_GetError());
        host.canvas = std::make_unique<bitgui::Canvas>(
            bitgui::BdfFont::load(std::filesystem::u8path(base) / "7x13B.bdf"));
    }
    glClearColor(.055f, .075f, .10f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    host.drawing = true;
}

void label(Host &host, const scm_val *a) {
    bitgui::drawBdfLine(*host.canvas, text(a[2]), integer(a[0], -32768, 32767),
                       65535, integer(a[1], -32768, 32767), {.86f, .90f, .94f});
}

void choice(Host &host, const scm_val *a) {
    if (a[5] != SCM_FALSE && a[5] != SCM_TRUE) throw std::invalid_argument("ui-choice!: expected a boolean");
    bitgui::HudControl(bounds(a)).choice(*host.canvas, text(a[4]), a[5] == SCM_TRUE, a[5] == SCM_TRUE);
}

bitgui::Color rgb(scm_val value) {
    const int n = integer(value, 0, 0xffffff);
    return {((n >> 16) & 255)/255.f, ((n >> 8) & 255)/255.f, (n & 255)/255.f};
}

void button(Host &host, const scm_val *a) {
    bitgui::HudControl(bounds(a)).button(*host.canvas, text(a[4]));
}

void toggle(Host &host, const scm_val *a) {
    if (a[5] != SCM_FALSE && a[5] != SCM_TRUE) throw std::invalid_argument("ui-toggle!: expected a boolean");
    bitgui::HudControl(bounds(a)).toggle(*host.canvas, text(a[4]), a[5] == SCM_TRUE);
}

void slider(Host &host, const scm_val *a) {
    int count = integer(a[6], 2, 256);
    bitgui::HudControl(bounds(a)).slider(*host.canvas, text(a[4]), integer(a[5], 0, count-1), count);
}

scm_val slider_index(Host &, const scm_val *a) {
    return scm_from_fixnum(bitgui::HudControl(bounds(a)).sliderIndex(
        integer(a[4], -32768, 32767), integer(a[5], 2, 256)));
}

scm_val open_picker(Host &host, const scm_val *a) {
    auto c = rgb(a[0]);
    host.picker.emplace(bitgui::PickerValue{3, {c.r, c.g, c.b, 1}}, host.swatches);
    return SCM_VOID;
}

struct WindowSize { int w, h; };
WindowSize window_size(Host &host) {
    WindowSize size{};
    if (!SDL_GetWindowSize(host.sdl.window, &size.w, &size.h)) throw std::runtime_error(SDL_GetError());
    return size;
}

void trace(Host &host, const scm_val *a) {
    auto b = bounds(a);
    if (!scm_is_bytevector(a[4])) throw std::invalid_argument("ui-trace!: expected a bytevector");
    auto *samples = static_cast<const scm_bytevector_t *>(scm_to_ptr(a[4]));
    if (samples->length < 2) throw std::invalid_argument("ui-trace!: expected at least two samples");
    auto color = rgb(a[5]);
    float x = b.x, y = b.y + samples->data[0]*(b.height-1)/255.f;
    for (size_t i = 1; i < samples->length; ++i) {
        float nextX = b.x + float(i)/float(samples->length-1)*(b.width-1);
        float nextY = b.y + samples->data[i]*(b.height-1)/255.f;
        host.canvas->line(x, y, nextX, nextY, 2.f, color);
        x = nextX;
        y = nextY;
    }
}

void timeline(Host &host, const scm_val *a) {
    int width = integer(a[0], 64, 32767), last = integer(a[1], 1, 100000);
    int frame = integer(a[2], 0, last);
    bitgui::TimelineScale scale(width, last, {});
    bitgui::drawTimeline(scale, width, bitgui::timelineHeight, 0, a[3] == SCM_TRUE,
                         *host.canvas, 0, last, {}, {}, false);
    bitgui::drawTimelinePlayhead(*host.canvas, scale, frame, bitgui::timelineHeight);
}

scm_val timeline_hit(Host &, const scm_val *a) {
    bitgui::TimelineScale scale(integer(a[0], 64, 32767), integer(a[1], 1, 100000), {});
    int x = integer(a[2], -32768, 32767);
    return x < scale.left ? SCM_FALSE : scm_from_fixnum(scale.frameAt(x));
}

bitgui::TreeModel tree_model(Host &host) {
    return {host.nodes.size(), [&host](size_t i) {
        const auto &node = host.nodes.at(i);
        return bitgui::TreeItem{node.first, node.second, 0};
    }};
}

scm_val tree_open(Host &host, const scm_val *a) {
    if (!scm_is_vector(a[0])) throw std::invalid_argument("ui-tree-open!: expected a vector of (label . parent) pairs");
    auto *v = static_cast<const scm_vector_t *>(scm_to_ptr(a[0]));
    std::vector<std::pair<std::string,int>> nodes;
    for (size_t i = 0; i < v->length; ++i) {
        auto n = v->elements[i];
        if (!scm_is_pair(n)) throw std::invalid_argument("ui-tree-open!: invalid node");
        nodes.emplace_back(text(scm_car(n)), integer(scm_cdr(n), -1, static_cast<int>(i)-1));
    }
    host.nodes = std::move(nodes);
    host.tree = bitgui::TreeNavigator{};
    host.tree.refresh(tree_model(host));
    return SCM_VOID;
}

void tree_draw(Host &host, const scm_val *a) {
    int w = integer(a[0], 64, 32767), h = integer(a[1], 64, 32767);
    if (!scm_is_vector(a[2])) throw std::invalid_argument("ui-tree-draw!: expected a selection vector");
    auto *selected = static_cast<const scm_vector_t *>(scm_to_ptr(a[2]));
    if (selected->length != host.nodes.size()) throw std::invalid_argument("ui-tree-draw!: selection size mismatch");
    host.tree.draw(*host.canvas, w, h, tree_model(host),
                   [selected](int i) { return selected->elements[i] == SCM_TRUE; }, {.23f,.90f,.83f},
                   "Find parameter: ", "Type to filter   Arrows browse   Enter or click selects");
}

scm_val tree_input(Host &host, const scm_val *a) {
    auto name = text(a[0]);
    auto model = tree_model(host);
    if (name == "text") host.tree.append(model, std::string(text(a[1])).c_str());
    else if (name == "Backspace") host.tree.backspace(model);
    else if (name == "Left" || name == "Right") host.tree.branch(model, name == "Right");
    else if (name == "Up" || name == "Down") host.tree.move(name == "Down" ? 1 : -1);
    else {
        bool choose = name == "Return" || name == "Keypad Enter";
        if (name == "pointer-down")
            choose = host.tree.pick(integer(a[1], -32768, 32767), integer(a[2], -32768, 32767));
        if (choose && host.tree.current() >= 0) return scm_from_fixnum(host.tree.current());
    }
    return SCM_FALSE;
}

void console_draw(Host &host, const scm_val *a) {
    host.console.draw(*host.canvas, integer(a[0], 64, 32767), integer(a[1], 64, 32767), std::string(text(a[2])));
}

// Console::key invokes Submit synchronously. Keep allocations and the Scheme
// call inside the VM error boundary before returning a native string to BitGUI.
scm_val command_string(void *context, size_t, const scm_val *) {
    auto &s = *static_cast<std::string_view *>(context);
    return scm_make_string(s.data(), s.size());
}

scm_val console_input(Host &host, const scm_val *a) {
    auto name = text(a[0]);
    if (name == "text") host.console.append(text(a[1]));
    else {
        auto scan = SDL_GetScancodeFromName(std::string(name).c_str());
        if (scan == SDL_SCANCODE_UNKNOWN) return SCM_VOID;
        auto mods = SDL_GetModState();
        auto key = SDL_GetKeyFromScancode(scan, SDL_KMOD_NONE, false);
        host.console.key(key, mods, [&](const std::string &line) -> bitgui::ConsoleReply {
            scm_val arg, result;
            pscm_error error{};
            std::string_view input = line;
            if (!pscm_with_vm(host.vm, command_string, &input, 0, nullptr, &arg, &error) ||
                !pscm_call(host.vm, a[2], 1, &arg, &result, &error))
                throw std::runtime_error(error.message);
            return {std::string(text(result)), false};
        });
    }
    return SCM_VOID;
}

void picker_draw(Host &host, const scm_val *) {
    auto size = window_size(host);
    host.picker.value().draw(*host.canvas, size.w, size.h);
}

scm_val picker_input(Host &host, const scm_val *a) {
    using Action = bitgui::ColorPicker::Action;
    auto &picker = host.picker.value();
    if (!host.canvas) throw std::logic_error("draw the picker before sending input");
    auto size = window_size(host);
    auto name = text(a[0]);
    Action action = Action::none;
    if (name == "pointer-down" || name == "pointer-drag") {
        int x = integer(a[1], -32768, 32767);
        if (name == "pointer-down")
            action = picker.press(x, size.h-1-integer(a[2], -32768, 32767), host.canvas->font(), size.w, size.h);
        else picker.drag(x, size.w);
    } else if (name == "pointer-up" || name == "focus-lost") picker.release();
    else if (name == "Return" || name == "Keypad Enter") action = Action::apply;
    else {
        const auto scan = SDL_GetScancodeFromName(std::string(name).c_str());
        if (scan != SDL_SCANCODE_UNKNOWN) action = picker.key(SDL_GetKeyFromScancode(scan, SDL_KMOD_NONE, false));
    }
    const auto &v = picker.value.values;
    if (action == Action::store) host.swatches.at(picker.slot) = v;
    if (action == Action::clear) host.swatches.at(picker.slot).reset();
    if (action != Action::apply) return SCM_FALSE;
    return scm_from_fixnum((std::lround(255*v[0]) << 16) | (std::lround(255*v[1]) << 8) | std::lround(255*v[2]));
}

void rect(Host &host, const scm_val *a) {
    auto b = bounds(a);
    bitgui::Color color{integer(a[4], 0, 255)/255.f, integer(a[5], 0, 255)/255.f,
                        integer(a[6], 0, 255)/255.f};
    host.canvas->rect(b.x, b.y, b.width, b.height, color);
}

// Draw on an integer pixel grid. The origin is the upper left of the picture.
void shape(Host &host, const scm_val *a) {
    if (a[0] != SCM_FALSE && a[0] != SCM_TRUE) throw std::invalid_argument("ui-shape!: expected fill boolean");
    auto ink = rgb(a[1]);
    int ox = integer(a[2], -32768, 32767), oy = integer(a[3], -32768, 32767);
    int scale = integer(a[4], 1, 16);
    struct Point { int x, y; };
    std::vector<Point> points;
    scm_val list = a[5];
    auto coordinate = [&]() {
        if (!scm_is_pair(list)) throw std::invalid_argument("ui-shape!: expected coordinate pairs");
        int value = integer(scm_car(list), -1024, 1024);
        list = scm_cdr(list);
        return value;
    };
    while (list != SCM_NIL) {
        if (points.size() == 128) throw std::invalid_argument("ui-shape!: too many points");
        points.push_back({coordinate(), coordinate()});
    }
    auto span = [&](int x, int y, int width) {
        host.canvas->rect(ox + x*scale, oy - (y+1)*scale, width*scale, scale, ink);
    };
    if (a[0] == SCM_FALSE) {
        if (points.size() < 2) throw std::invalid_argument("ui-shape!: a line needs two points");
        for (size_t i = 1; i < points.size(); ++i) {
            auto [x,y] = points[i-1];
            auto [u,v] = points[i];
            int dx = std::abs(u-x), dy = -std::abs(v-y), err = dx+dy;
            for (;;) {
                span(x, y, 1);
                if (x == u && y == v) break;
                int twice = 2*err;
                if (twice >= dy) { err += dy; x += x < u ? 1 : -1; }
                if (twice <= dx) { err += dx; y += y < v ? 1 : -1; }
            }
        }
        return;
    }
    if (points.size() < 3) throw std::invalid_argument("ui-shape!: a fill needs three points");
    auto limits = std::minmax_element(points.begin(), points.end(),
        [](Point p, Point q) { return p.y < q.y; });
    std::vector<double> crossings;
    for (int y = limits.first->y; y < limits.second->y; ++y) {
        crossings.clear();
        Point p = points.back();
        for (Point q : points) {
            if ((p.y > y) != (q.y > y))
                crossings.push_back(p.x + (y + .5 - p.y)*(q.x-p.x)/(q.y-p.y));
            p = q;
        }
        std::sort(crossings.begin(), crossings.end());
        for (size_t i = 1; i < crossings.size(); i += 2) {
            int left = static_cast<int>(std::ceil(crossings[i-1] - .5));
            int right = static_cast<int>(std::ceil(crossings[i] - .5));
            if (right > left) span(left, y, right-left);
        }
    }
}

void flush(Host &host, const scm_val *) {
    // Match SDL window coordinates at every pixel density.
    int w, h, pixelWidth, pixelHeight;
    if (!SDL_GetWindowSize(host.sdl.window, &w, &h) ||
        !SDL_GetWindowSizeInPixels(host.sdl.window, &pixelWidth, &pixelHeight))
        throw std::runtime_error(SDL_GetError());
    glViewport(0, 0, pixelWidth, pixelHeight);
    host.canvas->flush(w, h);
    host.drawing = false;
}

template<auto function>
scm_val invoke(void *context, size_t, const scm_val *a) {
    auto &host = *static_cast<Host *>(context);
    char message[512];
    try {
        if constexpr (std::is_void_v<decltype(function(host, a))>) {
            if (function != begin && !host.drawing) throw std::logic_error("BitGUI: call ui-begin! first");
            function(host, a);
            return SCM_VOID;
        } else {
            return function(host, a);
        }
    } catch (const std::exception &error) {
        std::snprintf(message, sizeof(message), "%s", error.what());
    }
    pscm_fail(message);
    return SCM_VOID;
}

int install(pscm_vm *vm, void *context, pscm_error *error) {
    auto &host = *static_cast<Host *>(context);
    host.vm = vm;
    if (!plague_sdl3_register(vm, &host.sdl, error)) return 0;
    struct Binding { const char *name; size_t arity; pscm_native_fn fn; };
    const Binding bindings[] = {{"ui-begin!", 0, invoke<begin>}, {"ui-label!", 3, invoke<label>},
        {"ui-button!", 5, invoke<button>}, {"ui-toggle!", 6, invoke<toggle>},
        {"ui-slider!", 7, invoke<slider>}, {"ui-slider-index", 6, invoke<slider_index>},
        {"ui-trace!", 6, invoke<trace>}, {"ui-timeline!", 4, invoke<timeline>},
        {"ui-timeline-hit", 3, invoke<timeline_hit>}, {"ui-tree-open!", 1, invoke<tree_open>},
        {"ui-tree-draw!", 3, invoke<tree_draw>}, {"ui-tree-input!", 3, invoke<tree_input>},
        {"ui-console-draw!", 3, invoke<console_draw>}, {"ui-console-input!", 3, invoke<console_input>}, {"ui-picker-open!", 1, invoke<open_picker>},
        {"ui-picker-draw!", 0, invoke<picker_draw>}, {"ui-picker-input!", 3, invoke<picker_input>},
        {"ui-shape!", 6, invoke<shape>}, {"ui-choice!", 6, invoke<choice>}, {"ui-rect!", 7, invoke<rect>}, {"ui-flush!", 0, invoke<flush>}};
    for (const auto &b : bindings)
        if (!pscm_register(vm, b.name, b.arity, b.arity, b.fn, context, error)) return 0;
    return 1;
}
}

int main(int, char **argv) {
    Host host;
    return pscm_compiled_main(argv, install, &host);
}
