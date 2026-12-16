#include "sdl3.h"
#include "embed/compiled.h"
#include <SDL3/SDL_opengl.h>
#include <bitgui/hud_control.hpp>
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

void rect(Host &host, const scm_val *a) {
    auto b = bounds(a);
    bitgui::Color color{integer(a[4], 0, 255)/255.f, integer(a[5], 0, 255)/255.f,
                        integer(a[6], 0, 255)/255.f};
    host.canvas->rect(b.x, b.y, b.width, b.height, color);
}

// Draw on an integer pixel grid. The origin is the upper left of the picture.
void shape(Host &host, const scm_val *a) {
    if (a[0] != SCM_FALSE && a[0] != SCM_TRUE) throw std::invalid_argument("ui-shape!: expected fill boolean");
    int rgb = integer(a[1], 0, 0xffffff);
    bitgui::Color ink{((rgb >> 16) & 255)/255.f, ((rgb >> 8) & 255)/255.f, (rgb & 255)/255.f};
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

template<void (*draw)(Host &, const scm_val *)>
scm_val invoke(void *context, size_t, const scm_val *a) {
    auto &host = *static_cast<Host *>(context);
    char message[512];
    try {
        if (draw != begin && !host.drawing) throw std::logic_error("BitGUI: call ui-begin! first");
        draw(host, a);
        return SCM_VOID;
    } catch (const std::exception &error) {
        std::snprintf(message, sizeof(message), "%s", error.what());
    }
    pscm_fail(message);
    return SCM_VOID;
}

int install(pscm_vm *vm, void *context, pscm_error *error) {
    auto &host = *static_cast<Host *>(context);
    if (!plague_sdl3_register(vm, &host.sdl, error)) return 0;
    struct Binding { const char *name; size_t arity; pscm_native_fn fn; };
    const Binding bindings[] = {{"ui-begin!", 0, invoke<begin>}, {"ui-label!", 3, invoke<label>},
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
