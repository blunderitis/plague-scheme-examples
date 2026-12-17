#include "drawing.hpp"
#include <cblas.h>
#include <lapacke.h>
#include <filesystem>
#include <cstdio>
#include <memory>
#include <string_view>

// Rust owns all model, interaction and drawing decisions. This adapter exposes
// the existing C++ canvas and uses the installed BLAS headers for integer ABI.
struct Display {
    SDL_Window *window{};
    SDL_GLContext context{};
    std::unique_ptr<bitgui::Canvas> canvas;
    ~Display() {
        canvas.reset();
        if (context)
            SDL_GL_DestroyContext(context);
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
    }
};
static bitgui::Color rgb(unsigned c) {
    return {((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f};
}
extern "C" {
struct Lab;
Lab *lab_create();
void lab_destroy(Lab *);
void lab_draw(const Lab *, Display *);
void lab_key(Lab *, const char *, size_t);
void lab_pointer(Lab *, int kind, int x, int y);
bool lab_animated(const Lab *);
void lab_tick(Lab *, uint64_t);
void lab_check();

void lab_gemm(int m, int n, int k, const double *a, const double *b, double *out) {
    cblas_dgemm(CblasColMajor, CblasNoTrans, CblasNoTrans, m, n, k, 1, a, m, b, k, 0, out, m);
}
int lab_solve(int n, int cols, double *a, double *b) {
    std::vector<lapack_int> pivots(n);
    return LAPACKE_dgesv(LAPACK_COL_MAJOR, n, cols, a, n, pivots.data(), b, n);
}
void lab_box(Display *d, int x, int y, int w, int h, unsigned c) { d->canvas->rect(x, y, w, h, rgb(c)); }
void lab_line(Display *d, int x, int y, int u, int v, int width, unsigned c) {
    d->canvas->line(x, y, u, v, width, rgb(c));
}
void lab_polygon(Display *d, const example_drawing::Point *input, size_t n, unsigned c) {
    std::vector<example_drawing::Point> points(input, input + n);
    auto color = rgb(c);
    example_drawing::fill_polygon(
        points, [&](int x, int y, int width) { d->canvas->rect(24 + x, 84 - y, width, 1, color); });
}
void lab_label(Display *d, int x, int y, const char *s, size_t n) {
    bitgui::drawBdfLine(*d->canvas, {s, n}, x, 65535, y, {.86f, .90f, .94f});
}
void lab_control(Display *d, int kind, int x, int y, int w, int h, const char *s, size_t n, int value) {
    bitgui::HudControl control({x, y, w, h});
    if (kind == 0)
        control.button(*d->canvas, {s, n});
    else if (kind == 1)
        control.choice(*d->canvas, {s, n}, value != 0, value != 0);
    else
        control.slider(*d->canvas, {s, n}, value, 21);
}
int lab_load_index(int x) { return bitgui::HudControl({656, 260, 202, 28}).sliderIndex(x, 21); }
void lab_flush(Display *d, bool stage) {
    const bitgui::CalloutRow clip{24, 84, 600, 340};
    example_drawing::flush(d->window, *d->canvas, stage ? &clip : nullptr);
}
}
static void require(bool ok) {
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}
static void draw(Lab *lab, Display &d) {
    glClearColor(.055f, .075f, .10f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    lab_draw(lab, &d);
    require(SDL_GL_SwapWindow(d.window));
}
static bool handled(const SDL_Event &e) {
    switch (e.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return e.button.button == SDL_BUTTON_LEFT;
    case SDL_EVENT_MOUSE_MOTION:
        return (e.motion.state & SDL_BUTTON_LMASK) != 0;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        return true;
    default:
        return false;
    }
}
int main(int argc, char **argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--check") {
            lab_check();
            return 0;
        }
        Display d;
        require(SDL_Init(SDL_INIT_VIDEO));
        require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE));
        require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3));
        require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3));
        require(SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1));
        d.window = SDL_CreateWindow("Linalg Lab (Rust)", 880, 540,
                                    SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        require(d.window != nullptr);
        d.context = SDL_GL_CreateContext(d.window);
        require(d.context != nullptr);
        const char *base = SDL_GetBasePath();
        require(base != nullptr);
        d.canvas = std::make_unique<bitgui::Canvas>(
            bitgui::BdfFont::load(std::filesystem::u8path(base) / "7x13B.bdf"));
        std::unique_ptr<Lab, decltype(&lab_destroy)> lab(lab_create(), lab_destroy);
        draw(lab.get(), d);
        // Same millisecond jiffy and integer frame period as the Scheme loop.
        const Uint64 period = 1000 / 24;
        Uint64 last = SDL_GetTicks();
        for (;;) {
            bool active = lab_animated(lab.get());
            SDL_Event e{};
            Uint64 now = SDL_GetTicks();
            int left = last + period > now ? int(last + period - now) : 0;
            SDL_ClearError();
            bool event = active ? SDL_WaitEventTimeout(&e, left) : SDL_WaitEvent(&e);
            now = SDL_GetTicks();
            if (!event && (!active || *SDL_GetError()))
                require(false);
            if (event && (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                          (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE)))
                break;
            if (event && !handled(e))
                continue;
            auto ticks = active ? (now - last) / period : 0;
            if (ticks)
                lab_tick(lab.get(), ticks);
            switch (e.type) {
            case SDL_EVENT_KEY_DOWN: {
                std::string_view k = SDL_GetScancodeName(e.key.scancode);
                lab_key(lab.get(), k.data(), k.size());
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                lab_pointer(lab.get(), e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? 0 : 2, std::floor(e.button.x),
                            539 - int(std::floor(e.button.y)));
                break;
            case SDL_EVENT_MOUSE_MOTION:
                lab_pointer(lab.get(), 1, std::floor(e.motion.x), 539 - int(std::floor(e.motion.y)));
                break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                lab_pointer(lab.get(), 2, 0, 0);
                break;
            default:
                break;
            }
            draw(lab.get(), d);
            last = active && lab_animated(lab.get()) ? last + ticks * period : now;
        }
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
